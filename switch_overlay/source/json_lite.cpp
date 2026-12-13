#include "json_lite.hpp"

#include <cctype>
#include <cstdlib>

namespace sshd::json {

const Value *Value::get(std::string_view key) const {
    if (type != Type::Object) {
        return nullptr;
    }
    for (const auto &[k, v] : obj_val) {
        if (k == key) {
            return &v;
        }
    }
    return nullptr;
}

namespace {

class Parser {
public:
    explicit Parser(std::string_view src) : src_(src) {}

    bool parse_root(Value &out) {
        skip_ws();
        if (!parse_value(out, 0)) {
            return false;
        }
        skip_ws();
        return pos_ == src_.size();
    }

private:
    static constexpr int kMaxDepth = 64;
    std::string_view src_;
    size_t pos_ = 0;

    void skip_ws() {
        while (pos_ < src_.size()) {
            char c = src_[pos_];
            if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                pos_++;
            } else {
                break;
            }
        }
    }

    bool consume(char expected) {
        if (pos_ < src_.size() && src_[pos_] == expected) {
            pos_++;
            return true;
        }
        return false;
    }

    bool parse_value(Value &out, int depth) {
        if (depth > kMaxDepth) {
            return false;
        }
        skip_ws();
        if (pos_ >= src_.size()) {
            return false;
        }
        char c = src_[pos_];
        if (c == '{') {
            return parse_object(out, depth + 1);
        }
        if (c == '[') {
            return parse_array(out, depth + 1);
        }
        if (c == '"') {
            out = Value{};
            out.type = Type::String;
            return parse_string(out.str_val);
        }
        if (c == 't') {
            if (src_.substr(pos_, 4) == "true") {
                pos_ += 4;
                out = Value{};
                out.type = Type::Bool;
                out.bool_val = true;
                return true;
            }
            return false;
        }
        if (c == 'f') {
            if (src_.substr(pos_, 5) == "false") {
                pos_ += 5;
                out = Value{};
                out.type = Type::Bool;
                out.bool_val = false;
                return true;
            }
            return false;
        }
        if (c == 'n') {
            if (src_.substr(pos_, 4) == "null") {
                pos_ += 4;
                out = Value{};
                out.type = Type::Null;
                return true;
            }
            return false;
        }
        if (c == '-' || (c >= '0' && c <= '9')) {
            return parse_number(out);
        }
        return false;
    }

    bool parse_string(std::string &out) {
        if (!consume('"')) {
            return false;
        }
        out.clear();
        while (pos_ < src_.size()) {
            char c = src_[pos_++];
            if (c == '"') {
                return true;
            }
            if (c == '\\') {
                if (pos_ >= src_.size()) {
                    return false;
                }
                char esc = src_[pos_++];
                switch (esc) {
                    case '"': out.push_back('"'); break;
                    case '\\': out.push_back('\\'); break;
                    case '/': out.push_back('/'); break;
                    case 'b': out.push_back('\b'); break;
                    case 'f': out.push_back('\f'); break;
                    case 'n': out.push_back('\n'); break;
                    case 'r': out.push_back('\r'); break;
                    case 't': out.push_back('\t'); break;
                    case 'u': {
                        if (pos_ + 4 > src_.size()) {
                            return false;
                        }
                        uint32_t cp = 0;
                        for (int i = 0; i < 4; i++) {
                            char h = src_[pos_++];
                            cp <<= 4;
                            if (h >= '0' && h <= '9') cp |= static_cast<uint32_t>(h - '0');
                            else if (h >= 'a' && h <= 'f') cp |= static_cast<uint32_t>(h - 'a' + 10);
                            else if (h >= 'A' && h <= 'F') cp |= static_cast<uint32_t>(h - 'A' + 10);
                            else return false;
                        }
                        if (cp < 0x80) {
                            out.push_back(static_cast<char>(cp));
                        } else if (cp < 0x800) {
                            out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
                            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
                        } else {
                            out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
                            out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
                            out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
                        }
                        break;
                    }
                    default:
                        return false;
                }
            } else {
                out.push_back(c);
            }
        }
        return false;
    }

    bool parse_number(Value &out) {
        size_t start = pos_;
        if (src_[pos_] == '-') {
            pos_++;
        }
        if (pos_ >= src_.size() || !std::isdigit(static_cast<unsigned char>(src_[pos_]))) {
            return false;
        }
        while (pos_ < src_.size() && std::isdigit(static_cast<unsigned char>(src_[pos_]))) {
            pos_++;
        }
        if (pos_ < src_.size() && src_[pos_] == '.') {
            pos_++;
            if (pos_ >= src_.size() || !std::isdigit(static_cast<unsigned char>(src_[pos_]))) {
                return false;
            }
            while (pos_ < src_.size() && std::isdigit(static_cast<unsigned char>(src_[pos_]))) {
                pos_++;
            }
        }
        if (pos_ < src_.size() && (src_[pos_] == 'e' || src_[pos_] == 'E')) {
            pos_++;
            if (pos_ < src_.size() && (src_[pos_] == '+' || src_[pos_] == '-')) {
                pos_++;
            }
            if (pos_ >= src_.size() || !std::isdigit(static_cast<unsigned char>(src_[pos_]))) {
                return false;
            }
            while (pos_ < src_.size() && std::isdigit(static_cast<unsigned char>(src_[pos_]))) {
                pos_++;
            }
        }
        std::string tmp(src_.substr(start, pos_ - start));
        char *endptr = nullptr;
        double val = std::strtod(tmp.c_str(), &endptr);
        if (endptr != tmp.c_str() + tmp.size()) {
            return false;
        }
        out = Value{};
        out.type = Type::Number;
        out.num_val = val;
        return true;
    }

    bool parse_array(Value &out, int depth) {
        if (!consume('[')) {
            return false;
        }
        out = Value{};
        out.type = Type::Array;
        skip_ws();
        if (consume(']')) {
            return true;
        }
        while (true) {
            Value elem;
            if (!parse_value(elem, depth)) {
                return false;
            }
            out.arr_val.push_back(std::move(elem));
            skip_ws();
            if (consume(']')) {
                return true;
            }
            if (!consume(',')) {
                return false;
            }
        }
    }

    bool parse_object(Value &out, int depth) {
        if (!consume('{')) {
            return false;
        }
        out = Value{};
        out.type = Type::Object;
        skip_ws();
        if (consume('}')) {
            return true;
        }
        while (true) {
            skip_ws();
            std::string key;
            if (!parse_string(key)) {
                return false;
            }
            skip_ws();
            if (!consume(':')) {
                return false;
            }
            Value val;
            if (!parse_value(val, depth)) {
                return false;
            }
            out.obj_val.emplace_back(std::move(key), std::move(val));
            skip_ws();
            if (consume('}')) {
                return true;
            }
            if (!consume(',')) {
                return false;
            }
        }
    }
};

}  // namespace

bool parse(std::string_view input, Value &out) {
    Parser p(input);
    return p.parse_root(out);
}

}  // namespace sshd::json
