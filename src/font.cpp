#include <zengine/font.hpp>
#include <zengine/words.hpp>

#include "files.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <mutex>

// The bytes of Basic-Regular.ttf, written into the build by cmake.
extern const unsigned char zen_basic_font[];
extern const unsigned long long zen_basic_font_size;

namespace zen {

const std::shared_ptr<const Font>& Font::basic() {
  static const std::shared_ptr<const Font> font = from_bytes(
      std::string(reinterpret_cast<const char*>(zen_basic_font), std::size_t(zen_basic_font_size)));
  return font;
}

namespace {

// Marks that join characters or choose how one is shown, and take no room of their own.
bool takes_no_room(char32_t c) {
  return (c >= 0x200B && c <= 0x200F) || (c >= 0x2060 && c <= 0x2064) || (c >= 0xFE00 && c <= 0xFE0F) ||
         c == 0xFEFF || (c >= 0xE0000 && c <= 0xE01EF);
}

struct Fallbacks {
  std::mutex lock;
  std::vector<std::shared_ptr<const Font>> added;
  bool machine_read = false;
  std::vector<std::shared_ptr<const Font>> symbols, emoji; ///< the machine's own
};
Fallbacks& fallbacks() {
  static Fallbacks f;
  return f;
}

std::shared_ptr<const Font> read_font(const char* path) {
  auto bytes = detail::file_bytes(path);
  return bytes ? Font::from_bytes(std::move(*bytes)) : nullptr;
}

} // namespace

void Font::add_fallback(std::shared_ptr<const Font> font) {
  if (!font) return;
  Fallbacks& f = fallbacks();
  const std::lock_guard<std::mutex> hold(f.lock);
  f.added.push_back(std::move(font));
}

std::pair<char32_t, char32_t> Font::next_two(std::string_view text, std::size_t& at) {
  const char32_t c = next_character(text, at);
  std::size_t after = at;
  return {c, at < text.size() ? next_character(text, after) : 0};
}

const Font* Font::holder(char32_t c, std::uint32_t& glyph, char32_t next) const {
  const bool picture = next == 0xFE0F || (next != 0xFE0E && c >= 0x1F000);
  glyph = next == 0xFE0F ? 0 : glyph_of(c); // asked as an emoji, the emoji font comes first
  if (glyph || c < 128 || takes_no_room(c)) return glyph ? this : nullptr;
  Fallbacks& f = fallbacks();
  {
    const std::lock_guard<std::mutex> hold(f.lock); // fonts are only ever added, never taken away
    if (!f.machine_read) {
      f.machine_read = true;
#if defined(__wasm__)
      (void)&read_font; // the machine has no fonts to show in there
#elif defined(_WIN32)
      char* root = nullptr;
      std::size_t length = 0;
      const std::string windows = (_dupenv_s(&root, &length, "WINDIR") == 0 && root) ? root : "C:\\Windows";
      std::free(root);
      const auto take = [&](std::vector<std::shared_ptr<const Font>>& into, const char* file) {
        if (auto font = read_font((windows + "\\Fonts\\" + file).c_str())) into.push_back(std::move(font));
      };
      take(f.symbols, "seguisym.ttf");
      take(f.symbols, "seguihis.ttf");
      take(f.emoji, "seguiemj.ttf");
#else
      for (const char* path : {"/usr/share/fonts/truetype/noto/NotoSansSymbols-Regular.ttf",
                               "/usr/share/fonts/truetype/noto/NotoSansSymbols2-Regular.ttf",
                               "/System/Library/Fonts/Apple Symbols.ttf"}) {
        if (auto font = read_font(path)) f.symbols.push_back(std::move(font));
      }
      for (const char* path : {"/usr/share/fonts/truetype/noto/NotoColorEmoji.ttf",
                               "/usr/share/fonts/noto/NotoColorEmoji.ttf"}) {
        if (auto font = read_font(path)) f.emoji.push_back(std::move(font));
      }
#endif
    }
    // Pictures look first in the emoji font, signs first in the symbol fonts.
    for (const auto* list : {&f.added, picture ? &f.emoji : &f.symbols, picture ? &f.symbols : &f.emoji}) {
      for (const auto& font : *list) {
        if (font.get() != this && (glyph = font->glyph_of(c))) return font.get();
      }
    }
  }
  glyph = glyph_of(c); // an emoji asked for that no emoji font has: the font's own, if it has it
  return glyph ? this : nullptr;
}

bool Font::coloured(char32_t c, char32_t next) const {
  std::uint32_t glyph = 0;
  const Font* font = holder(c, glyph, next);
  return font && !font->layers(glyph).empty();
}

std::vector<std::pair<std::uint32_t, std::uint32_t>> Font::layers(std::uint32_t glyph) const {
  std::vector<std::pair<std::uint32_t, std::uint32_t>> out;
  if (!_colr || !_cpal) return out;
  // COLR's first version: base glyphs, sorted, each naming a run of layers.
  std::uint32_t low = 0, high = u16(_colr + 2);
  const std::size_t bases = _colr + u32(_colr + 4), runs = _colr + u32(_colr + 8);
  const std::uint32_t all = u16(_colr + 12);
  while (low < high) {
    const std::uint32_t middle = (low + high) / 2;
    const std::size_t at = bases + std::size_t(middle) * 6;
    const std::uint32_t id = u16(at);
    if (glyph < id) {
      high = middle;
    } else if (glyph > id) {
      low = middle + 1;
    } else {
      const std::uint32_t first = u16(at + 2), count = std::min<std::uint32_t>(u16(at + 4), 512);
      for (std::uint32_t i = first; i < first + count && i < all; ++i) {
        out.emplace_back(u16(runs + std::size_t(i) * 4), u16(runs + std::size_t(i) * 4 + 2));
      }
      return out;
    }
  }
  return out;
}

std::shared_ptr<const Font> Font::from_bytes(std::string bytes) {
  auto font = std::make_shared<Font>();
  font->_bytes = std::move(bytes);
  if (!font->open()) return nullptr;
  return font;
}

// Every read is checked and reads as zero past the end, so a broken file makes a broken glyph and
// nothing worse.
std::uint32_t Font::u8(std::size_t at) const {
  return at < _bytes.size() ? std::uint8_t(_bytes[at]) : 0;
}
std::uint32_t Font::u16(std::size_t at) const { return (u8(at) << 8) | u8(at + 1); }
std::int32_t Font::i16(std::size_t at) const { return std::int16_t(u16(at)); }
std::uint32_t Font::u32(std::size_t at) const { return (u16(at) << 16) | u16(at + 2); }

bool Font::open() {
  if (u32(0) != 0x00010000 && u32(0) != 0x74727565) return false;
  std::size_t head = 0, hhea = 0, maxp = 0, cmap = 0;
  const std::uint32_t tables = u16(4);
  for (std::uint32_t i = 0; i < tables; ++i) {
    const std::size_t entry = 12 + std::size_t(i) * 16;
    if (entry + 16 > _bytes.size()) return false;
    const std::string_view tag(_bytes.data() + entry, 4);
    const std::size_t at = u32(entry + 8);
    if (tag == "head") head = at;
    if (tag == "hhea") hhea = at;
    if (tag == "maxp") maxp = at;
    if (tag == "cmap") cmap = at;
    if (tag == "hmtx") _hmtx = at;
    if (tag == "loca") _loca = at;
    if (tag == "glyf") _glyf = at;
    if (tag == "COLR") _colr = at;
    if (tag == "CPAL") _cpal = at;
  }
  if (!head || !hhea || !maxp || !cmap || !_hmtx || !_loca || !_glyf) return false;

  _units = std::max(1.0, double(u16(head + 18)));
  _long_loca = u16(head + 50) != 0;
  _ascent = i16(hhea + 4);
  _descent = -i16(hhea + 6);
  _wide = u16(hhea + 34);
  _glyphs = u16(maxp + 4);
  if (_wide == 0) return false;

  // Format 12 covers every character and format 4 the first 65,536; take the better one there is.
  const std::uint32_t maps = u16(cmap + 2);
  for (std::uint32_t i = 0; i < maps; ++i) {
    const std::size_t at = cmap + u32(cmap + 4 + std::size_t(i) * 8 + 4);
    const int format = int(u16(at));
    // A map that says it goes on past the end of the file is no map.
    if (format == 12 && (at + 16 > _bytes.size() || u32(at + 12) > (_bytes.size() - at - 16) / 12)) continue;
    if ((format == 4 || format == 12) && format > _cmap_format) {
      _cmap = at;
      _cmap_format = format;
    }
  }
  if (!_cmap) return false;

  _ascii.resize(128);
  for (char32_t c = 0; c < 128; ++c) _ascii[c] = c < 32 ? 0 : glyph_advance(glyph_of(c));
  return true;
}

std::uint32_t Font::glyph_of(char32_t c) const {
  if (_cmap_format == 12) {
    std::uint32_t low = 0, high = u32(_cmap + 12);
    while (low < high) {
      const std::uint32_t middle = (low + high) / 2;
      const std::size_t group = _cmap + 16 + std::size_t(middle) * 12;
      if (c < u32(group)) {
        high = middle;
      } else if (c > u32(group + 4)) {
        low = middle + 1;
      } else {
        return u32(group + 8) + (c - u32(group));
      }
    }
    return 0;
  }
  if (c > 0xFFFF) return 0;
  const std::uint32_t doubled = u16(_cmap + 6); // the count of segments, times two
  const std::size_t ends = _cmap + 14, starts = ends + doubled + 2;
  for (std::uint32_t i = 0; i < doubled; i += 2) {
    if (c > u16(ends + i)) continue;
    if (c < u16(starts + i)) return 0;
    const std::size_t range_at = starts + 2 * std::size_t(doubled) + i;
    const std::uint32_t delta = u16(starts + doubled + i), range = u16(range_at);
    if (range == 0) return (c + delta) & 0xFFFF;
    const std::uint32_t glyph = u16(range_at + range + 2 * (c - u16(starts + i)));
    return glyph ? (glyph + delta) & 0xFFFF : 0;
  }
  return 0;
}

double Font::glyph_advance(std::uint32_t glyph) const {
  return u16(_hmtx + 4 * std::size_t(std::min(glyph, _wide - 1)));
}

double Font::advance(char32_t c, double size, char32_t next) const {
  if (c < 128) return _ascii[c] * size / _units;
  std::uint32_t glyph = 0;
  if (const Font* font = holder(c, glyph, next)) return font->glyph_advance(glyph) * size / font->_units;
  return takes_no_room(c) ? 0 : glyph_advance(0) * size / _units; // the font's own missing glyph
}

double Font::width(std::string_view text, double size) const {
  double out = 0;
  for (std::size_t at = 0; at < text.size();) {
    const auto [c, next] = next_two(text, at);
    out += advance(c, 1, next);
  }
  return out * size;
}

std::vector<std::string_view> Font::lines(std::string_view text, double size,
                                          double widest) const {
  std::vector<std::string_view> out;
  widest += 1e-6; // a box made exactly as wide as its words must not break them
  std::size_t start = 0;
  while (true) {
    const std::size_t end = std::min(text.find('\n', start), text.size());
    std::size_t from = start;  // where this line begins
    std::size_t space = start; // the last place it could break
    double so_far = 0;
    for (std::size_t at = from; at < end;) {
      const std::size_t here = at;
      const auto [c, next] = next_two(text, at);
      if (c == ' ') space = here;
      so_far += advance(c, size, next);
      if (so_far <= widest || c == ' ' || here == from) continue;
      const bool between = space > from;
      out.push_back(text.substr(from, (between ? space : here) - from));
      from = between ? space + 1 : here;
      space = from;
      at = from;
      so_far = 0;
    }
    out.push_back(text.substr(from, end - from));
    if (end == text.size()) return out;
    start = end + 1;
  }
}

Vector2 Font::measure(std::string_view text, double size, double widest) const {
  Vector2 out;
  for (const std::string_view line : lines(text, size, widest)) {
    out.x = std::max(out.x, width(line, size));
    out.y += line_height(size);
  }
  return out;
}

std::size_t Font::character_at(std::string_view line, double size, double x) const {
  double pen = 0;
  for (std::size_t at = 0; at < line.size();) {
    const std::size_t here = at;
    const auto [c, next] = next_two(line, at);
    const double step = advance(c, size, next);
    if (x < pen + step / 2) return here;
    pen += step;
  }
  return line.size();
}

bool Font::outline(std::uint32_t glyph, double a, double b, double c, double d, double x, double y,
                   std::vector<Contour>& out, int depth, Allowance& left) const {
  if (glyph >= _glyphs) return true;
  if (depth > 6 || --left.parts < 0) return false; // made of itself, as like as not
  const auto offset = [&](std::uint32_t g) -> std::size_t {
    return _long_loca ? u32(_loca + 4 * std::size_t(g)) : 2 * std::size_t(u16(_loca + 2 * std::size_t(g)));
  };
  if (offset(glyph + 1) <= offset(glyph)) return true; // nothing to draw, as for a space
  std::size_t at = _glyf + offset(glyph);
  const int contours = i16(at);
  at += 10;

  if (contours < 0) { // made of other glyphs
    std::uint32_t flags = 0;
    do {
      flags = u16(at);
      const std::uint32_t part = u16(at + 2);
      at += 4;
      double dx = 0, dy = 0;
      if (flags & 1) {
        dx = i16(at), dy = i16(at + 2);
        at += 4;
      } else {
        dx = std::int8_t(u8(at)), dy = std::int8_t(u8(at + 1));
        at += 2;
      }
      if (!(flags & 2)) dx = dy = 0; // placed by matching points, which no common font does
      double pa = 1, pb = 0, pc = 0, pd = 1;
      const auto part_of_one = [&] {
        const double v = i16(at) / 16384.0;
        at += 2;
        return v;
      };
      if (flags & 8) {
        pa = pd = part_of_one();
      } else if (flags & 0x40) {
        pa = part_of_one(), pd = part_of_one();
      } else if (flags & 0x80) {
        pa = part_of_one(), pb = part_of_one(), pc = part_of_one(), pd = part_of_one();
      }
      if (!outline(part, a * pa + c * pb, b * pa + d * pb, a * pc + c * pd, b * pc + d * pd,
                   a * dx + c * dy + x, b * dx + d * dy + y, out, depth + 1, left))
        return false;
    } while (flags & 0x20);
    return true;
  }

  std::vector<std::uint32_t> ends;
  for (int i = 0; i < contours; ++i, at += 2) {
    if (i && u16(at) <= ends.back()) return false; // each ends after the one before it
    ends.push_back(u16(at));
  }
  const std::size_t points = ends.empty() ? 0 : std::size_t(ends.back()) + 1;
  at += 2 + u16(at); // past the hinting instructions
  if (points > _bytes.size() || points > left.points) return false;
  left.points -= points;

  std::vector<std::uint8_t> flags;
  while (flags.size() < points) {
    const auto flag = std::uint8_t(u8(at++));
    std::uint32_t times = (flag & 8) ? u8(at++) + 1 : 1;
    while (times-- && flags.size() < points) flags.push_back(flag);
  }
  std::vector<Point> all(points);
  const auto read = [&](int is_short, int same, double Point::*which) {
    int value = 0;
    for (std::size_t i = 0; i < points; ++i) {
      if (flags[i] & is_short) {
        const int step = int(u8(at++));
        value += (flags[i] & same) ? step : -step;
      } else if (!(flags[i] & same)) {
        value += i16(at);
        at += 2;
      }
      all[i].*which = value;
    }
  };
  read(2, 16, &Point::x);
  read(4, 32, &Point::y);

  std::size_t first = 0;
  for (const std::uint32_t end : ends) {
    Contour contour;
    for (std::size_t i = first; i <= end && i < points; ++i) {
      const Point p = all[i];
      contour.push_back({a * p.x + c * p.y + x, b * p.x + d * p.y + y, (flags[i] & 1) != 0});
    }
    first = std::size_t(end) + 1;
    if (contour.size() > 1) out.push_back(std::move(contour));
  }
  return true;
}

namespace {

// Fills outlines by adding up, for every pixel, how much area each edge leaves to its right.
// Exact coverage comes out, with no sampling to choose a number for.
struct Filler {
  int width, height;
  std::vector<float> area;

  Filler(int w, int h) : width(w), height(h), area(std::size_t(w + 2) * std::size_t(h), 0.f) {}

  void line(double x0, double y0, double x1, double y1) {
    if (y0 == y1) return;
    const double way = y0 < y1 ? 1 : -1;
    if (y0 > y1) std::swap(x0, x1), std::swap(y0, y1);
    const double slope = (x1 - x0) / (y1 - y0);
    double x = x0;
    if (y0 < 0) x -= y0 * slope;
    const int last = std::min(height, int(std::ceil(y1)));
    for (int row = std::max(0, int(y0)); row < last; ++row) {
      float* out = area.data() + std::size_t(row) * std::size_t(width + 2);
      const double tall = std::min(row + 1.0, y1) - std::max(double(row), y0);
      const double next = x + slope * tall;
      const double part = tall * way;
      double left = std::clamp(std::min(x, next), 0.0, double(width));
      double right = std::clamp(std::max(x, next), 0.0, double(width));
      x = next;
      const int begin = int(left), end = int(std::ceil(right));
      if (end <= begin + 1) {
        const double middle = (left + right) / 2 - begin;
        out[begin] += float(part * (1 - middle));
        out[begin + 1] += float(part * middle);
        continue;
      }
      const double per = 1 / (right - left);
      const double first = 1 - (left - begin);
      const double a0 = 0.5 * per * first * first;
      const double tail = right - end + 1;
      const double am = 0.5 * per * tail * tail;
      out[begin] += float(part * a0);
      if (end == begin + 2) {
        out[begin + 1] += float(part * (1 - a0 - am));
      } else {
        const double a1 = per * (1.5 - (left - begin));
        out[begin + 1] += float(part * (a1 - a0));
        for (int i = begin + 2; i < end - 1; ++i) out[i] += float(part * per);
        const double a2 = a1 + (end - begin - 3) * per;
        out[end - 1] += float(part * (1 - a2 - am));
      }
      out[end] += float(part * am);
    }
  }

  void curve(double x0, double y0, double x1, double y1, double x2, double y2) {
    const double bend = std::hypot(x0 - 2 * x1 + x2, y0 - 2 * y1 + y2);
    const int steps = std::clamp(int(std::ceil(std::sqrt(bend * 3))), 1, 24);
    double px = x0, py = y0;
    for (int i = 1; i <= steps; ++i) {
      const double t = double(i) / steps, u = 1 - t;
      const double x = u * u * x0 + 2 * u * t * x1 + t * t * x2;
      const double y = u * u * y0 + 2 * u * t * y1 + t * t * y2;
      line(px, py, x, y);
      px = x, py = y;
    }
  }
};

} // namespace

Glyph Font::draw(char32_t character, double size, double shift, Color ink, char32_t next) const {
  std::uint32_t glyph = 0;
  const Font* font = holder(character, glyph, next);
  if (!font) return takes_no_room(character) ? Glyph{} : draw_glyph(0, size, shift, ink);
  return font->draw_glyph(glyph, size, shift, ink);
}

Glyph Font::draw_glyph(std::uint32_t glyph, double size, double shift, Color ink) const {
  const double scale = size / _units;
  const auto runs = layers(glyph);
  std::vector<std::vector<Contour>> parts(runs.empty() ? 1 : runs.size());
  Glyph out;
  Allowance left;
  for (std::size_t i = 0; i < parts.size(); ++i) {
    const std::uint32_t each = runs.empty() ? glyph : runs[i].first;
    if (!outline(each, scale, 0, 0, -scale, shift, 0, parts[i], 0, left)) return out; // y turned to grow down
  }

  double l = 1e9, t = 1e9, r = -1e9, b = -1e9;
  for (const auto& contours : parts) {
    for (const Contour& contour : contours) {
      for (const Point& p : contour) {
        l = std::min(l, p.x), r = std::max(r, p.x), t = std::min(t, p.y), b = std::max(b, p.y);
      }
    }
  }
  if (l > r || r - l > 4096 || b - t > 4096) return out;
  out.left = int(std::floor(l));
  out.top = -int(std::floor(t));
  out.width = int(std::ceil(r)) - out.left + 1;
  out.height = int(std::ceil(b)) + out.top + 1;
  const std::size_t area = std::size_t(out.width) * std::size_t(out.height);

  if (runs.empty()) {
    out.coverage = cover(parts[0], out);
    return out;
  }
  // Layer on layer, each in its palette colour (0xFFFF: the text's own), over what is under it.
  std::vector<float> rgba(area * 4, 0.f);
  const std::size_t entries = u16(_cpal + 2), records = _cpal + u32(_cpal + 8), first = u16(_cpal + 12);
  for (std::size_t i = 0; i < runs.size(); ++i) {
    float cr = ink.red, cg = ink.green, cb = ink.blue, ca = ink.alpha;
    if (runs[i].second != 0xFFFF && runs[i].second < entries) {
      const std::size_t at = records + (first + runs[i].second) * 4; // blue, green, red, alpha
      cb = float(u8(at)), cg = float(u8(at + 1)), cr = float(u8(at + 2)), ca = float(u8(at + 3));
    }
    const std::vector<std::uint8_t> layer = cover(parts[i], out);
    for (std::size_t p = 0; p < area; ++p) {
      const float a = layer[p] / 255.f * ca / 255.f;
      if (a <= 0) continue;
      float* px = &rgba[p * 4];
      px[0] = cr / 255.f * a + px[0] * (1 - a);
      px[1] = cg / 255.f * a + px[1] * (1 - a);
      px[2] = cb / 255.f * a + px[2] * (1 - a);
      px[3] = a + px[3] * (1 - a);
    }
  }
  out.pixels.resize(area * 4);
  out.coverage.resize(area);
  for (std::size_t p = 0; p < area; ++p) {
    const float a = rgba[p * 4 + 3];
    for (int k = 0; k < 3; ++k) {
      out.pixels[p * 4 + k] = std::uint8_t(std::lround(a > 0 ? std::min(1.f, rgba[p * 4 + k] / a) * 255 : 0));
    }
    out.pixels[p * 4 + 3] = out.coverage[p] = std::uint8_t(std::lround(a * 255));
  }
  return out;
}

std::vector<std::uint8_t> Font::cover(std::vector<Contour> contours, const Glyph& out) {
  Filler fill(out.width, out.height);
  for (Contour& contour : contours) {
    for (Point& p : contour) p.x -= out.left, p.y += out.top;
    // Two curve points in a row have an unwritten point on the line halfway between them.
    const auto middle = [](const Point& a, const Point& c) {
      return Point{(a.x + c.x) / 2, (a.y + c.y) / 2, true};
    };
    const std::size_t n = contour.size();
    std::size_t first = 0;
    while (first < n && !contour[first].on) ++first;
    const Point begin = first < n ? contour[first] : middle(contour[0], contour[n - 1]);
    const std::size_t from = first < n ? first + 1 : 0;
    const std::size_t count = first < n ? n - 1 : n;
    Point pen = begin, bend{};
    bool bending = false;
    const auto to = [&](const Point& p) {
      if (bending) {
        fill.curve(pen.x, pen.y, bend.x, bend.y, p.x, p.y);
      } else {
        fill.line(pen.x, pen.y, p.x, p.y);
      }
      pen = p;
      bending = false;
    };
    for (std::size_t i = 0; i < count; ++i) {
      const Point p = contour[(from + i) % n];
      if (p.on) {
        to(p);
      } else {
        if (bending) to(middle(bend, p));
        bend = p;
        bending = true;
      }
    }
    to(begin);
  }

  std::vector<std::uint8_t> coverage(std::size_t(out.width) * std::size_t(out.height));
  for (int y = 0; y < out.height; ++y) {
    float sum = 0;
    for (int x = 0; x < out.width; ++x) {
      sum += fill.area[std::size_t(y) * std::size_t(out.width + 2) + std::size_t(x)];
      coverage[std::size_t(y) * std::size_t(out.width) + std::size_t(x)] =
          std::uint8_t(std::lround(std::min(1.f, std::abs(sum)) * 255));
    }
  }
  return coverage;
}

} // namespace zen
