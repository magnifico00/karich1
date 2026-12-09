#pragma once
#include <charconv>
#include <cmath>
#include <string>
#include <system_error>

// Читает числа и ключи плоского JSON-объекта из тела HTTP-запроса.
namespace NumericJson {
class Reader {
    const std::string& text;
    std::size_t pos = 0;

    static bool digit(char c) { return c >= '0' && c <= '9'; }
    char peek() const { return pos < text.size() ? text[pos] : '\0'; }

    bool unicode(std::string& key) {
        unsigned value = 0;
        for (int i = 0; i < 4; ++i) {
            char c = peek();
            unsigned n;
            if (digit(c)) n = c - '0';
            else if (c >= 'a' && c <= 'f') n = c - 'a' + 10;
            else if (c >= 'A' && c <= 'F') n = c - 'A' + 10;
            else return false;
            value = value * 16 + n;
            ++pos;
        }
        // Имена всех полей варианта входят в основной многоязычный блок.
        if (value >= 0xD800 && value <= 0xDFFF) return false;
        if (value < 0x80) key += static_cast<char>(value);
        else if (value < 0x800) {
            key += static_cast<char>(0xC0 | (value >> 6));
            key += static_cast<char>(0x80 | (value & 63));
        } else {
            key += static_cast<char>(0xE0 | (value >> 12));
            key += static_cast<char>(0x80 | ((value >> 6) & 63));
            key += static_cast<char>(0x80 | (value & 63));
        }
        return true;
    }

public:
    explicit Reader(const std::string& body) : text(body) {}

    void spaces() {
        while (peek() == ' ' || peek() == '\t' || peek() == '\r' || peek() == '\n') ++pos;
    }
    bool take(char c) {
        spaces();
        if (peek() != c) return false;
        ++pos;
        return true;
    }
    bool end() { spaces(); return pos == text.size(); }

    bool key(std::string& out) {
        if (!take('"')) return false;
        while (pos < text.size()) {
            unsigned char c = static_cast<unsigned char>(text[pos++]);
            if (c == '"') return true;
            if (c < 32) return false;
            if (c == '\\') {
                if (peek() != 'u') return false;
                ++pos;
                if (!unicode(out)) return false;
            } else out += static_cast<char>(c);
        }
        return false;
    }

    bool number(double& value) {
        spaces();
        const auto first = pos;
        if (peek() == '-') ++pos;
        if (peek() == '0') ++pos;
        else {
            if (!digit(peek())) return false;
            while (digit(peek())) ++pos;
        }
        if (peek() == '.') {
            ++pos;
            if (!digit(peek())) return false;
            while (digit(peek())) ++pos;
        }
        if (peek() == 'e' || peek() == 'E') {
            ++pos;
            if (peek() == '+' || peek() == '-') ++pos;
            if (!digit(peek())) return false;
            while (digit(peek())) ++pos;
        }
        auto last = text.data() + pos;
        auto r = std::from_chars(text.data() + first, last, value);
        return r.ec == std::errc{} && r.ptr == last && std::isfinite(value);
    }
};
}
