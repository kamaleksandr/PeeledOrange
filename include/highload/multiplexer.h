/* 
 * File:   multiplexer.h
 * Author: kamyshev.a
 *
 * Created on 5 July 2019, 10:32
 */

#ifndef MULTIPLEXER_H
#define MULTIPLEXER_H

#include <liburing.h>

#include "types.h"

namespace highload {

  /**
   * Implementation of epoll multiplexer thread. 
   * Calls OnEvent, OnDisconnect and OnTimer.
   */
  class Multiplexer {
  public:
    Multiplexer();
    virtual ~Multiplexer();

    /**
     * Create and run epoll thread.
     */
    void Start();

    /**
     * Close epoll thread.
     */
    void Close();

    /**
     * Add a file descriptor to the epoll.
     */
    bool addFD(int32_t fd, uint32_t flags);
    
    /**
     * Modify epoll event.
     */
    void modifyFD(int32_t fd, uint32_t events);

    /**
     * Remove a file descriptor from the epoll.
     */
    void removeFD(int32_t fd);
    
    uint32_t getSystemTime();

    /**
     * On MUX event call. 
     * @param fd Socket file descriptor  
     */
    virtual void OnEvent(int32_t fd) {
    }
    
    virtual void OnWrite(int32_t fd){
    }

    /**
     * On TCP session shutdown.
     * @param fd Socket file descriptor
     */
    virtual void OnDisconnect(int32_t fd) {
    }

    /**
     * OnTimer call.
     */
    virtual void OnTimer(uint32_t unixtime) {
    }
    
    int getEpollFd() const;

  private:
    types::multiplexer_data_t md;
    
#ifdef IO_URING_MODE
    struct io_uring ring;      
#endif
  };
} // namespace highload

#endif /* MULTIPLEXER_H */

