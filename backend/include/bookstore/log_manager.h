#pragma once
#include "bookstore/session_context.h"
#include "bookstore/types.h"
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace bookstore {
class SessionContext;

/**
 * @brief Domain manager for financial transactions, operation logs, and audit reports
 *
 * Persists financial transaction records (`finance_db_`) and system operation logs
 * (`operation_db_`) on disk and derives all admin-only summaries and reports directly
 * from these two underlying tables.
 */
class LogManager {
private:
    std::string logic_path_;
    std::string finance_db_path_;
    std::string operation_db_path_;

    SessionContext& session_context_;

    FinanceDatabase finance_db_;
    LogDatabase operation_db_;

    /**
     * @brief Read all financial transaction records ordered by transaction ID ascending
     *
     * @return Full ordered list of FinanceLog records from finance_db_
     */
    std::vector<FinanceLog> load_all_finance_logs();

    /**
     * @brief Read all operation log records ordered by log_id ascending
     *
     * @return Full ordered list of Log records from operation_db_
     */
    std::vector<Log> load_all_operation_logs();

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
     * @param operator_id User ID of the account performing the transaction
     * @param isbn ISBN of the book traded
     * @param quantity Number of copies sold or imported
     */
    void record_finance(bool is_income,
                        Money money,
                        const UserId& operator_id,
                        const Isbn& isbn,
                        std::uint64_t quantity);

    /**
     * @brief Append a system operation entry to the operation log database
     *
     * @param operator_id User ID of the invoking session (empty UserId for GUEST)
     * @param operator_privilege Effective privilege of the invoking session
     * @param behavior_type Auditable operation type performed
     * @param user_id Optional target account user ID affected by the operation
     * @param isbn Optional target book ISBN affected by the operation
     */
    void record_operation(const UserId& operator_id,
                          Privilege operator_privilege,
                          BehaviorType behavior_type,
                          const std::optional<UserId>& user_id = std::nullopt,
                          const std::optional<Isbn>& isbn = std::nullopt);

    /**
     * @brief Aggregate total income and expenditure over the most recent transactions ({7})
     *
     * @param count Number of most recent transactions to summarize (std::nullopt to aggregate all)
     * @return Pair of {income, expenditure} in cents, or {-1, -1} sentinel when count is explicitly zero
     * @throws bookstore::BookStoreError if privilege check fails or count exceeds total transactions
     */
    std::pair<Money, Money> show_finance(std::optional<std::size_t> count);

    /**
     * @brief Build a structured financial report from the full finance table ({7})
     *
     * @return FinanceReport containing totals, net profit, record count, and ordered finance details
     * @throws bookstore::BookStoreError if privilege check fails
     */
    FinanceReport report_finance();

    /**
     * @brief Build an employee activity report filtered to Privilege::EMPLOYEE ({3}) and grouped by operator_id ({7})
     *
     * @return EmployeeReport containing total count and per-employee ordered operation lists
     * @throws bookstore::BookStoreError if privilege check fails
     */
    EmployeeReport report_employee();

    /**
     * @brief Return the full ordered operation logs (all privileges {0}/{1}/{3}/{7}) and finance logs ({7})
     *
     * @return SystemLog containing all operation logs ordered by log_id and all finance logs ordered by id
     * @throws bookstore::BookStoreError if privilege check fails
     */
    SystemLog show_log();
};
} // namespace bookstore
