#pragma once

// Numbers as a person would say them, and the small text helpers the rest of Zengine shares.

#include <cstdint>
#include <string>
#include <string_view>

namespace zen {

/// 1234567 as "1,234,567".
std::string with_commas(std::int64_t number);
/// 1234567 as "1.23 million". Below a thousand it keeps one decimal when there is one to keep.
std::string in_short(double number);
/// 75 seconds as "1:15", 3675 as "1:01:15".
std::string as_clock(double seconds);

/// The character that begins at `at`, and move `at` past it. Bytes that are not UTF-8 read as
/// U+FFFD, one at a time.
char32_t next_character(std::string_view text, std::size_t& at);
/// Where the character before `at` begins, and where the one after it does.
std::size_t character_before(std::string_view text, std::size_t at);
std::size_t character_after(std::string_view text, std::size_t at);

namespace detail {
std::string_view tidy_type_name(std::string_view signature);
template <class T>
std::string_view type_name() {
#if defined(_MSC_VER)
  return tidy_type_name(__FUNCSIG__);
#else
  return tidy_type_name(__PRETTY_FUNCTION__);
#endif
}
} // namespace detail

/// A type's name as the code spells it, the same in every build.
template <class T>
std::string_view type_name() { return detail::type_name<T>(); }

} // namespace zen
