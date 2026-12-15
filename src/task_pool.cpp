/* 
 * File:   task_pool.cpp
 * Author: kamyshev.a
 * 
 * Created on 15 декабря 2026 г.
 */

#include <sys/eventfd.h>
#include <unistd.h>
#include <cstring>
#include <cerrno>

#include "highload/task_pool.h"
#include "common/common.h"

using namespace common;
using namespace highload;

// ============================
// TaskPool
// ============================

TaskPool::TaskPool() {
  event_fd = -1;
  max_queue = 1024;
  stop = false;
}

TaskPool::~TaskPool() {
  Close();
}

bool TaskPool::Open(int threads_count, size_t max_q) {
  max_queue = max_q;
  stop = false;

  event_fd = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
  if (event_fd < 0) {
    Log(0, " [TaskPool] eventfd failed: %s\r\n", strerror(errno));
    return false;
  }

  for (int i = 0; i < threads_count; i++) {
    workers.emplace_back(&TaskPool::worker_loop, this);
  }

  Log(1, " [TaskPool] Opened, threads = %d, max_queue = %zu\r\n",
    threads_count, max_queue);
  return true;
}

void TaskPool::Close() {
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

  Log(1, " [TaskPool] Closed\r\n");
}

bool TaskPool::DataProcessing(int32_t fd) {
  if (fd != event_fd) return false;
  OnEventFD();
  return true;
}

void TaskPool::OnEventFD() {
  uint64_t cnt;
  ssize_t r = read(event_fd, &cnt, sizeof (cnt));
  if (r != sizeof (cnt)) return;

  std::deque<std::unique_ptr<pool_task_t>> finished;
  {
    std::lock_guard<std::mutex> lk(completed_mtx);
    finished.swap(completed);
  }

  for (auto &t : finished) {
    OnResult(*t);
  }
}

bool TaskPool::Submit(std::unique_ptr<pool_task_t> task) {
  {
    std::lock_guard<std::mutex> lk(mtx);
    if (pending.size() >= max_queue) {
#ifdef DEBUG_MODE
      Log(2, " [TaskPool] Queue overflow, size=%zu\r\n", pending.size());
#endif
      return false;
    }
    pending.push_back(std::move(task));
  }
  cv.notify_one();
  return true;
}

void TaskPool::worker_loop() {
  while (true) {
    std::unique_ptr<pool_task_t> t;
    {
      std::unique_lock<std::mutex> lk(mtx);
      cv.wait(lk, [&] {
        return stop || !pending.empty(); });
      if (stop && pending.empty()) return;
      t = std::move(pending.front());
      pending.pop_front();
    }
    
    execute(t);
    
    {
      std::lock_guard<std::mutex> lk(completed_mtx);
      completed.push_back(std::move(t));
    }

    uint64_t one = 1;
    ssize_t w = write(event_fd, &one, sizeof (one));
    (void) w;
  }
}