#include <zengine/words.hpp>

#include <cmath>
#include <format>

namespace zen {

std::string with_commas(std::int64_t number) {
  std::string out = std::to_string(number);
  const std::size_t first = number < 0 ? 1 : 0;
  for (std::size_t i = out.size(); i > first + 3;) {
    i -= 3;
    out.insert(i, ",");
  }
  return out;
}

std::string in_short(double number) {
  static constexpr const char* names[] = {"",           " thousand",   " million",    " billion",
                                          " trillion",  " quadrillion", " quintillion", " sextillion",
                                          " septillion", " octillion",  " nonillion",  " decillion"};
  if (!std::isfinite(number)) return std::isnan(number) ? "nothing" : "endless";
  const double size = std::abs(number);
  if (size < 1000) {
    const double tenths = std::floor(number * 10) / 10;
    return tenths == std::floor(tenths) ? std::format("{:.0f}", tenths)
                                        : std::format("{:.1f}", tenths);
  }
  if (size < 1e6) return with_commas(std::int64_t(number));
  int step = int(std::log10(size) / 3);
  if (size < std::pow(1000.0, step)) --step; // so little below that its logarithm is the same
  if (step >= int(std::size(names))) return std::format("{:.2e}", number);
  // Rounded down: a counter should not say it reached a million before it has. By one division, as
  // 1.15 times 100 comes to less than 115.
  const double part = std::floor(number / (std::pow(1000.0, step) / 100)) / 100;
  return std::format("{:.2f}{}", part, names[step]);
}

std::string as_clock(double seconds) {
  const auto s = std::int64_t(std::max(0.0, seconds));
  if (s >= 3600) return std::format("{}:{:02}:{:02}", s / 3600, s / 60 % 60, s % 60);
  return std::format("{}:{:02}", s / 60, s % 60);
}

char32_t next_character(std::string_view text, std::size_t& at) {
  const auto byte = [&](std::size_t i) { return std::uint8_t(text[i]); };
  const std::uint8_t first = byte(at++);
  if (first < 0x80) return first;
  const int more = first >= 0xF0 ? 3 : first >= 0xE0 ? 2 : first >= 0xC2 ? 1 : 0;
  if (more == 0 || first > 0xF4 || at + std::size_t(more) > text.size()) return 0xFFFD;
  char32_t c = first & (0x3F >> more);
  for (int i = 0; i < more; ++i) {
    if ((byte(at + std::size_t(i)) & 0xC0) != 0x80) return 0xFFFD;
    c = (c << 6) | (byte(at + std::size_t(i)) & 0x3F);
  }
  at += std::size_t(more);
  return c;
}

std::size_t character_before(std::string_view text, std::size_t at) {
  if (at == 0) return 0;
  --at;
  while (at > 0 && (std::uint8_t(text[at]) & 0xC0) == 0x80) --at;
  return at;
}

std::size_t character_after(std::string_view text, std::size_t at) {
  if (at >= text.size()) return text.size();
  next_character(text, at);
  return at;
}

std::string detail::whole_text(std::string_view words) {
  std::string out;
  out.reserve(words.size());
  for (std::size_t at = 0; at < words.size();) {
    const std::size_t from = at;
    const char32_t c = next_character(words, at);
    const std::size_t bytes = at - from;
    // Read, and yet no text: a short letter said the long way, half of a pair, or past the last.
    const bool wrong = (bytes == 3 && c < 0x800) || (bytes == 4 && (c < 0x10000 || c > 0x10FFFF)) ||
                       (c >= 0xD800 && c < 0xE000) || (bytes == 1 && c > 0x7F);
    if (wrong) at = from + 1, out += "\xef\xbf\xbd";
    else out += words.substr(from, bytes);
  }
  return out;
}

std::string_view detail::tidy_type_name(std::string_view signature) {
#if defined(_MSC_VER)
  // "... type_name<class Pong>(void)"
  const std::size_t from = signature.find("type_name<") + 10;
  std::string_view name = signature.substr(from, signature.rfind(">(") - from);
  for (const std::string_view word : {"class ", "struct ", "enum "}) {
    if (name.starts_with(word)) name.remove_prefix(word.size());
  }
#else
  // "... type_name() [with T = Pong; ...]" or "... [T = Pong]"
  const std::size_t from = signature.find("T = ") + 4;
  const std::string_view name =
      signature.substr(from, signature.find_first_of(";]", from) - from);
#endif
  return name;
}

} // namespace zen
