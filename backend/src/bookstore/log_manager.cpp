#include "bookstore/log_manager.h"

namespace bookstore {

LogManager::LogManager(const std::string& finance_db_path,
                       const std::string& operation_db_path,
                       SessionContext& session_context)
    : finance_db_path_(finance_db_path), operation_db_path_(operation_db_path),
      session_context_(session_context) {}

} // namespace bookstore
