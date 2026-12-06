#pragma once

#include <stddef.h>

namespace maglev {

// Bounded, allocation-free JSON syntax checking. The UART protocol uses ASCII
// JSON (non-ASCII text can be represented with \uXXXX escapes).
class JsonReply {
public:
    static constexpr bool validObject(const char *text, size_t size) {
        JsonReply parser(text, size);
        parser.space();
        if (parser.at_ == parser.end_ || *parser.at_ != '{' || !parser.value(0)) {
            return false;
        }
        parser.space();
        return parser.at_ == parser.end_;
    }

private:
    const char *at_;
    const char *end_;

    constexpr JsonReply(const char *text, size_t size) : at_(text), end_(text + size) {}
    constexpr void space() {
        while (at_ != end_ && (*at_ == ' ' || *at_ == '\t' || *at_ == '\r' || *at_ == '\n')) ++at_;
    }
    constexpr bool take(char c) {
        if (at_ == end_ || *at_ != c) return false;
        ++at_;
        return true;
    }
    static constexpr bool digit(char c) { return c >= '0' && c <= '9'; }
    static constexpr bool hex(char c) {
        return digit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
    }
    constexpr bool text() {
        if (!take('"')) return false;
        while (at_ != end_) {
            const unsigned char c = static_cast<unsigned char>(*at_++);
            if (c == '"') return true;
            if (c < 32 || c > 126) return false;
            if (c != '\\') continue;
            if (at_ == end_) return false;
            const char escape = *at_++;
            if (escape == 'u') {
                for (unsigned i = 0; i < 4; ++i) {
                    if (at_ == end_ || !hex(*at_++)) return false;
                }
            } else if (escape != '"' && escape != '\\' && escape != '/' &&
                       escape != 'b' && escape != 'f' && escape != 'n' &&
                       escape != 'r' && escape != 't') {
                return false;
            }
        }
        return false;
    }
    constexpr bool literal(const char *word) {
        size_t size = 0;
        while (word[size]) ++size;
        if (static_cast<size_t>(end_ - at_) < size) return false;
        for (size_t i = 0; i < size; ++i) if (at_[i] != word[i]) return false;
        at_ += size;
        return true;
    }
    constexpr bool number() {
        take('-');
        if (!take('0')) {
            if (at_ == end_ || *at_ < '1' || *at_ > '9') return false;
            do { ++at_; } while (at_ != end_ && digit(*at_));
        }
        if (take('.')) {
            if (at_ == end_ || !digit(*at_)) return false;
            do { ++at_; } while (at_ != end_ && digit(*at_));
        }
        if (at_ != end_ && (*at_ == 'e' || *at_ == 'E')) {
            ++at_;
            if (at_ != end_ && (*at_ == '+' || *at_ == '-')) ++at_;
            if (at_ == end_ || !digit(*at_)) return false;
            do { ++at_; } while (at_ != end_ && digit(*at_));
        }
        return true;
    }
    constexpr bool value(unsigned depth) {
        space();
        if (at_ == end_ || depth > 16) return false;
        if (*at_ == '"') return text();
        if (*at_ == 't') return literal("true");
        if (*at_ == 'f') return literal("false");
        if (*at_ == 'n') return literal("null");
        if (*at_ != '{' && *at_ != '[') return number();
        const bool object = *at_++ == '{';
        const char close = object ? '}' : ']';
        space();
        if (take(close)) return true;
        do {
            space();
            if (object) {
                if (!text()) return false;
                space();
                if (!take(':')) return false;
            }
            if (!value(depth + 1)) return false;
            space();
            if (take(close)) return true;
        } while (take(','));
        return false;
    }
};

} // namespace maglev
