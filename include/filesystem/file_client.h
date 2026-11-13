/* 
 * File:   file_client.h
 * Author: kamyshev.a
 *
 * Created on 27 октября 2026 г.
 */

#ifndef FILE_CLIENT_H
#define FILE_CLIENT_H

#include <cstdint>
#include <memory>
#include <deque>
#include <mutex>
#include <condition_variable>
#include <thread>
#include <vector>

namespace filesystem {

/**
 * Задача файловой операции.
 * Владеет буфером, содержит идентификацию соединения и результат.
 */
struct file_task_t {
    enum op_t { READ, WRITE, GET_INFO } op;

    int file_fd = -1;
    uint32_t file_id = 0;
    uint64_t offset = 0;
    std::unique_ptr<uint8_t[]> buffer;
    uint32_t size = 0;
    int64_t full_size = 0;        // ← из запроса (1102)
    bool is_crc = false;

    int32_t fd = -1;
    uint32_t client_id = 0;
    uint64_t packet_id = 0;

    int32_t result = 0;
    int32_t error = 0;
    uint32_t crc = 0;
};

/**
 * Асинхронный файловый клиент.
 * Пул потоков + eventfd для уведомления epoll.
 */
class FileClient {
public:
    FileClient();
    ~FileClient();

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
    int32_t eventFD() const { return event_fd; }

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
    bool Submit(std::unique_ptr<file_task_t> task);

    /**
     * Callback: задача завершена.
     * Вызывается из DataProcessing (главный поток).
     * @param task Завершённая задача (владение остаётся у клиента до конца вызова)
     */
    void (*OnFileResult)(file_task_t &task) = [](file_task_t &){};

private:
    void worker_loop();
    void OnEventFD();

    int event_fd = -1;
    size_t max_queue = 1024;
    bool stop = false;

    std::mutex mtx;
    std::condition_variable cv;
    std::deque<std::unique_ptr<file_task_t>> pending;

    std::mutex completed_mtx;
    std::deque<std::unique_ptr<file_task_t>> completed;

    std::vector<std::thread> workers;
};

} // namespace filesystem
#endif /* FILE_CLIENT_H */