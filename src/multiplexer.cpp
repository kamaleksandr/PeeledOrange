/* 
 * File:   multiplexer.cpp
 * Author: kamyshev.a
 * 
 * Created on 5 July 2019, 10:32
 */

#define MAX_EPOLL_EVENTS 1024
#define EPOLL_WAIT_TIMEOUT 100

#define URING_QUEUE_SIZE 2048

#include <memory>
#include <unistd.h>
#include <fcntl.h>
#include <string.h>
#include <chrono>

#include "highload/multiplexer.h"
#include "common/common.h"
#include "highload/types.h"

using namespace highload;
using namespace types;
using namespace common;
using namespace std::chrono;

static void MainThreadExit(void *arg) {
#ifdef DEBUG_MODE
  Log(1, " [Multiplexer] Stopped\r\n");
#endif
}

static void* MainThread(void *arg) {

printf(" [Multiplexer] MainThread started\n");

  types::multiplexer_data_t *md = (types::multiplexer_data_t*)arg;
  Multiplexer *mux = static_cast<Multiplexer*> (md->owner);
  pthread_cleanup_push(MainThreadExit, arg);
  epoll_event event, *occured_event;
  event.events = EPOLLIN | EPOLLOUT | EPOLLHUP | EPOLLRDHUP | EPOLLERR;
  epoll_event *events = md->p_epoll_events.get();
  int32_t epoll_fd = md->epoll.fd;

  int32_t num, i;
  auto now = std::chrono::steady_clock::now();
  auto last_time = now;

  while (1) {
    //pthread_testcancel();
    num = epoll_wait(epoll_fd, events, MAX_EPOLL_EVENTS, EPOLL_WAIT_TIMEOUT);
    now = std::chrono::steady_clock::now();
    milliseconds ms = duration_cast<milliseconds>(now - last_time);
    if (ms.count() >= EPOLL_WAIT_TIMEOUT) {
      last_time = now;
      mux->OnTimer(
        ((seconds) std::chrono::duration_cast<seconds>(
        now.time_since_epoch())).count());
    }

#ifdef DEBUG_MODE
    if (num == -1)
      Log(0, " [Multiplexer] Error, epoll_wait return -1 (%s)\r\n", strerror(errno));
#endif

    if (num < 1) continue;
    for (i = 0; i < num; i++) {
      occured_event = &events[i];

    // printf(" [Multiplexer] event fd=%d events=0x%x\n",
      //      occured_event->data.fd, occured_event->events); fflush(stdout);


      if (occured_event->events & (EPOLLHUP | EPOLLRDHUP | EPOLLERR)) {
        mux->OnDisconnect(occured_event->data.fd);
        continue;
      }
      if (occured_event->events & EPOLLIN) {
        mux->OnEvent(occured_event->data.fd);
        continue;
      }
      if (occured_event->events & EPOLLOUT) {
        mux->OnWrite(occured_event->data.fd);
        continue;
      }

    }
  }
  pthread_cleanup_pop(1);
}

Multiplexer::Multiplexer() {
#ifdef IO_URING_MODE
  // Инициализация io_uring
  int ret = io_uring_queue_init(URING_QUEUE_SIZE, &ring, 0);
  if (ret) {
    throw std::runtime_error(
      (std::string)"io_uring_queue_init failed: " + strerror(-ret) + "\r\n"
      );
  }
#ifdef DEBUG_MODE
  Log(1, " [Multiplexer] io_uring created successfully\r\n");
#endif 
#else
  md.owner = this;
  md.epoll.fd = epoll_create(1024);
  if (md.epoll.fd == -1) {
    throw ( std::runtime_error(
      (std::string)"Create epoll failed (" + strerror(errno) + ")\r\n"));
  }
  md.p_epoll_events.reset(new epoll_event[MAX_EPOLL_EVENTS]);

#ifdef DEBUG_MODE
  Log(1, " [Multiplexer] epoll created successfully\r\n");
#endif 

#endif
}

Multiplexer::~Multiplexer() {
#ifdef IO_URING_MODE
  if (ring.ring_fd >= 0) io_uring_queue_exit(&ring);
#else
  if (md.epoll.fd >= 0) close(md.epoll.fd);
#endif
}

void Multiplexer::Start() {
  int32_t res = pthread_create(&md.thread.ptr, 0, MainThread, &md);
  if (res) Restart("Create thread failed %s\r\n", strerror(res));
  md.thread.is_valid = 1;

#ifdef DEBUG_MODE
  Log(1, " [Multiplexer] Started\r\n");
#endif
}

void Multiplexer::Close() {
  if (!md.thread.is_valid) return;
  pthread_cancel(md.thread.ptr);
  pthread_join(md.thread.ptr, 0);
  md.thread.is_valid = 0;
}

bool Multiplexer::addFD(int32_t fd, uint32_t flags) {
  epoll_event event;
  event.events = flags | EPOLLHUP | EPOLLRDHUP | EPOLLERR;
  event.data.fd = fd;
  int32_t res = epoll_ctl(md.epoll.fd, EPOLL_CTL_ADD, fd, &event);
  if (res != -1) return 1;
  Log(1, " [Multiplexer] Add socket to epool failed (%s)\r\n", strerror(errno));
  return 0;
}

void Multiplexer::modifyFD(int32_t fd, uint32_t events) {
#ifdef IO_URING_MODE
    // для io_uring пока заглушка
#else
    epoll_event ev;
    ev.events = events;
    ev.data.fd = fd;
    if (epoll_ctl(md.epoll.fd, EPOLL_CTL_MOD, fd, &ev) == -1) {
        Log(0, " [Multiplexer] epoll_ctl MOD failed: %s\n", strerror(errno));
    }
#endif
}

void Multiplexer::removeFD(int32_t fd) {
  if (epoll_ctl(md.epoll.fd, EPOLL_CTL_DEL, fd, 0)) {
#ifdef DEBUG_MODE  
    Log(2, " [Multiplexer] Remove socket (%d) from epoll failed (%s)\r\n",
      fd, strerror(errno));
#endif   
  }
}

uint32_t Multiplexer::getSystemTime() {
  return static_cast<uint32_t> ((
    (seconds) duration_cast<seconds>(steady_clock::now().time_since_epoch()
    )).count());
}

int Multiplexer::getEpollFd() const {
  return md.epoll.fd;
}