/* 
 * File:   file_storage.cpp
 * Author: kamyshev.a
 * 
 * Created on 10 апреля 2025 г., 10:55
 */

#include "filesystem/file_storage.h"
#include "common/common.h"
#include "common/nv_crc.h"

#include <sys/stat.h>
#include <sys/file.h>
#include <unistd.h>
#include <string.h>

#define PART_DATA_SIZE 0xffff

using namespace std;
using namespace common;

static std::string work_dir;

void fstorage::setWorkDir(std::string dir) {
  work_dir = dir;
}

inline string fstorage::getFileName(uint32_t id) {
  uint32_t d1 = id / 0x3fffff;
  uint32_t d2 = (id - (0x3fffff * d1)) / 0xfff;
  return work_dir + "/"
    + to_string(d1) + "/" + to_string(d2) + "/" + to_string(id);
}

inline void fstorage::createDirectory(uint32_t id) {
  uint32_t d1 = id / 0x3fffff;
  uint32_t d2 = (id - (0x3fffff * d1)) / 0xfff;
  mkdir(work_dir.c_str(), S_IRWXU | S_IRGRP | S_IXGRP);
  string s = work_dir + "/" + to_string(d1);
  mkdir(s.c_str(), S_IRWXU | S_IRGRP | S_IXGRP);
  s += "/" + to_string(d2);
  mkdir(s.c_str(), S_IRWXU | S_IRGRP | S_IXGRP);
}

void fstorage::readFile(rwdt_t &rwd) {
  string fn = getFileName(rwd.id);
  FILE *file = fopen(fn.c_str(), "rb");
  if (!file) {
    rwd.error = strerror(errno);
    Log(2, " [FILE STORAGE] readFile error: %s\r\n", rwd.error.c_str());
    rwd.size = 0;
    return;
  }
  fseeko64(file, 0, SEEK_END);
  rwd.full_size = ftello64(file);
  if (rwd.size == 0) {
    rwd.pos = 0;
    rwd.size = rwd.full_size;
  }
  if (rwd.pos > rwd.full_size) rwd.pos = rwd.full_size;
  if (rwd.pos + rwd.size > rwd.full_size) rwd.size = rwd.full_size - rwd.pos;
  rwd.pdata.reset(new uint8_t[rwd.size]);
  fseeko64(file, rwd.pos, SEEK_SET);
  if (1 != fread(rwd.pdata.get(), rwd.size, 1, file)) {
    if (errno) rwd.error = strerror(errno);
  }
  fclose(file);
}

void fstorage::writeFile(rwdt_t &rwd) {
  string fn = getFileName(rwd.id);
  createDirectory(rwd.id);
  FILE *file = fopen(fn.c_str(), "rb+");
  if (!file)
    file = fopen(fn.c_str(), "wb");
  if (!file) {
    rwd.error = strerror(errno);
    Log(0, " [FILE STORAGE] writeFile error: %s\r\n", rwd.error.c_str());
    return;
  }
  /*if (flock(fileno(file), LOCK_EX | LOCK_NB) == -1) {
    rwd.error = strerror(errno);
    return;
  }*/
  fseek(file, 0, SEEK_END);
  uint64_t full_size = ftello64(file);
  if (full_size < rwd.pos + rwd.size) {
    ftruncate(fileno(file), rwd.pos + rwd.size);
    full_size = rwd.pos + rwd.size;
  }
  fseek(file, rwd.pos, SEEK_SET);
  if (rwd.size)
    if (1 != fwrite(rwd.pdata.get(), rwd.size, 1, file))
      rwd.error = strerror(errno);
  
  if (rwd.full_size) ftruncate(fileno(file), rwd.full_size); 
  else rwd.full_size = full_size;
  /*if (flock(fileno(file), LOCK_UN | LOCK_NB) == -1) {
    rwd.error = strerror(errno);
    return;
  }*/
  fclose(file);
}

void fstorage::deleteFile(uint32_t id) {
  string fn = getFileName(id);
  remove(fn.c_str());
}

uint32_t fstorage::calculateCRC(rwdt_t &rwd) {
  nv_crc_t crc;
  nv_crc_init_CRC_32(&crc, 1);
  string fn = getFileName(rwd.id);
  FILE *file = fopen(fn.c_str(), "rb");
  if (!file) {
    rwd.error = strerror(errno);
    return 0;
  }
  fseeko64(file, 0, SEEK_END);
  rwd.full_size = ftello64(file);
  std::unique_ptr<uint8_t[]> pdata;
  pdata.reset(new uint8_t[PART_DATA_SIZE]);
  fseeko64(file, 0, SEEK_SET);
  uint32_t size = PART_DATA_SIZE;
  uint32_t res;
  nv_crc_calc_start(&crc, &res);
  for (uint32_t pos = 0; pos < rwd.full_size; pos += size) {
    if (pos + PART_DATA_SIZE > rwd.full_size) size = rwd.full_size - pos;
    if (1 != fread(pdata.get(), size, 1, file)) break;
    nv_crc_calc(&crc, pdata.get(), size, &res);
  }
  nv_crc_calc_stop(&crc, &res);
  nv_crc_deinit(&crc);
  fclose(file);
  return res;
}

