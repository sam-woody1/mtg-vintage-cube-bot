#pragma once
// A small JSON value: enough for the messages to agents, their settings and the database.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace draft {
class json {
public:
    enum class type { null, boolean, number, text, array, object };
    using member = std::pair<std::string, json>;

    json() = default;
    json(bool value) : type_(type::boolean), number_(value) {}
    json(int value) : type_(type::number), number_(value) {}
    json(long long value) : type_(type::number), number_(static_cast<double>(value)) {}
    json(double value) : type_(type::number), number_(value) {}
    json(const char* value) : type_(type::text), text_(value) {}
    json(std::string value) : type_(type::text), text_(std::move(value)) {}
    template <class T> json(const std::vector<T>& values) : type_(type::array) { for (const auto& each : values) items_.emplace_back(each); }
    static json array() { json j; j.type_ = type::array; return j; }
    static json object() { json j; j.type_ = type::object; return j; }

    bool is_null() const { return type_ == type::null; }
    bool is_number() const { return type_ == type::number; }
    bool is_text() const { return type_ == type::text; }
    bool is_array() const { return type_ == type::array; }
    bool is_object() const { return type_ == type::object; }

    // Reads never throw: a missing or wrongly typed value gives the fallback.
    bool as_bool(bool fallback = false) const { return type_ == type::boolean ? number_ != 0 : fallback; }
    int as_int(int fallback = 0) const { return type_ == type::number && std::fabs(number_) < 2e9 ? static_cast<int>(number_) : fallback; }
    double as_number(double fallback = 0) const { return type_ == type::number ? number_ : fallback; }
    std::string as_text(const std::string& fallback = {}) const { return type_ == type::text ? text_ : fallback; }
    const std::vector<json>& items() const { return items_; }
    const std::vector<member>& members() const { return members_; }
    const json& operator[](const std::string& key) const {
        static const json none;
        for (const auto& each : members_) if (each.first == key) return each.second;
        return none;
    }
    json& set(const std::string& key, json value) {
        type_ = type::object;
        for (auto& each : members_) if (each.first == key) { each.second = std::move(value); return *this; }
        members_.emplace_back(key, std::move(value));
        return *this;
    }
    json& push(json value) { type_ = type::array; items_.push_back(std::move(value)); return *this; }

    std::string dump() const { std::string out; write(out); return out; }
    // Throws std::runtime_error for text that isn't one JSON value.
    static json parse(const std::string& text) {
        std::size_t at = 0;
        json result = read(text, at, 0);
        space(text, at);
        if (at != text.size()) fail(at);
        return result;
    }

private:
    type type_ = type::null;
    double number_ = 0;
    std::string text_{};
    std::vector<json> items_{};
    std::vector<member> members_{};

    [[noreturn]] static void fail(std::size_t at) { throw std::runtime_error("bad JSON at character " + std::to_string(at)); }
    static void space(const std::string& s, std::size_t& at) { while (at < s.size() && (s[at] == ' ' || s[at] == '\n' || s[at] == '\r' || s[at] == '\t')) ++at; }
    static void quote(std::string& out, const std::string& s) {
        out += '"';
        for (const char c : s) {
            if (c == '"' || c == '\\') { out += '\\'; out += c; }
            else if (c == '\n') out += "\\n";
            else if (static_cast<unsigned char>(c) < 0x20) { char code[8]; std::snprintf(code, sizeof code, "\\u%04x", c); out += code; }
            else out += c;
        }
        out += '"';
    }
    void write(std::string& out) const {
        switch (type_) {
            case type::null: out += "null"; break;
            case type::boolean: out += number_ != 0 ? "true" : "false"; break;
            case type::number: {
                char text[40];
                if (number_ == std::floor(number_) && std::fabs(number_) < 1e15) std::snprintf(text, sizeof text, "%.0f", number_);
                else std::snprintf(text, sizeof text, "%.12g", number_);
                out += text;
                break;
            }
            case type::text: quote(out, text_); break;
            case type::array: {
                out += '[';
                bool first = true;
                for (const auto& each : items_) { if (!first) out += ','; first = false; each.write(out); }
                out += ']';
                break;
            }
            case type::object: {
                out += '{';
                bool first = true;
                for (const auto& [key, value] : members_) { if (!first) out += ','; first = false; quote(out, key); out += ':'; value.write(out); }
                out += '}';
            }
        }
    }
    static void utf8(std::string& out, unsigned code) {
        if (code < 0x80) out += static_cast<char>(code);
        else if (code < 0x800) { out += static_cast<char>(0xC0 | (code >> 6)); out += static_cast<char>(0x80 | (code & 63)); }
        else if (code < 0x10000) { out += static_cast<char>(0xE0 | (code >> 12)); out += static_cast<char>(0x80 | ((code >> 6) & 63)); out += static_cast<char>(0x80 | (code & 63)); }
        else { out += static_cast<char>(0xF0 | (code >> 18)); out += static_cast<char>(0x80 | ((code >> 12) & 63)); out += static_cast<char>(0x80 | ((code >> 6) & 63)); out += static_cast<char>(0x80 | (code & 63)); }
    }
    static unsigned hex(const std::string& s, std::size_t& at) {
        if (at + 4 > s.size()) fail(at);
        unsigned value = 0;
        for (int i = 0; i < 4; ++i) {
            const char c = s[at++];
            value = value * 16 + static_cast<unsigned>(c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : (fail(at), 0));
        }
        return value;
    }
    static std::string read_text(const std::string& s, std::size_t& at) {
        std::string out;
        ++at;
        while (true) {
            if (at >= s.size()) fail(at);
            const char c = s[at++];
            if (c == '"') return out;
            if (c != '\\') { out += c; continue; }
            if (at >= s.size()) fail(at);
            const char e = s[at++];
            if (e == 'n') out += '\n';
            else if (e == 't') out += '\t';
            else if (e == 'r') out += '\r';
            else if (e == 'b') out += '\b';
            else if (e == 'f') out += '\f';
            else if (e == '"' || e == '\\' || e == '/') out += e;
            else if (e == 'u') {
                unsigned code = hex(s, at);
                if (code >= 0xD800 && code < 0xDC00 && at + 1 < s.size() && s[at] == '\\' && s[at + 1] == 'u') {
                    at += 2;
                    code = 0x10000 + ((code - 0xD800) << 10) + (hex(s, at) - 0xDC00);
                }
                utf8(out, code);
            } else fail(at);
        }
    }
    static json read(const std::string& s, std::size_t& at, int depth) {
        space(s, at);
        if (at >= s.size() || depth > 200) fail(at);
        const char c = s[at];
        if (c == '"') return json(read_text(s, at));
        if (c == '[' || c == '{') {
            const char close = c == '[' ? ']' : '}';
            json result = c == '[' ? array() : object();
            ++at;
            space(s, at);
            if (at < s.size() && s[at] == close) { ++at; return result; }
            while (true) {
                if (c == '{') {
                    space(s, at);
                    if (at >= s.size() || s[at] != '"') fail(at);
                    auto key = read_text(s, at);
                    space(s, at);
                    if (at >= s.size() || s[at++] != ':') fail(at);
                    result.members_.emplace_back(std::move(key), read(s, at, depth + 1));
                } else result.items_.push_back(read(s, at, depth + 1));
                space(s, at);
                if (at >= s.size()) fail(at);
                if (s[at] == ',') { ++at; continue; }
                if (s[at++] != close) fail(at);
                return result;
            }
        }
        for (const auto& [word, value] : {std::pair<const char*, json>{"true", true}, {"false", false}, {"null", json()}})
            if (s.compare(at, std::char_traits<char>::length(word), word) == 0) { at += std::char_traits<char>::length(word); return value; }
        char* end = nullptr;
        const double number = std::strtod(s.c_str() + at, &end);
        if (end == s.c_str() + at) fail(at);
        at = static_cast<std::size_t>(end - s.c_str());
        return json(number);
    }
};
}
