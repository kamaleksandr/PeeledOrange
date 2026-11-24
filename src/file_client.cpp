/* 
 * File:   file_client.cpp
 * Author: kamyshev.a
 * 
 * Created on 27 октября 2026 г.
 */

#include <sys/eventfd.h>
#include <unistd.h>
#include <cstring>
#include <cerrno>

#include "filesystem/file_client.h"
#include "filesystem/file_storage.h"
#include "common/common.h"

using namespace common;
using namespace filesystem;

// ============================
// FileClient
// ============================

FileClient::FileClient() {
  event_fd = -1;
  max_queue = 1024;
  stop = false;
  OnFileResult = nullptr;
}

FileClient::~FileClient() {
  Close();
}

bool FileClient::Open(int threads_count, size_t max_q) {
  max_queue = max_q;
  stop = false;

  event_fd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
  if (event_fd < 0) {
    Log(0, " [FileClient] eventfd failed: %s\r\n", strerror(errno));
    return false;
  }

  for (int i = 0; i < threads_count; i++) {
    workers.emplace_back(&FileClient::worker_loop, this);
  }

  Log(1, " [FileClient] Opened, threads = %d, max_queue = %zu\r\n",
    threads_count, max_queue);
  return true;
}

void FileClient::Close() {
  // Защита от повторного вызова
  if (event_fd < 0 && workers.empty()) return;

  // 1. Останавливаем воркеров
  {
    std::lock_guard<std::mutex> lk(mtx);
    stop = true;
  }
  cv.notify_all();

  // 2. Ждём завершения всех воркеров
  for (auto &t : workers) {
    if (t.joinable()) t.join();
  }
  workers.clear();

  // 3. Теперь безопасно закрыть event_fd — воркеры уже не пишут
  if (event_fd >= 0) {
    close(event_fd);
    event_fd = -1;
  }

  // 4. Очищаем очереди (задачи не должны утечь)
  {
    std::lock_guard<std::mutex> lk(mtx);
    pending.clear();
  }
  {
    std::lock_guard<std::mutex> lk(completed_mtx);
    completed.clear();
  }

  Log(1, " [FileClient] Closed\r\n");
}

bool FileClient::DataProcessing(int32_t fd) {
  if (fd != event_fd) return false;
  OnEventFD();
  return true;
}

void FileClient::OnEventFD() {
  uint64_t cnt;
  ssize_t r = read(event_fd, &cnt, sizeof (cnt));
  if (r != sizeof (cnt)) return;

  std::deque<std::unique_ptr < file_task_t>> finished;
  {
    std::lock_guard<std::mutex> lk(completed_mtx);
    finished.swap(completed);
  }

  for (auto &t : finished) {
    if (OnFileResult) {
      OnFileResult(*t);
    }
    // t освобождается здесь, после callback
  }
}

bool FileClient::Submit(std::unique_ptr<file_task_t> task) {
  {
    std::lock_guard<std::mutex> lk(mtx);
    if (pending.size() >= max_queue) {
#ifdef DEBUG_MODE
      Log(2, " [FileClient] Queue overflow, size=%zu\r\n", pending.size());
#endif
      return false;
    }
    pending.push_back(std::move(task));
  }
  cv.notify_one();
  return true;
}

void FileClient::worker_loop() {
  while (true) {
    std::unique_ptr<file_task_t> t;
    {
      std::unique_lock<std::mutex> lk(mtx);
      cv.wait(lk, [&] {
        return stop || !pending.empty(); });
      if (stop && pending.empty()) return;
      t = std::move(pending.front());
      pending.pop_front();
    }

    switch (t->op) {
      case file_task_t::READ:
      {
        fstorage::rwdt_t rwd;
        rwd.id = t->file_id;
        rwd.pos = t->offset;
        rwd.size = t->size;

        fstorage::readFile(rwd);

        t->buffer.reset(rwd.pdata.release());
        t->size = rwd.size;
        t->full_size = rwd.full_size;
        t->result = rwd.error.empty() ? (int32_t) rwd.size : -1;
        t->error = rwd.error.empty() ? 0 : 1;

        // ← если is_crc — считаем CRC сразу здесь
        if (t->is_crc && rwd.error.empty()) {
          fstorage::rwdt_t crc_rwd;
          crc_rwd.id = t->file_id;
          t->crc = fstorage::calculateCRC(crc_rwd);
          t->full_size = crc_rwd.full_size;
          if (!crc_rwd.error.empty()) {
            t->error = 1;
            t->result = -1;
          }
        }
        break;
      }
      case file_task_t::WRITE:
      {
        fstorage::rwdt_t rwd;
        rwd.id = t->file_id;
        rwd.pos = t->offset;
        rwd.size = t->size;
        rwd.full_size = t->full_size;
        rwd.pdata.reset(t->buffer.release());

        fstorage::writeFile(rwd);

        t->buffer.reset(rwd.pdata.release());
        t->size = rwd.size;
        t->full_size = rwd.full_size;
        t->result = rwd.error.empty() ? (int32_t) rwd.size : -1;
        t->error = rwd.error.empty() ? 0 : 1;

        // ← если is_crc — считаем CRC сразу здесь
        if (t->is_crc && rwd.error.empty()) {
          fstorage::rwdt_t crc_rwd;
          crc_rwd.id = t->file_id;
          t->crc = fstorage::calculateCRC(crc_rwd);
          t->full_size = crc_rwd.full_size;
          if (!crc_rwd.error.empty()) {
            t->error = 1;
            t->result = -1;
          }
        }
        break;
      }
      case file_task_t::GET_INFO:
      {
        fstorage::rwdt_t rwd;
        rwd.id = t->file_id;

        t->crc = fstorage::calculateCRC(rwd);
        t->full_size = rwd.full_size;
        t->result = rwd.error.empty() ? 0 : -1;
        t->error = rwd.error.empty() ? 0 : 1;
        break;
      }
    }

    {
      std::lock_guard<std::mutex> lk(completed_mtx);
      completed.push_back(std::move(t));
    }

    uint64_t one = 1;
    ssize_t w = write(event_fd, &one, sizeof (one));
    (void) w;
  }
}