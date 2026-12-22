#include "mysql_conn_pool.h"
#include "mysql_config.h"
#include "async_processor.h"
#include <cppconn/resultset.h>
#include <iostream>
#include <thread>
#include <chrono>
#include <cstdlib>

void HandleQueryResult(std::unique_ptr<sql::ResultSet> res)
{
    if (!res) {
        std::cerr << "query failed or connection pool is unavailable" << std::endl;
        return;
    }

    while (res->next())
    {
        std::cout << "cid: " << res->getInt("cid") << " caption: " << res->getString("caption") << std::endl;
    }
}

int main()
{
    MySQLConfig config;
    config.host = "127.0.0.1";
    config.port = 3306;
    config.user = "root";
    const char *password = std::getenv("MYSQL_PASSWORD");
    config.password = password ? password : "";
    config.pool_size = 4;
    config.heartbeat_interval_s = 30;
    config.database = "edu_svc";

    MySQLConnPool *pool1 = MySQLConnPool::GetInstance(config);
    if (!pool1) {
        std::cerr << "failed to initialize mysql connection pool" << std::endl;
        return 1;
    }

    AsyncProcessor response_handler;

    auto query_callback1 = pool1->Query("SELECT * FROM class", HandleQueryResult);
    response_handler.AddQueryCallback(std::move(query_callback1));

    while (true)
    {
        response_handler.InvokeIfReady();
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    return 0;
}
