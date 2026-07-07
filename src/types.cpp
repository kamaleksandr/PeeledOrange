/* 
 * File:   types.cpp
 * Author: kamyshev.a
 * 
 * Created on 28 September 2018, 13:12
 */

#include <unistd.h>
#include <memory>
#include <map>
#include <sys/epoll.h>
#include <cstring>

#include "highload/types.h"

#define SEND_BUFFER_MAX 0x100000

using namespace highload::types;

data_storage_t::data_storage_t() {
  capacity = 0;
  pos = 0;
}

void data_storage_t::compact() {
    if (pos == 0) {
        size = 0;
        return;
    }
    if (pos >= size) {
        size = 0;
        pos = 0;
        return;
    }

    uint32_t remaining = size - pos;
    if (remaining > 0 && data.get()) {
        memmove(data.get(), data.get() + pos, remaining);
    }
    size = remaining;
    pos = 0;
}

bool data_storage_t::ensure(uint32_t needed) {
    uint32_t freeSpace = capacity - size;
    if (freeSpace >= needed) {
        return true; // места достаточно
    }
    uint32_t newCapacity = capacity + (needed - freeSpace);
    if (newCapacity > SEND_BUFFER_MAX)
        return false; // не хватает места даже при максимальном размере
    // Перевыделяем буфер
    std::unique_ptr<uint8_t> newData(new uint8_t[newCapacity]);
    if (data.get() && size > 0) {
        memcpy(newData.get(), data.get(), size);
    }
    data = std::move(newData);
    capacity = newCapacity;
    return true;
}

abstract_extension_t::~abstract_extension_t() {
}

connection_data_t::connection_data_t() {
  sock_fd = -1;
  required_size = 0;
  close_connection = 0;
  max_send_buffer = 1024;
#ifdef TLS_MODE
  bio = 0;
  handshake = 0;
#endif
}

connection_data_t::~connection_data_t() {
#ifdef TLS_MODE
  if (bio) BIO_free_all(bio);
#endif
  if (sock_fd != -1) close(sock_fd);
}

thread_data_t::thread_data_t() {
  is_valid = 0;
}

thread_data_t::~thread_data_t() {
  if (!is_valid) return;
  pthread_cancel(ptr);
  pthread_join(ptr, 0);
}

epoll_fd_t::epoll_fd_t() {
  fd = -1;
}

epoll_fd_t::~epoll_fd_t() {
  if (fd != -1) close(fd);
}

listener_data_t::listener_data_t() {
  sock_fd = -1;
}

listener_data_t::~listener_data_t() {
  if (sock_fd != -1) close(sock_fd);
  sock_fd = -1;
}
