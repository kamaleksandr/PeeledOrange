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

//using namespace common;
using namespace highload;
using namespace filesystem;

// ============================
// FileClient
// ============================

FileClient::FileClient() { }

FileClient::~FileClient() { }

void FileClient::execute(std::unique_ptr<pool_task_t> &pt) {
  auto *ft = static_cast<file_task_t*>(pt.get());
  switch (ft->op) {
    case file_task_t::READ:
    {
      fstorage::rwdt_t rwd;
      rwd.id = ft->file_id;
      rwd.pos = ft->offset;
      rwd.size = ft->size;

      fstorage::readFile(rwd);

      ft->buffer.reset(rwd.pdata.release());
      ft->size = rwd.size;
      ft->full_size = rwd.full_size;
      ft->result = rwd.error.empty() ? (int32_t) rwd.size : -1;
      ft->error = rwd.error.empty() ? 0 : 1;

      // ← если is_crc — считаем CRC сразу здесь
      if (ft->is_crc && rwd.error.empty()) {
        fstorage::rwdt_t crc_rwd;
        crc_rwd.id = ft->file_id;
        ft->crc = fstorage::calculateCRC(crc_rwd);
        ft->full_size = crc_rwd.full_size;
        if (!crc_rwd.error.empty()) {
          ft->error = 1;
          ft->result = -1;
        }
      }
      break;
    }
    case file_task_t::WRITE:
    {
      fstorage::rwdt_t rwd;
      rwd.id = ft->file_id;
      rwd.pos = ft->offset;
      rwd.size = ft->size;
      rwd.full_size = ft->full_size;
      rwd.pdata.reset(ft->buffer.release());

      fstorage::writeFile(rwd);

      ft->buffer.reset(rwd.pdata.release());
      ft->size = rwd.size;
      ft->full_size = rwd.full_size;
      ft->result = rwd.error.empty() ? (int32_t) rwd.size : -1;
      ft->error = rwd.error.empty() ? 0 : 1;

      // ← если is_crc — считаем CRC сразу здесь
      if (ft->is_crc && rwd.error.empty()) {
        fstorage::rwdt_t crc_rwd;
        crc_rwd.id = ft->file_id;
        ft->crc = fstorage::calculateCRC(crc_rwd);
        ft->full_size = crc_rwd.full_size;
        if (!crc_rwd.error.empty()) {
          ft->error = 1;
          ft->result = -1;
        }
      }
      break;
    }
    case file_task_t::GET_INFO:
    {
      fstorage::rwdt_t rwd;
      rwd.id = ft->file_id;

      ft->crc = fstorage::calculateCRC(rwd);
      ft->full_size = rwd.full_size;
      ft->result = rwd.error.empty() ? 0 : -1;
      ft->error = rwd.error.empty() ? 0 : 1;
      break;
    }
  }
}