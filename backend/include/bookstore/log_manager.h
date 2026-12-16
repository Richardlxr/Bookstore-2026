#pragma once
#include "bookstore/session_context.h"
#include "bookstore/types.h"
#include <cstddef>
#include <optional>
#include <ostream>
#include <string>
namespace bookstore {
class SessionContext;
class LogManager {
private:
    std::string finance_db_path_;
    std::string operation_db_path_;

    SessionContext& session_context_;

public:
    LogManager(const std::string& finance_db_path,
               const std::string& operation_db_path,
               SessionContext& session_context);

    void record_finance();

    void record_operation();

    std::optional<Summary> show_finance(std::size_t count);

    void report_finance(const std::ostream& out);

    void report_employee(const std::ostream& out);

    void show_log(const std::ostream& out);
};
} // namespace bookstore
