#include <zengine/kept.hpp>

#include <bit>
#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstring>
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

/// How many places to make at once. Bytes from outside may say that any number follows.
std::size_t fits(std::uint64_t many) { return std::size_t(std::min<std::uint64_t>(many, 256)); }

Kept read(ByteReader& in, int depth, int most = deepest) {
  if (depth > most) in.ok = false;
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
    out.reserve(fits(n));
    for (std::uint64_t i = 0; in.ok && i < n; ++i) out.push_back(read(in, depth + 1, most));
    return Kept(std::move(out));
  }
  case Map: {
    const std::uint64_t n = in.count();
    Kept::Map out;
    out.reserve(fits(n));
    for (std::uint64_t i = 0; in.ok && i < n; ++i) {
      std::string name = in.text();
      out.emplace_back(std::move(name), read(in, depth + 1, most));
    }
    return Kept(std::move(out));
  }
  default: in.ok = false; return {};
  }
}

} // namespace

// ---- bytes, with no tree ----

detail::KeptWriter::KeptWriter(std::size_t about) {
  char* const to = grow(about + 3);
  std::memcpy(to, "ZK1", 3);
  _at = to + 3;
}

char* detail::KeptWriter::grow(std::size_t bytes) {
  const std::size_t now = _at ? written() : 0;
  _out.resize(std::max<std::size_t>({now + bytes, _out.size() * 2, 1024}));
  _from = reinterpret_cast<char*>(_out.data()), _at = _from + now, _end = _from + _out.size();
  return _at;
}

void detail::KeptWriter::count(std::uint64_t n) {
  char* to = room(10);
  for (; n >= 0x80; n >>= 7) *to++ = char((n & 0x7f) | 0x80);
  *to++ = char(n);
  _at = to;
}

void detail::KeptWriter::yes(bool v) {
  *room(1) = char(v ? Yes : No);
  ++_at;
}

void detail::KeptWriter::whole(std::int64_t v) {
  const std::uint64_t n = (std::uint64_t(v) << 1) ^ std::uint64_t(v >> 63); // small for small negatives
  char* const to = room(11);
  to[0] = char(Whole);
  if (n >= 0x80) return void((++_at, count(n)));
  to[1] = char(n); // as most of them are
  _at = to + 2;
}

void detail::KeptWriter::number(double v) {
  char* const to = room(9);
  to[0] = char(Number);
  auto bits = std::bit_cast<std::uint64_t>(v);
  if constexpr (std::endian::native == std::endian::big) bits = std::byteswap(bits);
  std::memcpy(to + 1, &bits, 8);
  _at = to + 9;
}

void detail::KeptWriter::key(std::string_view name) {
  count(name.size());
  if (name.empty()) return;
  std::memcpy(room(name.size()), name.data(), name.size());
  _at += name.size();
}

void detail::KeptWriter::point(double x, double y) {
  char* const to = room(24);
  const auto put = [&](std::size_t at, char name, double v) {
    to[at] = 1, to[at + 1] = name, to[at + 2] = char(Number);
    auto bits = std::bit_cast<std::uint64_t>(v);
    if constexpr (std::endian::native == std::endian::big) bits = std::byteswap(bits);
    std::memcpy(to + at + 3, &bits, 8);
  };
  to[0] = char(Map), to[1] = 2;
  put(2, 'x', x), put(13, 'y', y);
  _at = to + 24;
}

void detail::KeptWriter::text(std::string_view v) {
  *room(1) = char(Text);
  ++_at;
  key(v); // written alike: how long it is, and its letters
}

void detail::KeptWriter::tree(const Kept& v) {
  if (v.is_nothing()) *room(1) = char(Nothing), ++_at;
  else if (const auto yes_ = v.as_bool()) yes(*yes_);
  else if (v.is_whole()) whole(*v.as_whole());
  else if (const std::string* words = v.as_text()) text(*words);
  else if (const Kept::List* l = v.list()) {
    list(l->size());
    for (const Kept& each : *l) tree(each);
  } else if (const Kept::Map* m = v.map()) {
    map(m->size());
    for (const auto& [name, each] : *m) key(name), tree(each);
  } else {
    number(*v.as_number());
  }
}

void detail::KeptWriter::list(std::size_t many) {
  *room(1) = char(List);
  ++_at;
  count(many);
}

void detail::KeptWriter::map(std::size_t many) {
  *room(1) = char(Map);
  ++_at;
  count(many);
}

detail::KeptWriter::Open detail::KeptWriter::open() {
  char* const to = room(2);
  to[0] = char(Map), to[1] = 0; // its count, which nearly always fits in one
  _at = to + 2;
  Open map;
  map.at = written() - 1, map.first = _names.size();
  return map;
}

std::size_t detail::KeptWriter::Name::letters() const {
  std::size_t length = 1;
  for (std::uint32_t left = size; left >= 0x80; left >>= 7) ++length;
  return at + length;
}

void detail::KeptWriter::name(Open& map, const KeptName& name) {
  // Names that have the same bit are told apart by their sums, and by their letters only where
  // those are the same too.
  std::uint64_t& some = map.some[name.sum >> 30];
  const std::uint64_t bit = std::uint64_t(1) << ((name.sum >> 24) & 63);
  map.again = 0;
  if (some & bit) {
    for (std::size_t i = map.first; i < _names.size() && !map.again; ++i)
      if (_names[i].sum == name.sum && std::string_view(_from + _names[i].letters(), _names[i].size) == name.view()) map.again = i - map.first + 1;
  }
  some |= bit;
  if (map.again) return void(map.again_at = written()); // its value alone, to go where the old one is
  _names.push_back({name.sum, name.size, written()});
  key(name);
}

void detail::KeptWriter::replace(Open& map) {
  const std::size_t i = map.first + std::exchange(map.again, 0) - 1, end = written();
  const std::string fresh(_from + map.again_at, end - map.again_at);
  // The old value stands from the end of its name to where the next name begins.
  const std::size_t from = _names[i].letters() + _names[i].size;
  const std::size_t to = i + 1 < _names.size() ? _names[i + 1].at : map.again_at;
  const auto place = [&](std::size_t at) { return _out.begin() + std::ptrdiff_t(at); };
  _out.resize(map.again_at);
  _out.insert(_out.erase(place(from), place(to)), fresh.begin(), fresh.end());
  for (std::size_t later = i + 1; later < _names.size(); ++later) _names[later].at = _names[later].at - (to - from) + fresh.size();
  _from = reinterpret_cast<char*>(_out.data()), _at = _end = _from + _out.size();
}

void detail::KeptWriter::unname(Open& map) {
  if (std::exchange(map.again, 0)) return void(_at = _from + map.again_at);
  _at = _from + _names.back().at;
  _names.pop_back(); // its bit stays, which costs a look and nothing else
}

void detail::KeptWriter::close(const Open& map) {
  std::uint64_t many = _names.size() - map.first;
  _names.resize(map.first);
  if (many < 0x80) return void(_from[map.at] = char(many));
  std::string whole;
  put_count(whole, many);
  const std::size_t more = whole.size() - 1, end = written();
  char* const to = room(more) - (end - map.at);
  std::memmove(to + 1 + more, to + 1, end - map.at - 1);
  std::memcpy(to, whole.data(), whole.size());
  _at += more;
}

std::vector<std::uint8_t> detail::KeptWriter::bytes() {
  _out.resize(written());
  return std::move(_out);
}

Kept detail::KeptWriter::tree() const {
  ByteReader in{std::string_view(_from, written()).substr(3)};
  return read(in, 0, 1 << 30); // its own, however deep
}

namespace {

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
  detail::KeptWriter out;
  out.tree(*this);
  const std::vector<std::uint8_t> all = out.bytes();
  return {reinterpret_cast<const char*>(all.data()), all.size()};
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
