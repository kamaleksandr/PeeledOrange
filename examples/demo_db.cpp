#include "highload/tcp_server.h"
#include "database/db_client.h"
#include <cstdio>
#include <memory>

using namespace highload;
using namespace highload::types;

#ifdef DATABASE_CLIENT

class DemoDbClient : public database::AbstractDbClient {
public:
    DemoDbClient(database::db_config_t &cfg) {
        config = cfg;
    }

protected:
    database::db_connection_t* NewConnection() override {
        printf(" [DemoDbClient] NewConnection\n");
        return new database::db_connection_t();
    }

    void DoConnect(database::db_connection_t* conn) override {
        printf(" [DemoDbClient] DoConnect\n");
        conn->status = database::CONNECTION_READY;
    }

    bool CheckConnect(database::db_connection_t* conn) override {
        printf(" [DemoDbClient] CheckConnect\n");
        return conn->status == database::CONNECTION_READY;
    }

    void DoQuery(database::db_connection_t* conn) override {
        printf(" [DemoDbClient] DoQuery\n");
    }

    void CheckResult(database::db_connection_t* conn) override {
        printf(" [DemoDbClient] CheckResult\n");
        if (conn->query) {
            conn->query->status = database::RESULT_OK;
        }
        Result(conn);
    }

    void DoPing(database::db_connection_t* conn) override {
        printf(" [DemoDbClient] DoPing\n");
    }
};

#endif

class DemoServer : public TCPServer {
public:
    void OnReadData(context_data_t cx) override {
        SendData(cx, cx.connection->input.data.get(), cx.connection->input.size);
    }
};

int main() {
    DemoServer server;

#ifdef DATABASE_CLIENT
    database::db_config_t config;
    config.host = "localhost";
    config.port = 5432;
    config.user = "postgres";
    config.pwd = "password";
    config.database = "postgres";
    config.schema = "public";
    config.conns_count = 1;
    config.max_queue_size = 1024;
    config.connect_timeout = 5;
    config.query_timeout = 5;

    DemoDbClient *pc = new DemoDbClient(config);
    server.db_client = pc;
    server.db_clients.push_back(std::unique_ptr<database::AbstractDbClient>(pc));
    printf(" [DemoServer] DATABASE_CLIENT enabled\n");
#else
    printf(" [DemoServer] DATABASE_CLIENT NOT defined\n");
#endif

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