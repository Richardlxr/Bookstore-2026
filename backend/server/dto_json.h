#pragma once

#include "bookstore/types.h"
#include <cstdint>
#include <nlohmann/json.hpp>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace bookstore::server {

/// API version exposed in health probes and OpenAPI contract
inline constexpr std::string_view API_VERSION = "1.0.0";

/**
 * @brief Convert a BehaviorType enum value into its OpenAPI string representation
 *
 * @param behavior Auditable operation type
 * @return Uppercase string matching the OpenAPI BehaviorType enum
 */
std::string_view behavior_type_to_string(BehaviorType behavior) noexcept;

/**
 * @brief Construct a standardized OpenAPI ErrorResponse JSON envelope
 *
 * @param code Machine-readable ErrorCode string
 * @param message Human-readable error message
 * @return JSON object `{ "error": { "code": ..., "message": ... } }`
 */
nlohmann::json make_error_json(std::string_view code, std::string_view message);

/**
 * @brief Serialize a SessionContext stack snapshot into SessionStateResponse JSON
 *
 * @param stack Session frames ordered from bottom to top
 * @return JSON object matching the OpenAPI SessionStateResponse schema
 */
nlohmann::json serialize_session_state(const std::vector<Session>& stack);

/**
 * @brief Serialize an AccountRecord into AccountSummary JSON without exposing password
 *
 * @param record Persistent account record
 * @param is_logged_in Whether the account is present in the active session stack
 * @return JSON object matching the OpenAPI AccountSummary schema
 */
nlohmann::json serialize_account_summary(const AccountRecord& record, bool is_logged_in);

/**
 * @brief Serialize a BookInfo record into BookInfo JSON
 *
 * @param book Persistent book record
 * @return JSON object matching the OpenAPI BookInfo schema
 */
nlohmann::json serialize_book_info(const BookInfo& book);

/**
 * @brief Serialize a FinanceLog entry into FinanceRecord JSON
 *
 * @param log Persistent financial transaction record
 * @return JSON object matching the OpenAPI FinanceRecord schema
 */
nlohmann::json serialize_finance_record(const FinanceLog& log);

/**
 * @brief Serialize a show_finance result into FinanceSummaryResponse JSON
 *
 * @param count Optional requested transaction count (std::nullopt for all)
 * @param totals Income/cost pair in cents, or {-1, -1} sentinel when count is explicitly 0
 * @return JSON object matching the OpenAPI FinanceSummaryResponse schema
 */
nlohmann::json serialize_finance_summary(std::optional<std::int32_t> count,
                                         std::pair<Money, Money> totals);

/**
 * @brief Serialize a FinanceReport into FinanceReportResponse JSON
 *
 * @param report Structured financial report from LogManager
 * @return JSON object matching the OpenAPI FinanceReportResponse schema
 */
nlohmann::json serialize_finance_report(const FinanceReport& report);

/**
 * @brief Serialize a Log entry into OperationLogEntry JSON
 *
 * @param entry Persistent system operation log entry
 * @return JSON object matching the OpenAPI OperationLogEntry schema
 */
nlohmann::json serialize_operation_log(const Log& entry);

/**
 * @brief Serialize an EmployeeReport into EmployeeReportResponse JSON
 *
 * @param report Structured employee activity report from LogManager
 * @return JSON object matching the OpenAPI EmployeeReportResponse schema
 */
nlohmann::json serialize_employee_report(const EmployeeReport& report);

/**
 * @brief Serialize a SystemLog into SystemLogResponse JSON
 *
 * @param system_log Full ordered operation and finance logs from LogManager
 * @return JSON object matching the OpenAPI SystemLogResponse schema
 */
nlohmann::json serialize_system_log(const SystemLog& system_log);

} // namespace bookstore::server
