#pragma once
#include <regex>
#include <stdexcept>
#include <string>
#include <type_traits>

namespace validation {

/**
 * @brief Exception thrown when a fluent validation check fails
 */
class ValidationError : public std::runtime_error {
    using std::runtime_error::runtime_error;
};

namespace detail {

/**
 * @brief Type trait checking whether @p T is an instantiation of std::basic_string
 *
 * @tparam T Type to inspect
 */
template <class T> struct is_basic_string : std::false_type {};

template <class CharT, class Traits, class Alloc>
struct is_basic_string<std::basic_string<CharT, Traits, Alloc>> : std::true_type {};

/**
 * @brief Fluent chainable validator bound to a target value
 *
 * @tparam T Type of the validated value
 */
template <class T> class Validator {
private:
    const T& data_{}; ///< Reference to target value (avoids object slicing)
    bool negated_;    ///< Whether subsequent checks are logically negated

    /**
     * @brief Evaluate a single predicate condition with the current negation flag
     *
     * @param condition Raw predicate result before applying negation
     * @return Reference to this validator for chaining
     * @throws ValidationError if the effective condition fails
     */
    Validator& validate(bool condition) {
        bool passed = condition != negated_;

        if (passed) {
            return *this;
        }
        throw ValidationError("Failed Validation");
    }

public:
    Validator& And; ///< No-op language chain connector referring to *this
    Validator& Or;  ///< No-op language chain connector referring to *this
    Validator& but; ///< No-op language chain connector referring to *this

    /**
     * @brief Construct a validator bound to a target value
     *
     * @param data Target value to validate
     */
    explicit Validator(const T& data)
        : data_(data), negated_(false), And(*this), Or(*this), but(*this) {}

    /**
     * @brief Assert that the target value is greater than or equal to @p comp
     *
     * @param comp Lower bound to compare against
     * @return Reference to this validator for chaining
     * @throws ValidationError if the check fails
     */
    Validator& ge(const T& comp) { return validate(data_ >= comp); }

    /**
     * @brief Assert that the target value is less than or equal to @p comp
     *
     * @param comp Upper bound to compare against
     * @return Reference to this validator for chaining
     * @throws ValidationError if the check fails
     */
    Validator& le(const T& comp) { return validate(data_ <= comp); }

    /**
     * @brief Assert that the target value equals @p comp
     *
     * @tparam V Comparable value type
     * @param comp Expected value
     * @return Reference to this validator for chaining
     * @throws ValidationError if the check fails
     */
    template <class V> Validator& toBe(const V& comp) { return validate(data_ == comp); }

    /**
     * @brief Assert that the target object is dynamically an instance of derived type @p U
     *
     * Fails to compile if @p U is not derived from @p T.
     *
     * @tparam U Target derived type
     * @return Reference to this validator for chaining
     * @throws ValidationError if the runtime type check fails
     */
    template <class U> Validator& toBe() {
        static_assert(std::is_base_of_v<T, U>, "U must be derived from T");

        return validate(dynamic_cast<const U*>(&data_) != nullptr);
    }

    /**
     * @brief Assert that the target value matches at least one of the given candidates
     *
     * @tparam First First candidate type
     * @tparam Args Remaining candidate types
     * @param first First candidate value (enforces at least one argument)
     * @param args Additional candidate values
     * @return Reference to this validator for chaining
     * @throws ValidationError if none of the candidates match (or any match when negated)
     */
    template <class First, class... Args>
    Validator& toBeOneOf(const First& first, const Args&... args) {
        return validate((data_ == first) || ((data_ == args) || ...));
    }

    /**
     * @brief Toggle negation for all subsequent assertions in the chain
     *
     * @return Reference to this validator for chaining
     */
    Validator& Not() {
        negated_ = !negated_;
        return *this;
    }

    /**
     * @brief Assert that every character in the target string appears in @p other
     *
     * @param other Allowed character set string
     * @return Reference to this validator for chaining
     * @throws ValidationError if the check fails
     */
    Validator& toBeConsistedOf(const T& other)
        requires is_basic_string<T>::value
    {
        if (!negated_) {
            for (const auto& ch : data_) {
                if (other.find(ch) == T::npos) {
                    throw ValidationError("Failed Validation");
                }
            }
            return *this;
        } else {
            for (const auto& ch : data_) {
                if (other.find(ch) == T::npos) {
                    return *this;
                }
            }
            throw ValidationError("Failed Validation");
        }
    }

    /**
     * @brief Assert that the entire target string matches the regular expression @p other
     *
     * @param other Regular expression pattern string
     * @return Reference to this validator for chaining
     * @throws ValidationError if the check fails
     */
    Validator& toMatch(const T& other)
        requires is_basic_string<T>::value
    {
        using CharT = typename T::value_type;

        std::basic_regex<CharT> pattern(other);

        return validate(std::regex_match(data_, pattern));
    }
};

} // namespace detail

/**
 * @brief Create a fluent validator for @p data
 *
 * @tparam T Type of the value to validate
 * @param data Value to validate
 * @return Validator instance supporting method chaining
 */
template <class T> detail::Validator<T> expect(const T& data) { return detail::Validator<T>(data); }

} // namespace validation
