#include "highload/tcp_server.h"
#include "database/db_client.h"
#include <cstdio>
#include <memory>

using namespace highload;
using namespace highload::types;

#ifdef DATABASE_CLIENT

// Реализация абстрактного DB-клиента для демо
class DemoDbClient : public database::AbstractDbClient {
public:
    // Открытые методы (уже есть реализация в AbstractDbClient, не трогаем)
    
protected:
    // Реализация всех чисто виртуальных методов
    database::db_connection_t* NewConnection() override {
        printf("[DemoDbClient] NewConnection\n");
        return new database::db_connection_t();
    }
    
    void DoConnect(database::db_connection_t* conn) override {
        printf("[DemoDbClient] DoConnect\n");
        conn->status = database::CONNECTION_READY; // симулируем успех
    }
    
    bool CheckConnect(database::db_connection_t* conn) override {
        printf("[DemoDbClient] CheckConnect\n");
        return conn->status == database::CONNECTION_READY;
    }
    
    void DoQuery(database::db_connection_t* conn) override {
        printf("[DemoDbClient] DoQuery\n");
        // Здесь можно обработать запрос
    }
    
    void CheckResult(database::db_connection_t* conn) override {
        printf("[DemoDbClient] CheckResult\n");
        // Симулируем успешный результат
        if (conn->query) {
            conn->query->status = database::RESULT_OK;
        }
        Result(conn); // вызываем Result из базового класса
    }
    
    void DoPing(database::db_connection_t* conn) override {
        printf("[DemoDbClient] DoPing\n");
        // Ничего не делаем
    }
};

#endif

class DemoServer : public TCPServer {
public:
    DemoServer() {
#ifdef DATABASE_CLIENT
        db_client = new DemoDbClient();
        printf("DemoServer: DATABASE_CLIENT enabled\n");
#endif
    }
    
    ~DemoServer() {
#ifdef DATABASE_CLIENT
        delete db_client;
#endif
    }
    
    void OnReadData(context_data_t cx) override {
        // Эхо
        SendData(cx.connection, cx.connection->input.data.get(), cx.connection->input.size);
    }
};

int main() {
    DemoServer server;
    
    auto port = std::make_unique<server_port_t>();
    port->name = "demo";
    port->port = 6999;
    port->max_conns = 100;
    port->connect_timeout = 60;
    port->max_header_size = 2048;
    
    if (!server.AddListenSocket(std::move(port))) {
        fprintf(stderr, "Failed to add listen socket\n");
        return 1;
    }
    
    printf("Demo server started on port 6999 (with DB stub)\n");
    printf("Press Enter to stop.\n");
    server.Start();
    getchar();
    server.Close();
    
    return 0;
}