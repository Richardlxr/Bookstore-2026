#pragma once
#include "bookstore/session_context.h"
#include "bookstore/types.h"
#include <cstddef>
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
    std::string logic_path_;
    std::string finance_db_path_;
    std::string operation_db_path_;

    SessionContext& session_context_;

    FinanceDatabase finance_db;

public:
    /**
     * @brief Construct a LogManager backed by finance and operation log databases
     *
     * @param logic_path Base logical path prefix for the finance and operation log databases
     * @param session_context Reference to the active login session stack
     */
    LogManager(const std::string& logic_path, SessionContext& session_context);

    /**
     * @brief Append a financial transaction record to the finance database
     *
     * @param is_income true for sales revenue, false for procurement expenditure
     * @param money Transaction amount in integer cents
     */
    void record_finance(bool is_income, Money money);

    /**
     * @brief Append a system operation entry to the operation log database
     */
    void record_operation();

    /**
     * @brief Aggregate total income and expenditure over the most recent transactions ({7})
     *
     * @param count Number of most recent transactions to summarize (std::nullopt to aggregate all)
     * @return Pair of {income, expenditure} in cents, or {-1, -1} sentinel when count evaluates to zero
     * @throws bookstore::BookStoreError if privilege check fails or count exceeds total transactions
     */
    std::pair<Money, Money> show_finance(std::optional<std::size_t> count);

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
