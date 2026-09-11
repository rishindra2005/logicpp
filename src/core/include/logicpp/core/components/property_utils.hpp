#pragma once

#include <string>
#include <string_view>
#include <variant>
#include <cstdint>
#include <optional>
#include "logicpp/core/component.hpp"

namespace logicpp::core {

inline uint64_t parse_uint64_from_prop(const PropertyValue& val, uint64_t default_val = 0) {
    if (std::holds_alternative<uint64_t>(val)) return std::get<uint64_t>(val);
    if (std::holds_alternative<int64_t>(val)) return static_cast<uint64_t>(std::get<int64_t>(val));
    if (std::holds_alternative<double>(val)) return static_cast<uint64_t>(std::get<double>(val));
    if (std::holds_alternative<bool>(val)) return std::get<bool>(val) ? 1ULL : 0ULL;
    if (std::holds_alternative<std::string>(val)) {
        const auto& s = std::get<std::string>(val);
        if (s.empty()) return default_val;
        try {
            return std::stoull(s, nullptr, 0);
        } catch (...) {
            return default_val;
        }
    }
    return default_val;
}

inline int64_t parse_int64_from_prop(const PropertyValue& val, int64_t default_val = 0) {
    if (std::holds_alternative<int64_t>(val)) return std::get<int64_t>(val);
    if (std::holds_alternative<uint64_t>(val)) return static_cast<int64_t>(std::get<uint64_t>(val));
    if (std::holds_alternative<double>(val)) return static_cast<int64_t>(std::get<double>(val));
    if (std::holds_alternative<bool>(val)) return std::get<bool>(val) ? 1 : 0;
    if (std::holds_alternative<std::string>(val)) {
        const auto& s = std::get<std::string>(val);
        if (s.empty()) return default_val;
        try {
            return std::stoll(s, nullptr, 0);
        } catch (...) {
            return default_val;
        }
    }
    return default_val;
}

inline bool parse_bool_from_prop(const PropertyValue& val, bool default_val = false) {
    if (std::holds_alternative<bool>(val)) return std::get<bool>(val);
    if (std::holds_alternative<int64_t>(val)) return std::get<int64_t>(val) != 0;
    if (std::holds_alternative<uint64_t>(val)) return std::get<uint64_t>(val) != 0;
    if (std::holds_alternative<std::string>(val)) {
        const auto& s = std::get<std::string>(val);
        if (s == "true" || s == "TRUE" || s == "1" || s == "rising_edge") return true;
        if (s == "false" || s == "FALSE" || s == "0" || s == "falling_edge") return false;
    }
    return default_val;
}

inline std::string parse_string_from_prop(const PropertyValue& val, std::string default_val = "") {
    if (std::holds_alternative<std::string>(val)) return std::get<std::string>(val);
    if (std::holds_alternative<int64_t>(val)) return std::to_string(std::get<int64_t>(val));
    if (std::holds_alternative<uint64_t>(val)) return std::to_string(std::get<uint64_t>(val));
    if (std::holds_alternative<bool>(val)) return std::get<bool>(val) ? "true" : "false";
    return default_val;
}

inline double parse_double_from_prop(const PropertyValue& val, double default_val = 0.0) {
    if (std::holds_alternative<double>(val)) return std::get<double>(val);
    if (std::holds_alternative<int64_t>(val)) return static_cast<double>(std::get<int64_t>(val));
    if (std::holds_alternative<uint64_t>(val)) return static_cast<double>(std::get<uint64_t>(val));
    if (std::holds_alternative<std::string>(val)) {
        const auto& s = std::get<std::string>(val);
        if (s.empty()) return default_val;
        try {
            return std::stod(s);
        } catch (...) {
            return default_val;
        }
    }
    return default_val;
}

inline uint64_t get_prop_uint64(const PropertyMap& props, std::string_view key, uint64_t default_val = 0) {
    auto it = props.find(std::string(key));
    if (it != props.end()) return parse_uint64_from_prop(it->second, default_val);
    return default_val;
}

inline int64_t get_prop_int64(const PropertyMap& props, std::string_view key, int64_t default_val = 0) {
    auto it = props.find(std::string(key));
    if (it != props.end()) return parse_int64_from_prop(it->second, default_val);
    return default_val;
}

inline bool get_prop_bool(const PropertyMap& props, std::string_view key, bool default_val = false) {
    auto it = props.find(std::string(key));
    if (it != props.end()) return parse_bool_from_prop(it->second, default_val);
    return default_val;
}

inline std::string get_prop_string(const PropertyMap& props, std::string_view key, std::string default_val = "") {
    auto it = props.find(std::string(key));
    if (it != props.end()) return parse_string_from_prop(it->second, std::move(default_val));
    return default_val;
}

inline double get_prop_double(const PropertyMap& props, std::string_view key, double default_val = 0.0) {
    auto it = props.find(std::string(key));
    if (it != props.end()) return parse_double_from_prop(it->second, default_val);
    return default_val;
}

inline int64_t to_signed_int64(uint64_t raw, uint8_t width) {
    if (width >= 64) {
        return static_cast<int64_t>(raw);
    }
    if (width == 0) {
        return 0;
    }
    uint64_t sign_bit = 1ULL << (width - 1);
    uint64_t mask = (1ULL << width) - 1ULL;
    uint64_t val = raw & mask;
    return (val < sign_bit) ? static_cast<int64_t>(val)
                            : static_cast<int64_t>(val | ~mask);
}

} // namespace logicpp::core

