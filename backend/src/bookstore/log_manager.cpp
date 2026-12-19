#include "bookstore/log_manager.h"

#include <map>
#include <utility>

namespace bookstore {

LogManager::LogManager(const std::string& logic_path, SessionContext& session_context)
    : logic_path_(logic_path), finance_db_path_(logic_path + "_finance_log"),
      operation_db_path_(logic_path + "_operation_log"), session_context_(session_context),
      finance_db_(finance_db_path_), operation_db_(operation_db_path_) {}

std::vector<FinanceLog> LogManager::load_all_finance_logs() {
    std::vector<FinanceLog> logs{};
    logs.reserve(finance_db_.size());

    for (const auto& entry : finance_db_) {
        logs.push_back(entry.value);
    }

    return logs;
}

std::vector<Log> LogManager::load_all_operation_logs() {
    std::vector<Log> logs{};
    logs.reserve(operation_db_.size());

    for (const auto& entry : operation_db_) {
        logs.push_back(entry.value);
    }

    return logs;
}

std::pair<Money, Money> LogManager::show_finance(std::optional<std::size_t> count) {
    session_context_.require_privilege(Privilege::ADMIN);

    const std::size_t total = finance_db_.size();

    if (!count.has_value()) {
        if (total == 0) {
            return {0, 0};
        }
        count = total;
    } else if (count.value() == 0) {
        return {-1, -1};
    }

    if (count.value() > total) {
        throw BookStoreError("Invalid argument");
    }

    Money income = 0;
    Money cost = 0;

    auto it = finance_db_.end();
    std::size_t pushed_num = 0;

    while (it != finance_db_.begin() && pushed_num < count.value()) {
        --it;
        const auto& finance_log_data = it->value;
        if (finance_log_data.is_income) {
            income += finance_log_data.money;
        } else {
            cost += finance_log_data.money;
        }
        ++pushed_num;
    }

    return {income, cost};
}

void LogManager::record_finance(bool is_income,
                                Money money,
                                const UserId& operator_id,
                                const Isbn& isbn,
                                std::uint64_t quantity) {
    // Append-only table: monotonically increasing ID starting at 1.
    const std::size_t id = finance_db_.size() + 1;
    FinanceLog new_log{};
    new_log.id = id;
    new_log.is_income = is_income;
    new_log.money = money;
    new_log.operator_id = operator_id;
    new_log.isbn = isbn;
    new_log.quantity = quantity;

    finance_db_.insert({id, new_log});
}

void LogManager::record_operation(const UserId& operator_id,
                                  Privilege operator_privilege,
                                  BehaviorType behavior_type,
                                  const std::optional<UserId>& user_id,
                                  const std::optional<Isbn>& isbn) {
    // Append-only table: monotonically increasing log_id starting at 1.
    const std::uint64_t log_id = static_cast<std::uint64_t>(operation_db_.size()) + 1;
    Log new_log{};
    new_log.log_id = log_id;
    new_log.operator_id = operator_id;
    new_log.operator_privilege = operator_privilege;
    new_log.behavior_type = behavior_type;
    new_log.user_id = user_id;
    new_log.isbn = isbn;

    operation_db_.insert({log_id, new_log});
}

FinanceReport LogManager::report_finance() {
    session_context_.require_privilege(Privilege::ADMIN);

    FinanceReport report{};
    report.finance_logs = load_all_finance_logs();
    report.total_record_count = static_cast<std::uint64_t>(report.finance_logs.size());

    for (const auto& entry : report.finance_logs) {
        if (entry.is_income) {
            report.total_income += entry.money;
        } else {
            report.total_cost += entry.money;
        }
    }

    report.net_profit = report.total_income - report.total_cost;
    return report;
}

EmployeeReport LogManager::report_employee() {
    session_context_.require_privilege(Privilege::ADMIN);

    const auto all_operations = load_all_operation_logs();

    std::map<UserId, std::vector<Log>> grouped{};
    for (const auto& entry : all_operations) {
        if (entry.operator_privilege != Privilege::EMPLOYEE) {
            continue;
        }
        grouped[entry.operator_id].push_back(entry);
    }

    EmployeeReport report{};
    report.employees.reserve(grouped.size());

    for (auto& [operator_id, operations] : grouped) {
        EmployeeActivity activity{};
        activity.operator_id = operator_id;
        activity.operation_count = static_cast<std::uint64_t>(operations.size());
        report.total_operation_count += activity.operation_count;
        activity.operations = std::move(operations);
        report.employees.push_back(std::move(activity));
    }

    return report;
}

SystemLog LogManager::show_log() {
    session_context_.require_privilege(Privilege::ADMIN);

    SystemLog result{};
    result.operation_logs = load_all_operation_logs();
    result.finance_logs = load_all_finance_logs();
    return result;
}

} // namespace bookstore
