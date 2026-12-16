#pragma once
#include "bookstore/session_context.h"
#include "bookstore/types.h"
#include <cstddef>
#include <optional>
#include <ostream>
#include <string>

namespace bookstore {
class SessionContext;

/**
 * @brief Domain manager for financial transactions, operation logs, and audit reports
 *
 * Persists financial transaction records and system operation logs on disk and
 * provides admin-only financial summary and reporting queries.
 */
class LogManager {
private:
    std::string finance_db_path_;
    std::string operation_db_path_;

    SessionContext& session_context_;

public:
    /**
     * @brief Construct a LogManager backed by finance and operation log databases
     *
     * @param finance_db_path Logical path prefix for the financial transaction database
     * @param operation_db_path Logical path prefix for the system operation log database
     * @param session_context Reference to the active login session stack
     */
    LogManager(const std::string& finance_db_path,
               const std::string& operation_db_path,
               SessionContext& session_context);

    /**
     * @brief Append a financial transaction record to the finance database
     */
    void record_finance();

    /**
     * @brief Append a system operation entry to the operation log database
     */
    void record_operation();

    /**
     * @brief Aggregate total income and expenditure over the most recent transactions ({7})
     *
     * @param count Number of most recent transactions to summarize
     * @return Aggregated financial summary, or std::nullopt when count is zero
     * @throws bookstore::BookStoreError if privilege check fails or count exceeds total transactions
     */
    std::optional<Summary> show_finance(std::size_t count);

    /**
     * @brief Write a formatted financial report to the given output stream ({7})
     *
     * @param out Destination output stream
     * @throws bookstore::BookStoreError if privilege check fails
     */
    void report_finance(const std::ostream& out);

    /**
     * @brief Write a formatted employee activity report to the given output stream ({7})
     *
     * @param out Destination output stream
     * @throws bookstore::BookStoreError if privilege check fails
     */
    void report_employee(const std::ostream& out);

    /**
     * @brief Write the full system operation and transaction log to the given output stream ({7})
     *
     * @param out Destination output stream
     * @throws bookstore::BookStoreError if privilege check fails
     */
    void show_log(const std::ostream& out);
};
} // namespace bookstore
