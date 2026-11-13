/* 
 * File:   file_storage.h
 * Author: kamyshev.a
 *
 * Created on 10 апреля 2025 г., 10:55
 */

#ifndef FILESTORAGE_H
#define FILESTORAGE_H

#include <string>
#include <memory>

namespace fstorage {

  struct rwdt_t {
    uint32_t id;
    std::unique_ptr<uint8_t> pdata;
    uint32_t size = 0;
    uint64_t pos = 0;
    uint64_t full_size = 0;
    std::string error;
  };

  typedef std::unique_ptr<rwdt_t> p_rwdt_t;

  void readFile(rwdt_t&);
  void writeFile(rwdt_t&);
  uint32_t calculateCRC(rwdt_t&);
  void deleteFile(uint32_t id);

  std::string getFileName(uint32_t id);
  void createDirectory(uint32_t id);
  void setWorkDir(std::string dir);
}

#endif /* FILESTORAGE_H */

