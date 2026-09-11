#pragma once

#include <variant>
#include <utility>
#include <type_traits>
#include <stdexcept>

namespace logicpp::verilog {

template <typename E>
class Unexpected {
public:
    constexpr explicit Unexpected(const E& e) : error_(e) {}
    constexpr explicit Unexpected(E&& e) : error_(std::move(e)) {}

    [[nodiscard]] constexpr const E& error() const& noexcept { return error_; }
    [[nodiscard]] constexpr E& error() & noexcept { return error_; }
    [[nodiscard]] constexpr const E&& error() const&& noexcept { return std::move(error_); }
    [[nodiscard]] constexpr E&& error() && noexcept { return std::move(error_); }

    [[nodiscard]] constexpr const E& value() const& noexcept { return error_; }
    [[nodiscard]] constexpr E& value() & noexcept { return error_; }

private:
    E error_;
};

template <typename E>
Unexpected(E) -> Unexpected<E>;

template <typename E>
constexpr Unexpected<std::decay_t<E>> unexpected(E&& e) {
    return Unexpected<std::decay_t<E>>(std::forward<E>(e));
}

template <typename T, typename E>
class Expected {
public:
    constexpr Expected(const T& val) : data_(std::in_place_index<0>, val) {}
    constexpr Expected(T&& val) : data_(std::in_place_index<0>, std::move(val)) {}

    template <typename Err>
    constexpr Expected(const Unexpected<Err>& u) : data_(std::in_place_index<1>, u.error()) {}

    template <typename Err>
    constexpr Expected(Unexpected<Err>&& u) : data_(std::in_place_index<1>, std::move(u.error())) {}

    [[nodiscard]] constexpr bool has_value() const noexcept {
        return data_.index() == 0;
    }

    constexpr explicit operator bool() const noexcept {
        return has_value();
    }

    [[nodiscard]] constexpr T& operator*() & noexcept {
        return std::get<0>(data_);
    }

    [[nodiscard]] constexpr const T& operator*() const& noexcept {
        return std::get<0>(data_);
    }

    [[nodiscard]] constexpr T&& operator*() && noexcept {
        return std::get<0>(std::move(data_));
    }

    [[nodiscard]] constexpr const T&& operator*() const&& noexcept {
        return std::get<0>(std::move(data_));
    }

    [[nodiscard]] constexpr T* operator->() noexcept {
        return &std::get<0>(data_);
    }

    [[nodiscard]] constexpr const T* operator->() const noexcept {
        return &std::get<0>(data_);
    }

    [[nodiscard]] constexpr T& value() & {
        if (!has_value()) throw std::logic_error("Accessing value of unexpected Expected");
        return std::get<0>(data_);
    }

    [[nodiscard]] constexpr const T& value() const& {
        if (!has_value()) throw std::logic_error("Accessing value of unexpected Expected");
        return std::get<0>(data_);
    }

    [[nodiscard]] constexpr E& error() & noexcept {
        return std::get<1>(data_);
    }

    [[nodiscard]] constexpr const E& error() const& noexcept {
        return std::get<1>(data_);
    }

    [[nodiscard]] constexpr E&& error() && noexcept {
        return std::get<1>(std::move(data_));
    }

private:
    std::variant<T, E> data_;
};

// Partial specialization for Expected<void, E>
template <typename E>
class Expected<void, E> {
public:
    constexpr Expected() : data_(std::in_place_index<0>, std::monostate{}) {}

    template <typename Err>
    constexpr Expected(const Unexpected<Err>& u) : data_(std::in_place_index<1>, u.error()) {}

    template <typename Err>
    constexpr Expected(Unexpected<Err>&& u) : data_(std::in_place_index<1>, std::move(u.error())) {}

    [[nodiscard]] constexpr bool has_value() const noexcept {
        return data_.index() == 0;
    }

    constexpr explicit operator bool() const noexcept {
        return has_value();
    }

    constexpr void operator*() const noexcept {}

    [[nodiscard]] constexpr E& error() & noexcept {
        return std::get<1>(data_);
    }

    [[nodiscard]] constexpr const E& error() const& noexcept {
        return std::get<1>(data_);
    }

    [[nodiscard]] constexpr E&& error() && noexcept {
        return std::get<1>(std::move(data_));
    }

private:
    std::variant<std::monostate, E> data_;
};

template <typename T, typename E>
using expected = Expected<T, E>;

} // namespace logicpp::verilog
