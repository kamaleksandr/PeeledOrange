#include <iostream>
#include <memory>
#include <cstring>
#include <unistd.h>
#include <fcntl.h>

#include "highload/tcp_server.h"
#include "filesystem/file_client.h"
#include "common/common.h"

using namespace common;
using namespace highload;
using namespace highload::types;
using namespace filesystem;

class FileDemoServer : public TCPServer {
public:
    FileDemoServer() {
        instance = this;
        fs_client.reset(new FileClient);
    }

    bool Start() {
        if (!fs_client->Open(4, 256)) {
            printf(" [FileDemo] FileClient open failed\n");
            return false;
        }

        if (!addFD(fs_client->eventFD(), EPOLLIN)) {
            printf(" [FileDemo] addFD failed\n");
            fs_client->Close();
            return false;
        }

        fs_client->OnResult = onFileResultStatic;
	
        if (!TCPServer::Open())      // ← Open (проверки)
        	return false;
  

    TCPServer::Start();            // ← Start (запуск потока)
    return true;
    }

    void OnConnect(context_data_t &cx) override {
        printf(" [FileDemo] Client connected: fd=%d\n", cx.connection->sock_fd);
    }

void OnReadData(context_data_t cx) override {
    printf(" [FileDemo] OnReadData size=%u pos=%u\n",
        cx.connection->input.size, cx.connection->input.pos);

    while (cx.connection->input.pos < cx.connection->input.size) {
        uint8_t *data = cx.connection->input.data.get() + cx.connection->input.pos;
        char cmd = (char) *data;
        cx.connection->input.pos += 1;

        // Игнорируем перевод строки и возврат каретки
        if (cmd == '\n' || cmd == '\r') continue;

        printf(" [FileDemo] cmd=%c\n", cmd);

        switch (cmd) {
            case 'R': submitRead(cx); break;
            case 'W': submitWrite(cx); break;
            case 'I': submitInfo(cx); break;
            default:
                printf(" [FileDemo] Unknown command: %c\n", cmd);
                break;
        }
    }
}

    void OnDisconnect(context_data_t &cx) override {
        printf(" [FileDemo] Client disconnected: fd=%d\n", cx.connection->sock_fd);
    }

    static void onFileResultStatic(pool_task_t &task) {
        if (instance) instance->onFileResult(static_cast<file_task_t&>(task));
    }

    void onFileResult(file_task_t &task) {
        printf(" [FileDemo] onFileResult op=%d error=%d\n", task.op, task.error);

        context_data_t cx;
        if (!getContext(task.fd, cx)) {
            printf(" [FileDemo] getContext failed for fd=%d\n", task.fd);
            return;
        }

        if (task.error) {
            printf(" [FileDemo] File error: %d\n", task.error);
            SendData(cx, "ERR", 3);
            return;
        }

        switch (task.op) {
            case file_task_t::READ: {
                printf(" [FileDemo] READ: %u bytes, full=%lld\n",
                    task.size, (long long) task.full_size);
                SendData(cx, task.buffer.get(), task.size);
                break;
            }
            case file_task_t::WRITE: {
                printf(" [FileDemo] WRITE: %u bytes, full=%lld\n",
                    task.size, (long long) task.full_size);
                SendData(cx, "OK", 2);
                break;
            }
            case file_task_t::GET_INFO: {
                printf(" [FileDemo] INFO: full=%lld, crc=%u\n",
                    (long long) task.full_size, task.crc);
                char buf[64];
                int n = snprintf(buf, sizeof (buf),
                    "size=%lld crc=%u\n",
                    (long long) task.full_size, task.crc);
                SendData(cx, buf, n);
                break;
            }
        }
    }

private:
    static FileDemoServer *instance;

    void submitRead(context_data_t &cx) {
        auto task = std::make_unique<file_task_t>();
        task->op = file_task_t::READ;
        task->file_id = 1;
        task->offset = 0;
        task->size = 4096;
        task->fd = cx.connection->sock_fd;
        task->is_crc = false;

        if (!fs_client->Submit(std::move(task))) {
            printf(" [FileDemo] File queue overloaded\n");
            SendData(cx, "BUSY", 4);
        }
    }

    void submitWrite(context_data_t &cx) {
        auto task = std::make_unique<file_task_t>();
        task->op = file_task_t::WRITE;
        task->file_id = 1;
        task->offset = 0;
        task->size = 5;
        task->buffer.reset(new uint8_t[5]);
        memcpy(task->buffer.get(), "Hello", 5);
        task->fd = cx.connection->sock_fd;
        task->is_crc = true;

        if (!fs_client->Submit(std::move(task))) {
            printf(" [FileDemo] File queue overloaded\n");
            SendData(cx, "BUSY", 4);
        }
    }

    void submitInfo(context_data_t &cx) {
        auto task = std::make_unique<file_task_t>();
        task->op = file_task_t::GET_INFO;
        task->file_id = 1;
        task->fd = cx.connection->sock_fd;

        if (!fs_client->Submit(std::move(task))) {
            printf(" [FileDemo] File queue overloaded\n");
            SendData(cx, "BUSY", 4);
        }
    }
};

FileDemoServer *FileDemoServer::instance = nullptr;

int main() {
    FileDemoServer server;

    auto port = std::make_unique<server_port_t>();
    port->name = "file_demo";
    port->port = 6999;
    port->max_conns = 100;
    port->connect_timeout = 60;
    port->max_header_size = 2048;

    if (!server.AddListenSocket(std::move(port))) {
        fprintf(stderr, "Failed to add listen socket\n");
        return 1;
    }

    if (!server.Start()) {
        fprintf(stderr, "Failed to start server\n");
        return 1;
    }

    printf("File demo server started on port 6999\n");
    printf("Commands: R=READ, W=WRITE, I=INFO\n");
    printf("Press Ctrl+C to stop.\n");

    // Ждём вечно (Ctrl+C — завершение)
    while (true) {
        sleep(1);
    }

    return 0;
}