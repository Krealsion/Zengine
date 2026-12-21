#include <zengine/kept.hpp>

#include <bit>
#include <charconv>
#include <cmath>
#include <format>

namespace zen {

namespace {

// How deep a tree from outside may nest. A state a person writes is a handful deep; bytes or text
// made to be deeper would only be out to exhaust the stack.
constexpr int deepest = 64;

void put_count(std::string& out, std::uint64_t n) {
  while (n >= 0x80) {
    out.push_back(char((n & 0x7f) | 0x80));
    n >>= 7;
  }
  out.push_back(char(n));
}

struct ByteReader {
  std::string_view left;
  bool ok = true;

  std::uint8_t byte() {
    if (left.empty()) {
      ok = false;
      return 0;
    }
    const auto b = std::uint8_t(left.front());
    left.remove_prefix(1);
    return b;
  }
  std::uint64_t count() {
    std::uint64_t n = 0;
    for (int shift = 0; shift < 64; shift += 7) {
      const std::uint8_t b = byte();
      n |= std::uint64_t(b & 0x7f) << shift;
      if (!(b & 0x80)) return n;
    }
    ok = false;
    return 0;
  }
  std::string text() {
    const std::uint64_t n = count();
    if (!ok || n > left.size()) {
      ok = false;
      return {};
    }
    std::string out(left.substr(0, std::size_t(n)));
    left.remove_prefix(std::size_t(n));
    return out;
  }
};

enum Tag : std::uint8_t { Nothing, No, Yes, Whole, Number, Text, List, Map };

void write(std::string& out, const Kept& k) {
  if (k.is_nothing()) {
    out.push_back(Nothing);
  } else if (k.is_bool()) {
    out.push_back(*k.as_bool() ? Yes : No);
  } else if (k.is_whole()) {
    const std::int64_t v = *k.as_whole();
    out.push_back(Whole);
    put_count(out, (std::uint64_t(v) << 1) ^ std::uint64_t(v >> 63)); // small for small negatives
  } else if (k.is_number()) {
    out.push_back(Number);
    const auto bits = std::bit_cast<std::uint64_t>(*k.as_number());
    for (int i = 0; i < 8; ++i) out.push_back(char((bits >> (8 * i)) & 0xff));
  } else if (const std::string* text = k.as_text()) {
    out.push_back(Text);
    put_count(out, text->size());
    out += *text;
  } else if (const Kept::List* list = k.list()) {
    out.push_back(List);
    put_count(out, list->size());
    for (const Kept& each : *list) write(out, each);
  } else if (const Kept::Map* map = k.map()) {
    out.push_back(Map);
    put_count(out, map->size());
    for (const auto& [name, each] : *map) {
      put_count(out, name.size());
      out += name;
      write(out, each);
    }
  }
}

Kept read(ByteReader& in, int depth) {
  if (depth > deepest) in.ok = false;
  if (!in.ok) return {};
  switch (in.byte()) {
  case Nothing: return {};
  case No: return Kept(false);
  case Yes: return Kept(true);
  case Whole: {
    const std::uint64_t n = in.count();
    return Kept(std::int64_t(n >> 1) ^ -std::int64_t(n & 1));
  }
  case Number: {
    std::uint64_t bits = 0;
    for (int i = 0; i < 8; ++i) bits |= std::uint64_t(in.byte()) << (8 * i);
    return Kept(std::bit_cast<double>(bits));
  }
  case Text: return Kept(in.text());
  case List: {
    const std::uint64_t n = in.count();
    Kept::List out;
    for (std::uint64_t i = 0; in.ok && i < n; ++i) out.push_back(read(in, depth + 1));
    return Kept(std::move(out));
  }
  case Map: {
    const std::uint64_t n = in.count();
    Kept::Map out;
    for (std::uint64_t i = 0; in.ok && i < n; ++i) {
      std::string name = in.text();
      out.emplace_back(std::move(name), read(in, depth + 1));
    }
    return Kept(std::move(out));
  }
  default: in.ok = false; return {};
  }
}

// ---- text ----

void write_quoted(std::string& out, std::string_view text) {
  out.push_back('"');
  for (const char c : text) {
    switch (c) {
    case '"': out += "\\\""; break;
    case '\\': out += "\\\\"; break;
    case '\n': out += "\\n"; break;
    case '\r': out += "\\r"; break;
    case '\t': out += "\\t"; break;
    default:
      if (std::uint8_t(c) < 0x20) {
        out += std::format("\\u{:04x}", int(c));
      } else {
        out.push_back(c);
      }
    }
  }
  out.push_back('"');
}

void write_text(std::string& out, const Kept& k, int indent) {
  const auto line = [&](int deep) {
    out.push_back('\n');
    out.append(std::size_t(deep) * 2, ' ');
  };
  if (k.is_nothing()) {
    out += "null";
  } else if (k.is_bool()) {
    out += *k.as_bool() ? "true" : "false";
  } else if (k.is_whole()) {
    out += std::to_string(*k.as_whole());
  } else if (k.is_number()) {
    const double v = *k.as_number();
    if (!std::isfinite(v)) { // JSON has no spelling for these
      out += std::isnan(v) ? "\"nan\"" : v > 0 ? "\"inf\"" : "\"-inf\"";
      return;
    }
    std::string spelled = std::format("{}", v); // the shortest that reads back the same
    if (spelled.find_first_of(".e") == std::string::npos) spelled += ".0";
    out += spelled;
  } else if (const std::string* text = k.as_text()) {
    write_quoted(out, *text);
  } else if (const Kept::List* list = k.list()) {
    out.push_back('[');
    for (std::size_t i = 0; i < list->size(); ++i) {
      if (i) out.push_back(',');
      line(indent + 1);
      write_text(out, (*list)[i], indent + 1);
    }
    if (!list->empty()) line(indent);
    out.push_back(']');
  } else if (const Kept::Map* map = k.map()) {
    out.push_back('{');
    for (std::size_t i = 0; i < map->size(); ++i) {
      if (i) out.push_back(',');
      line(indent + 1);
      write_quoted(out, (*map)[i].first);
      out += ": ";
      write_text(out, (*map)[i].second, indent + 1);
    }
    if (!map->empty()) line(indent);
    out.push_back('}');
  }
}

void put_utf8(std::string& out, std::uint32_t v) {
  if (v < 0x80) {
    out.push_back(char(v));
  } else if (v < 0x800) {
    out.push_back(char(0xC0 | (v >> 6)));
    out.push_back(char(0x80 | (v & 63)));
  } else if (v < 0x10000) {
    out.push_back(char(0xE0 | (v >> 12)));
    out.push_back(char(0x80 | ((v >> 6) & 63)));
    out.push_back(char(0x80 | (v & 63)));
  } else {
    out.push_back(char(0xF0 | (v >> 18)));
    out.push_back(char(0x80 | ((v >> 12) & 63)));
    out.push_back(char(0x80 | ((v >> 6) & 63)));
    out.push_back(char(0x80 | (v & 63)));
  }
}

struct TextReader {
  std::string_view left;
  bool ok = true;

  void space() {
    while (!left.empty() &&
           (left[0] == ' ' || left[0] == '\n' || left[0] == '\r' || left[0] == '\t'))
      left.remove_prefix(1);
  }
  bool take(std::string_view word) {
    space();
    if (!left.starts_with(word)) return false;
    left.remove_prefix(word.size());
    return true;
  }
  Kept fail() {
    ok = false;
    return {};
  }
  char next() {
    if (left.empty()) {
      ok = false;
      return 0;
    }
    const char c = left[0];
    left.remove_prefix(1);
    return c;
  }
  std::uint32_t unit() {
    std::uint32_t v = 0;
    if (left.size() < 4 ||
        std::from_chars(left.data(), left.data() + 4, v, 16).ptr != left.data() + 4) {
      ok = false;
      return 0;
    }
    left.remove_prefix(4);
    return v;
  }

  std::string quoted() {
    std::string out;
    if (!take("\"")) ok = false;
    while (ok) {
      const char c = next();
      if (!ok || c == '"') break;
      if (c != '\\') {
        out.push_back(c);
        continue;
      }
      const char e = next();
      switch (e) {
      case 'n': out.push_back('\n'); break;
      case 'r': out.push_back('\r'); break;
      case 't': out.push_back('\t'); break;
      case 'b': out.push_back('\b'); break;
      case 'f': out.push_back('\f'); break;
      case 'u': {
        std::uint32_t v = unit();
        if (v >= 0xD800 && v < 0xDC00 && left.starts_with("\\u")) { // half of a pair
          left.remove_prefix(2);
          v = 0x10000 + ((v - 0xD800) << 10) + ((unit() - 0xDC00) & 0x3ff);
        }
        put_utf8(out, v);
        break;
      }
      default: out.push_back(e);
      }
    }
    return out;
  }

  Kept value(int depth) {
    if (depth > deepest) return fail();
    space();
    if (left.empty()) return fail();
    if (left[0] == '"') return Kept(quoted());
    if (take("null")) return {};
    if (take("true")) return Kept(true);
    if (take("false")) return Kept(false);
    if (take("[")) {
      Kept::List out;
      if (take("]")) return Kept(std::move(out));
      do {
        out.push_back(value(depth + 1));
      } while (ok && take(","));
      if (!take("]")) return fail();
      return Kept(std::move(out));
    }
    if (take("{")) {
      Kept::Map out;
      if (take("}")) return Kept(std::move(out));
      do {
        std::string name = quoted();
        if (!ok || !take(":")) return fail();
        out.emplace_back(std::move(name), value(depth + 1));
      } while (ok && take(","));
      if (!take("}")) return fail();
      return Kept(std::move(out));
    }
    const std::size_t end = std::min(left.find_first_not_of("+-.0123456789eE"), left.size());
    const std::string_view number = left.substr(0, end);
    if (number.empty()) return fail();
    left.remove_prefix(end);
    const char* stop = number.data() + number.size();
    if (number.find_first_of(".eE") == std::string_view::npos) {
      std::int64_t whole = 0;
      if (const auto r = std::from_chars(number.data(), stop, whole);
          r.ec == std::errc{} && r.ptr == stop)
        return Kept(whole);
    }
    double real = 0;
    if (const auto r = std::from_chars(number.data(), stop, real);
        r.ec == std::errc{} && r.ptr == stop)
      return Kept(real);
    return fail();
  }
};

} // namespace

std::optional<bool> Kept::as_bool() const {
  if (const bool* v = std::get_if<bool>(&_is)) return *v;
  return std::nullopt;
}

std::optional<std::int64_t> Kept::as_whole() const {
  if (const auto* v = std::get_if<std::int64_t>(&_is)) return *v;
  // 2^63 itself does not fit, so the upper bound is strict.
  if (const double* v = std::get_if<double>(&_is);
      v && *v == std::trunc(*v) && *v >= -0x1p63 && *v < 0x1p63)
    return std::int64_t(*v);
  return std::nullopt;
}

std::optional<double> Kept::as_number() const {
  if (const double* v = std::get_if<double>(&_is)) return *v;
  if (const auto* v = std::get_if<std::int64_t>(&_is)) return double(*v);
  if (const auto* v = std::get_if<std::string>(&_is)) { // how text spells what JSON cannot
    if (*v == "nan") return std::nan("");
    if (*v == "inf") return HUGE_VAL;
    if (*v == "-inf") return -HUGE_VAL;
  }
  return std::nullopt;
}

const Kept* Kept::find(std::string_view name) const {
  if (const Map* m = map()) {
    for (const auto& [key, value] : *m) {
      if (key == name) return &value;
    }
  }
  return nullptr;
}

Kept* Kept::find(std::string_view name) {
  return const_cast<Kept*>(std::as_const(*this).find(name));
}

Kept& Kept::operator[](std::string_view name) {
  if (Kept* found = find(name)) return *found;
  if (!is_map()) _is = Map{};
  return map()->emplace_back(std::string(name), Kept{}).second;
}

const Kept* Kept::at(std::string_view path) const {
  const Kept* here = this;
  while (here && !path.empty()) {
    const std::size_t slash = path.find('/');
    const std::string_view step = path.substr(0, slash);
    path = slash == std::string_view::npos ? std::string_view{} : path.substr(slash + 1);
    if (const List* l = here->list()) {
      std::size_t i = 0;
      const auto r = std::from_chars(step.data(), step.data() + step.size(), i);
      const bool whole = r.ec == std::errc{} && r.ptr == step.data() + step.size();
      here = whole && i < l->size() ? &(*l)[i] : nullptr;
    } else {
      here = here->find(step);
    }
  }
  return here;
}

Kept* Kept::at(std::string_view path) {
  return const_cast<Kept*>(std::as_const(*this).at(path));
}

void Kept::push(Kept v) {
  if (!is_list()) _is = List{};
  list()->push_back(std::move(v));
}

std::string Kept::to_bytes() const {
  std::string out = "ZK1";
  write(out, *this);
  return out;
}

std::optional<Kept> Kept::from_bytes(std::string_view bytes) {
  if (!bytes.starts_with("ZK1")) return std::nullopt;
  ByteReader in{bytes.substr(3)};
  Kept out = read(in, 0);
  if (!in.ok || !in.left.empty()) return std::nullopt;
  return out;
}

std::string Kept::to_text() const {
  std::string out;
  write_text(out, *this, 0);
  out.push_back('\n');
  return out;
}

std::optional<Kept> Kept::from_text(std::string_view text) {
  TextReader in{text};
  Kept out = in.value(0);
  in.space();
  if (!in.ok || !in.left.empty()) return std::nullopt;
  return out;
}

std::string Kept::in_words() const {
  if (is_nothing()) return "nothing";
  if (is_bool()) return *as_bool() ? "yes" : "no";
  if (is_whole()) return std::to_string(*as_whole());
  if (is_number()) return std::format("{:.6g}", *as_number());
  if (const std::string* t = as_text()) return *t;
  if (const List* l = list())
    return std::format("{} {}", l->size(), l->size() == 1 ? "item" : "items");
  const std::size_t n = map()->size();
  return std::format("{} {}", n, n == 1 ? "value" : "values");
}

} // namespace zen
