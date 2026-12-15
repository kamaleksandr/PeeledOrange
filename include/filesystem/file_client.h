/* 
 * File:   file_client.h
 * Author: kamyshev.a
 *
 * Created on 27 октября 2026 г.
 */

#ifndef FILE_CLIENT_H
#define FILE_CLIENT_H

#include "highload/task_pool.h"

#include <memory>

namespace highload {
  namespace filesystem {

    /**
     * Задача файловой операции.
     * Владеет буфером, содержит идентификацию соединения и результат.
     */  
    struct file_task_t : pool_task_t{

      enum op_t {
        READ, WRITE, GET_INFO
      } op;

      int file_fd = -1;
      uint32_t file_id = 0;
      uint64_t offset = 0;
      std::unique_ptr<uint8_t[] > buffer;
      uint32_t size = 0;
      int64_t full_size = 0;
      bool is_crc = false;

      int32_t result = 0;
      int32_t error = 0;
      uint32_t crc = 0;
    };

    /**
     * Асинхронный файловый клиент.
     */
    class FileClient : public TaskPool {
    public:
      FileClient();
      ~FileClient();
      
    protected:
      void execute(std::unique_ptr<pool_task_t> &t) override;
    };

  } // namespace filesystem
} // namespace highload
#endif /* FILE_CLIENT_H */