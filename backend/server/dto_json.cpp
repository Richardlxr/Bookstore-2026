#include "dto_json.h"

namespace bookstore::server {

using nlohmann::json;

std::string_view behavior_type_to_string(BehaviorType behavior) noexcept {
    switch (behavior) {
        case BehaviorType::SU:
            return "SU";
        case BehaviorType::LOGOUT:
            return "LOGOUT";
        case BehaviorType::REGISTER:
            return "REGISTER";
        case BehaviorType::PASSWD:
            return "PASSWD";
        case BehaviorType::USERADD:
            return "USERADD";
        case BehaviorType::DELETE:
            return "DELETE";
        case BehaviorType::SELECT:
            return "SELECT";
        case BehaviorType::MODIFY:
            return "MODIFY";
        case BehaviorType::IMPORT:
            return "IMPORT";
        case BehaviorType::BUY:
            return "BUY";
    }
    return "SU";
}

json make_error_json(std::string_view code, std::string_view message) {
    return json{
        {"error",
         {
             {"code", code},
             {"message", message},
         }},
    };
}

json serialize_session_state(const std::vector<Session>& stack) {
    json frames = json::array();
    for (const auto& frame : stack) {
        frames.push_back(json{
            {"userId", frame.user_id.c_str()},
            {"privilege", static_cast<int>(frame.privilege)},
            {"selectedIsbn", frame.isbn.has_value() ? json(frame.isbn->c_str()) : json(nullptr)},
        });
    }

    const bool authenticated = !stack.empty();
    json current_user_id = authenticated ? json(stack.back().user_id.c_str()) : json(nullptr);
    const int current_privilege = authenticated ? static_cast<int>(stack.back().privilege)
                                                : static_cast<int>(Privilege::GUEST);
    json selected_isbn = (authenticated && stack.back().isbn.has_value())
                             ? json(stack.back().isbn->c_str())
                             : json(nullptr);

    return json{
        {"isAuthenticated", authenticated},
        {"currentUserId", std::move(current_user_id)},
        {"currentPrivilege", current_privilege},
        {"selectedIsbn", std::move(selected_isbn)},
        {"depth", stack.size()},
        {"stack", std::move(frames)},
    };
}

json serialize_account_summary(const AccountRecord& record, bool is_logged_in) {
    // Password is intentionally excluded so credentials never cross the HTTP boundary.
    return json{
        {"userId", record.user_id.c_str()},
        {"username", record.user_name.c_str()},
        {"privilege", static_cast<int>(record.privilege)},
        {"isLoggedIn", is_logged_in},
    };
}

json serialize_book_info(const BookInfo& book) {
    json keyword_list = json::array();
    if (book.keywords.size() > 0) {
        for (const auto& token : split_keywords(book.keywords)) {
            keyword_list.push_back(token.c_str());
        }
    }

    return json{
        {"isbn", book.isbn.c_str()},
        {"name", book.name.c_str()},
        {"author", book.author.c_str()},
        {"keywords", book.keywords.c_str()},
        {"keywordList", std::move(keyword_list)},
        {"stock", book.stock},
        {"priceCents", book.price},
        {"price", format_money(book.price)},
    };
}

json serialize_finance_record(const FinanceLog& log) {
    return json{
        {"id", log.id},
        {"isIncome", log.is_income},
        {"amountCents", log.money},
        {"amount", format_money(log.money)},
        {"operatorId", log.operator_id.c_str()},
        {"isbn", log.isbn.c_str()},
        {"quantity", log.quantity},
    };
}

json serialize_finance_summary(std::optional<std::int32_t> count, std::pair<Money, Money> totals) {
    const bool is_empty = (totals.first == -1 && totals.second == -1);
    const Money income_cents = is_empty ? 0 : totals.first;
    const Money cost_cents = is_empty ? 0 : totals.second;

    return json{
        {"count", count.has_value() ? json(*count) : json(nullptr)},
        {"isEmpty", is_empty},
        {"incomeCents", income_cents},
        {"income", format_money(income_cents)},
        {"costCents", cost_cents},
        {"cost", format_money(cost_cents)},
    };
}

json serialize_finance_report(const FinanceReport& report) {
    json records = json::array();
    for (const auto& entry : report.finance_logs) {
        records.push_back(serialize_finance_record(entry));
    }

    return json{
        {"totalIncomeCents", report.total_income},
        {"totalIncome", format_money(report.total_income)},
        {"totalCostCents", report.total_cost},
        {"totalCost", format_money(report.total_cost)},
        {"netProfitCents", report.net_profit},
        {"netProfit", format_money(report.net_profit)},
        {"totalRecordCount", report.total_record_count},
        {"records", std::move(records)},
    };
}

json serialize_operation_log(const Log& entry) {
    return json{
        {"logId", entry.log_id},
        {"operatorId", entry.operator_id.c_str()},
        {"operatorPrivilege", static_cast<int>(entry.operator_privilege)},
        {"behaviorType", behavior_type_to_string(entry.behavior_type)},
        {"targetUserId", entry.user_id.has_value() ? json(entry.user_id->c_str()) : json(nullptr)},
        {"targetIsbn", entry.isbn.has_value() ? json(entry.isbn->c_str()) : json(nullptr)},
    };
}

json serialize_employee_report(const EmployeeReport& report) {
    json employees = json::array();
    for (const auto& activity : report.employees) {
        json operations = json::array();
        for (const auto& entry : activity.operations) {
            operations.push_back(serialize_operation_log(entry));
        }

        employees.push_back(json{
            {"operatorId", activity.operator_id.c_str()},
            {"operationCount", activity.operation_count},
            {"operations", std::move(operations)},
        });
    }

    return json{
        {"totalOperationCount", report.total_operation_count},
        {"employees", std::move(employees)},
    };
}

json serialize_system_log(const SystemLog& system_log) {
    json operation_logs = json::array();
    for (const auto& entry : system_log.operation_logs) {
        operation_logs.push_back(serialize_operation_log(entry));
    }

    json finance_logs = json::array();
    for (const auto& entry : system_log.finance_logs) {
        finance_logs.push_back(serialize_finance_record(entry));
    }

    return json{
        {"operationLogs", std::move(operation_logs)},
        {"financeLogs", std::move(finance_logs)},
    };
}

} // namespace bookstore::server
