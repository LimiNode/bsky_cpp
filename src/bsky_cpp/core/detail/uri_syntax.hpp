#pragma once

#include <cstddef>
#include <string_view>

namespace bsky_cpp::detail {

constexpr bool is_alpha(char character) noexcept {
    return (character >= 'a' && character <= 'z') ||
           (character >= 'A' && character <= 'Z');
}

constexpr bool is_digit(char character) noexcept {
    return character >= '0' && character <= '9';
}

constexpr bool is_hex(char character) noexcept {
    return is_digit(character) || (character >= 'a' && character <= 'f') ||
           (character >= 'A' && character <= 'F');
}

constexpr bool valid_percent(std::string_view value, std::size_t index) noexcept {
    return index < value.size() && value.size() - index >= 3U && value[index] == '%' &&
           is_hex(value[index + 1U]) && is_hex(value[index + 2U]);
}

constexpr bool is_uri_unreserved(char character) noexcept {
    return is_alpha(character) || is_digit(character) || character == '-' ||
           character == '.' || character == '_' || character == '~';
}

constexpr bool is_uri_subdelim(char character) noexcept {
    switch (character) {
    case '!': case '$': case '&': case '\'': case '(': case ')': case '*':
    case '+': case ',': case ';': case '=':
        return true;
    default:
        return false;
    }
}

// RFC 3986 query characters, excluding percent-encoded triplets.
constexpr bool is_uri_query_char(char character) noexcept {
    return is_uri_unreserved(character) || is_uri_subdelim(character) ||
           character == ':' || character == '@' || character == '/' || character == '?';
}

constexpr bool valid_dns_label(std::string_view label) noexcept {
    if (label.empty() || label.size() > 63U || label.front() == '-' || label.back() == '-') {
        return false;
    }
    for (const char character : label) {
        if (!is_alpha(character) && !is_digit(character) && character != '-') {
            return false;
        }
    }
    return true;
}

}  // namespace bsky_cpp::detail
