#pragma once
#include <fstream>
#include <string>

namespace database {
template <class Key, class Value> class DataBase {
private:
    static constexpr std::size_t KEY_SIZE = sizeof(Key);
    static constexpr std::size_t VALUE_SIZE = sizeof(Value);

public:
};
} // namespace database