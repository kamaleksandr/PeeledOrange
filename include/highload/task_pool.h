/* 
 * File:   task_pool.h
 * Author: kamyshev.a
 *
 * Created on 15 декабря 2026 г.
 */

#ifndef TASK_POOL_H
#define TASK_POOL_H

#include <cstdint>
#include <memory>
#include <deque>
#include <mutex>
#include <condition_variable>
#include <thread>
#include <vector>

namespace highload {

  /**
   * Абстрактная задача.
   * Cодержит идентификацию соединения.
   */
  struct pool_task_t {
    int32_t fd = -1;
    uint32_t client_id = 0;
    uint64_t packet_id = 0;
  };

  /**
   * Пул потоков + eventfd для уведомления epoll.
   */
  class TaskPool {
  public:
    TaskPool();
    virtual ~TaskPool();

    /**
     * Открыть клиент: создать eventfd, запустить пул потоков.
     * @param threads_count Количество воркеров
     * @param max_queue Максимальный размер очереди задач
     * @return true при успехе
     */
    bool Open(int threads_count = 4, size_t max_queue = 1024);

    /**
     * Закрыть клиент: остановить воркеров, закрыть eventfd.
     * Идемпотентен.
     */
    void Close();

    /**
     * Файловый дескриптор eventfd для регистрации в epoll.
     */
    int32_t eventFD() const {
      return event_fd;
    }

    /**
     * Обработка события файлового дескриптора.
     * @param fd Файловый дескриптор (eventfd)
     * @return true, если fd принадлежит клиенту
     */
    bool DataProcessing(int32_t fd);

    /**
     * Поставить задачу в очередь.
     * @param task Задача (владение переходит клиенту)
     * @return true, если задача принята
     */
    bool Submit(std::unique_ptr<pool_task_t> task);

    /**
     * Callback: задача завершена.
     * Вызывается из DataProcessing (главный поток).
     * @param task Завершённая задача (владение остаётся у клиента до конца вызова)
     */
    void (*OnResult)(pool_task_t &task) = [](pool_task_t &) {}; 

  protected:  
    /**
     * Выполнить задачу.
     * Вызывается из worker_loop в потоке-воркере.
     * Наследник должен реализовать обработку конкретного типа задачи.
     *
     * @param t Задача (владение остаётся у пула, но наследник может
     *          изменить содержимое, например, заполнить буфер/результат)
     */
    virtual void execute(std::unique_ptr<pool_task_t> &t) = 0;

  private:
    void worker_loop();
    void OnEventFD();

    int event_fd = -1;
    size_t max_queue = 1024;
    bool stop = false;

    std::mutex mtx;
    std::condition_variable cv;
    std::deque<std::unique_ptr<pool_task_t>> pending;

    std::mutex completed_mtx;
    std::deque<std::unique_ptr<pool_task_t>> completed;

    std::vector<std::thread> workers;
  };

} // namespace filesystem
#endif /* TASK_POOL_H */