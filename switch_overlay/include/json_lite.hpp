#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace sshd::json {

enum class Type {
    Null,
    Bool,
    Number,
    String,
    Array,
    Object,
};

struct Value {
    Type type = Type::Null;
    bool bool_val = false;
    double num_val = 0.0;
    std::string str_val;
    std::vector<Value> arr_val;
    std::vector<std::pair<std::string, Value>> obj_val;

    bool is_null() const { return type == Type::Null; }
    bool is_bool() const { return type == Type::Bool; }
    bool is_number() const { return type == Type::Number; }
    bool is_string() const { return type == Type::String; }
    bool is_array() const { return type == Type::Array; }
    bool is_object() const { return type == Type::Object; }

    int64_t as_int(int64_t fallback = 0) const {
        return type == Type::Number ? static_cast<int64_t>(num_val) : fallback;
    }
    uint64_t as_u64(uint64_t fallback = 0) const {
        return type == Type::Number && num_val >= 0.0 ? static_cast<uint64_t>(num_val) : fallback;
    }
    bool as_bool(bool fallback = false) const {
        return type == Type::Bool ? bool_val : fallback;
    }
    const std::string &as_string() const {
        static const std::string empty;
        return type == Type::String ? str_val : empty;
    }

    const Value *get(std::string_view key) const;
};

// Zero-exception JSON parser compatible with -fno-exceptions -fno-rtti.
bool parse(std::string_view input, Value &out);

}  // namespace sshd::json
