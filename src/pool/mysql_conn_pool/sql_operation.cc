
#include "sql_operation.h"

#include "mysql_conn.h"

void SQLOperation::Execute(MySQLConn *conn)
{
    auto result = conn->Query(sql_);
    promise_.set_value(std::unique_ptr<sql::ResultSet>(result));
}
