#include <cstdio>

#include "highload/tcp_server.h"

using namespace highload;
using namespace types;

class EchoServer : public TCPServer {
public:
void OnReadData(context_data_t cx) override {
    if (!cx.connection) {
        fprintf(stderr, " [Echo] cx.connection is null\n");
        return;
    }
    if (!cx.connection->input.data) {
        fprintf(stderr, " [Echo] input.data is null\n");
        return;
    }
    if (cx.connection->input.size > cx.connection->input.capacity) {
        fprintf(stderr, " [Echo] input.size > capacity\n");
        return;
    }
    SendData(cx, cx.connection->input.data.get(), cx.connection->input.size);
    printf("Echoed %d bytes\n", cx.connection->input.size);
}    
    void OnConnect(context_data_t& cx) override {
        printf("Client %d connected\n", cx.connection->sock_fd);
    }
    
    void OnDisconnect(context_data_t& cx) override {
        printf("Client %d disconnected\n", cx.connection->sock_fd);
    }
};

int main() {
    EchoServer server;
    
    auto port = std::make_unique<server_port_t>();
    port->name = "echo";
    port->port = 6999;
    port->max_conns = 100;
    port->connect_timeout = 60;
    port->max_header_size = 2048;
    
    if (!server.AddListenSocket(std::move(port))) {
        fprintf(stderr, "Failed to add listen socket\n");
        return 1;
    }
    
    printf("Echo server started on port 6999. Press Enter to stop.\n");
    server.Start();
    getchar();
    server.Close();
    return 0;
}