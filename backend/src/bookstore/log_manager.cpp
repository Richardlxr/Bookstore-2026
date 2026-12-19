#include "bookstore/log_manager.h"

namespace bookstore {

LogManager::LogManager(const std::string& logic_path, SessionContext& session_context)
    : finance_db_path_(logic_path + "_finance_log"), operation_db_path_("_opration_log"),
      session_context_(session_context), finance_db(finance_db_path_) {}

std::pair<Money, Money> LogManager::show_finance(std::optional<std::size_t> count) {
    session_context_.require_privilege(Privilege::ADMIN);

    if (!count.has_value()) {
        count = finance_db.size();
    }

    if (count > finance_db.size() || count < 0) {
        throw BookStoreError("Invalid argument");
    }

    if (count.value() == 0) {
        return {-1, -1};
    }

    Money income = 0;
    Money cost = 0;

    auto it = finance_db.end();

    std::size_t pushed_num = 0;

    while (it != finance_db.begin() && pushed_num < count.value()) {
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

void LogManager::record_finance(bool is_income, Money money) {
    // NOTE: 不支持删改
    std::size_t id = finance_db.size() + 1;
    FinanceLog new_log;
    new_log.id = id;
    new_log.is_income = is_income;
    new_log.money = money;

    finance_db.insert({id, new_log});
}

} // namespace bookstore
