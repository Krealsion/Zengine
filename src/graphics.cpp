#include <zengine/graphics.hpp>

#include "files.hpp"

#include <algorithm>
#include <bit>
#include <cmath>

namespace zen {

Vector2 Placement::back(Vector2 p) const {
  const double size = a * d - b * c;
  if (size == 0) return {};
  const double px = p.x - x, py = p.y - y;
  return {(d * px - c * py) / size, (a * py - b * px) / size};
}

Rectangle Placement::covering(const Rectangle& box) const {
  const Vector2 corners[] = {(*this)({box.left(), box.top()}), (*this)({box.right(), box.top()}),
                             (*this)({box.left(), box.bottom()}),
                             (*this)({box.right(), box.bottom()})};
  double l = corners[0].x, r = l, t = corners[0].y, b_ = t;
  for (const Vector2 p : corners) {
    l = std::min(l, p.x), r = std::max(r, p.x), t = std::min(t, p.y), b_ = std::max(b_, p.y);
  }
  return {l, t, r - l, b_ - t};
}

// The ink is a run of bytes, each piece led by a byte saying what it is: a mark's kind, or a
// change to how the marks after it are drawn. Both ends of it are in this file.
namespace {

enum Change : std::uint8_t { Place = 64, Clip, NoClip, Layer, Glow, NoGlow, FontName };

struct Reader {
  std::string_view in;
  std::size_t at = 0;
  bool ok = true;

  bool more() const { return ok && at < in.size(); }
  std::uint8_t byte() {
    if (at >= in.size()) {
      ok = false;
      return 0;
    }
    return std::uint8_t(in[at++]);
  }
  std::uint32_t whole() {
    std::uint32_t v = 0;
    for (int i = 0; i < 4; ++i) v |= std::uint32_t(byte()) << (8 * i);
    return v;
  }
  double number() {
    const float v = std::bit_cast<float>(whole());
    // A number that is not one would reach every sum done on the way to the screen.
    return std::isfinite(v) ? std::clamp(double(v), -1e7, 1e7) : 0;
  }
  Vector2 point() {
    const double x = number();
    return {x, number()};
  }
  Rectangle box() {
    const Vector2 at_ = point();
    return {at_, point()};
  }
  Color color() {
    const int r = byte(), g = byte(), b = byte();
    return {r, g, b, byte()};
  }
  std::string text() {
    const std::size_t n = whole();
    if (!ok || n > in.size() - at) {
      ok = false;
      return {};
    }
    at += n;
    return std::string(in.substr(at - n, n));
  }
};

} // namespace

void Graphics::number(double v) {
  const auto bits = std::bit_cast<std::uint32_t>(float(v));
  const char bytes[] = {char(bits & 255), char((bits >> 8) & 255), char((bits >> 16) & 255),
                        char(bits >> 24)};
  _ink.append(bytes, 4);
}

void Graphics::color(Color c) {
  c = c.faded(_now.solid);
  const char bytes[] = {char(c.red), char(c.green), char(c.blue), char(c.alpha)};
  _ink.append(bytes, 4);
}

void Graphics::box(const Rectangle& b) {
  number(b.x), number(b.y), number(b.width), number(b.height);
}

void Graphics::text(std::string_view t) {
  const auto n = std::uint32_t(t.size());
  const char bytes[] = {char(n & 255), char((n >> 8) & 255), char((n >> 16) & 255), char(n >> 24)};
  _ink.append(bytes, 4);
  _ink += t;
}

void Graphics::begin(Mark::Kind kind) {
  if (_now.place != _written.place) {
    _ink.push_back(char(Place));
    const Placement& p = _now.place;
    for (const double v : {p.a, p.b, p.c, p.d, p.x, p.y}) number(v);
  }
  if (_now.clip != _written.clip) {
    _ink.push_back(char(_now.clip ? Clip : NoClip));
    if (_now.clip) box(*_now.clip);
  }
  if (_now.layer != _written.layer || _band != _written_band) {
    _ink.push_back(char(Layer));
    const std::int64_t layer = (_band << 24) + _now.layer;
    for (int i = 0; i < 8; ++i) _ink.push_back(char((std::uint64_t(layer) >> (8 * i)) & 255));
  }
  if (_now.glow != _written.glow) _ink.push_back(char(_now.glow ? Glow : NoGlow));
  if (_now.font != _written.font) {
    _ink.push_back(char(FontName));
    text(_now.font);
  }
  _written = _now;
  _written_band = _band;
  _ink.push_back(char(kind));
}

void Graphics::fill_rectangle(const Rectangle& b, Color c, double rounded) {
  fill_rectangle(b, c, c, rounded);
}

void Graphics::fill_rectangle(const Rectangle& b, Color top, Color bottom, double rounded) {
  if (b.empty() || (top.alpha == 0 && bottom.alpha == 0)) return;
  begin(Mark::Kind::Fill);
  box(b), color(top), color(bottom), number(rounded), number(0);
}

void Graphics::fill_shadow(const Rectangle& b, Color c, double soft, double rounded) {
  if (b.empty() || c.alpha == 0) return;
  begin(Mark::Kind::Fill);
  box(b), color(c), color(c), number(rounded), number(soft);
}

void Graphics::fill_pattern(const Rectangle& b, const Pattern& p, double rounded) {
  if (b.empty() || p.color.alpha == 0) return;
  begin(Mark::Kind::Pattern);
  box(b), color(p.color), number(p.size), number(p.thickness), number(rounded), text(p.kind);
}

void Graphics::fill_shader(const Rectangle& b, std::string_view source, double rounded) {
  if (b.empty() || source.empty()) return;
  begin(Mark::Kind::Shade);
  box(b), color(colors::white), number(rounded), text(source);
}

void Graphics::fill_oval(const Rectangle& b, Color c) {
  if (b.empty() || c.alpha == 0) return;
  begin(Mark::Kind::Oval);
  box(b), color(c), color(c);
}

void Graphics::fill_circle(Vector2 center, double radius, Color c) {
  fill_oval(Rectangle::around(center, {radius * 2, radius * 2}), c);
}

void Graphics::fill_circle(Vector2 center, double radius, Color middle, Color edge) {
  if (radius <= 0) return;
  begin(Mark::Kind::Oval);
  box(Rectangle::around(center, {radius * 2, radius * 2})), color(middle), color(edge);
}

void Graphics::fill_shape(const std::vector<Vector2>& corners, Color c) {
  if (corners.size() < 3 || c.alpha == 0) return;
  begin(Mark::Kind::Shape);
  color(c);
  number(double(corners.size()));
  for (const Vector2 p : corners) number(p.x), number(p.y);
}

void Graphics::draw_rectangle(const Rectangle& b, Color c, double thickness, double rounded) {
  if (b.empty() || thickness <= 0 || c.alpha == 0) return;
  begin(Mark::Kind::Stroke);
  box(b), color(c), number(thickness), number(rounded);
}

void Graphics::draw_oval(const Rectangle& b, Color c, double thickness) {
  if (b.empty() || thickness <= 0 || c.alpha == 0) return;
  begin(Mark::Kind::Ring);
  box(b), color(c), number(thickness);
}

void Graphics::draw_circle(Vector2 center, double radius, Color c, double thickness) {
  draw_oval(Rectangle::around(center, {radius * 2, radius * 2}), c, thickness);
}

void Graphics::draw_line(Vector2 from, Vector2 to, Color c, double thickness) {
  if (thickness <= 0 || c.alpha == 0) return;
  begin(Mark::Kind::Line);
  number(from.x), number(from.y), number(to.x), number(to.y), color(c), number(thickness);
}

void Graphics::draw_path(const std::vector<Vector2>& points, Color c, double thickness) {
  for (std::size_t i = 1; i < points.size(); ++i) draw_line(points[i - 1], points[i], c, thickness);
}

void Graphics::draw_text(std::string_view words, Vector2 at, double size, Color c, Align align) {
  if (words.empty() || size <= 0 || c.alpha == 0) return;
  const auto font = _assets ? _assets->font(_now.font) : Font::basic();
  const double tall = font->line_height(size);
  while (true) {
    const std::size_t end = std::min(words.find('\n'), words.size());
    const std::string_view line = words.substr(0, end);
    const double wide = font->width(line, size);
    const double x = at.x - (align == Align::Center ? wide / 2 : align == Align::End ? wide : 0);
    if (!line.empty()) {
      begin(Mark::Kind::Text);
      box({x, at.y, wide, tall}), number(size), color(c), text(line);
    }
    if (end == words.size()) return;
    words.remove_prefix(end + 1);
    at.y += tall;
  }
}

void Graphics::draw_text(std::string_view words, const Rectangle& b, double size, Color c,
                         Align align) {
  const auto font = _assets ? _assets->font(_now.font) : Font::basic();
  const auto lines = font->lines(words, size, b.width);
  const double tall = font->line_height(size);
  Vector2 at{align == Align::Start ? b.left() : align == Align::End ? b.right() : b.center().x,
             b.center().y - tall * double(lines.size()) / 2};
  for (const std::string_view line : lines) {
    draw_text(line, at, size, c, align);
    at.y += tall;
  }
}

Vector2 Graphics::measure_text(std::string_view words, double size, double widest) const {
  const auto font = _assets ? _assets->font(_now.font) : Font::basic();
  return font->measure(words, size, widest);
}

void Graphics::draw_image(const std::string& name, const Rectangle& b, Color tint) {
  draw_image(name, Rectangle{}, b, tint);
}

void Graphics::draw_image(const std::string& name, const Rectangle& source, const Rectangle& b,
                          Color tint) {
  if (b.empty() || tint.alpha == 0) return;
  begin(Mark::Kind::Image);
  box(b), box(source), color(tint), text(name);
}

Vector2 Graphics::image_size(const std::string& name) const {
  return _assets ? _assets->image_size(name) : Vector2{};
}

Graphics::Scope Graphics::change(Placement by) {
  Scope scope(*this);
  _now.place = _now.place.after(by);
  return scope;
}

Graphics::Scope Graphics::moved(Vector2 by) { return change({1, 0, 0, 1, by.x, by.y}); }

Graphics::Scope Graphics::scaled(double times, Vector2 about) {
  return change({times, 0, 0, times, about.x * (1 - times), about.y * (1 - times)});
}

Graphics::Scope Graphics::turned(double radians, Vector2 about) {
  const double c = std::cos(radians), s = std::sin(radians);
  return change({c, s, -s, c, about.x - c * about.x + s * about.y,
                 about.y - s * about.x - c * about.y});
}

Graphics::Scope Graphics::camera(Vector2 center, double zoom) {
  return change({zoom, 0, 0, zoom, _size.x / 2 - center.x * zoom, _size.y / 2 - center.y * zoom});
}

Graphics::Scope Graphics::clipped(const Rectangle& b) {
  Scope scope(*this);
  const Rectangle there = _now.place.covering(b);
  _now.clip = _now.clip ? _now.clip->common(there) : there;
  return scope;
}

Graphics::Scope Graphics::faded(double amount) {
  Scope scope(*this);
  _now.solid *= std::clamp(amount, 0.0, 1.0);
  return scope;
}

Graphics::Scope Graphics::glowing() {
  Scope scope(*this);
  _now.glow = true;
  return scope;
}

Graphics::Scope Graphics::layer(int number) {
  Scope scope(*this);
  _now.layer = std::clamp(number, -1000000, 1000000);
  return scope;
}

Graphics::Scope Graphics::font(const std::string& name) {
  Scope scope(*this);
  // Words are drawn in the font they were measured in. In Loom's box there are none of the machine's to measure
  // with, so Basic is the one, and it is said so.
  _now.font = name;
  if (detail::boxed && name.starts_with("machine:")) {
    if (_assets) (void)_assets->font(name); // which says that Basic stands in for it
    _now.font.clear();
  }
  return scope;
}

std::string Graphics::take_ink() {
  _written = {};
  _written_band = 0;
  return std::exchange(_ink, {});
}

std::vector<Mark> read_ink(std::string_view ink) {
  std::vector<Mark> out;
  Reader in{ink};
  Mark look; // what the next mark starts from
  bool sorted = true;
  while (in.more()) {
    const std::uint8_t what = in.byte();
    switch (what) {
    case Place:
      look.place = {};
      for (double* v : {&look.place.a, &look.place.b, &look.place.c, &look.place.d, &look.place.x,
                        &look.place.y})
        *v = in.number();
      continue;
    case Clip: look.clip = in.box(); continue;
    case NoClip: look.clip.reset(); continue;
    case Layer: {
      std::uint64_t v = 0;
      for (int i = 0; i < 8; ++i) v |= std::uint64_t(in.byte()) << (8 * i);
      look.layer = std::int64_t(v);
      continue;
    }
    case Glow: look.glow = true; continue;
    case NoGlow: look.glow = false; continue;
    case FontName: look.font = in.text(); continue;
    default: break;
    }
    if (what > std::uint8_t(Mark::Kind::Shade)) break;
    Mark m = look;
    m.kind = Mark::Kind(what);
    switch (m.kind) {
    case Mark::Kind::Fill:
      m.box = in.box(), m.color = in.color(), m.color2 = in.color();
      m.rounded = in.number(), m.soft = in.number();
      break;
    case Mark::Kind::Stroke:
      m.box = in.box(), m.color = in.color(), m.thickness = in.number(), m.rounded = in.number();
      break;
    case Mark::Kind::Oval: m.box = in.box(), m.color = in.color(), m.color2 = in.color(); break;
    case Mark::Kind::Ring:
      m.box = in.box(), m.color = in.color(), m.thickness = in.number();
      break;
    case Mark::Kind::Line: {
      const Vector2 a = in.point(), b = in.point();
      m.points = {a, b};
      m.box = {std::min(a.x, b.x), std::min(a.y, b.y), std::abs(a.x - b.x), std::abs(a.y - b.y)};
      m.color = in.color(), m.thickness = in.number();
      break;
    }
    case Mark::Kind::Shape: {
      m.color = in.color();
      const double corners = in.number();
      if (corners < 0 || corners * 8 > double(ink.size())) return out;
      double l = 1e9, t = 1e9, r = -1e9, b = -1e9;
      for (int i = 0; i < int(corners); ++i) {
        const Vector2 p = in.point();
        m.points.push_back(p);
        l = std::min(l, p.x), r = std::max(r, p.x), t = std::min(t, p.y), b = std::max(b, p.y);
      }
      m.box = {l, t, r - l, b - t};
      break;
    }
    case Mark::Kind::Text:
      m.box = in.box(), m.size = in.number(), m.color = in.color(), m.text = in.text();
      break;
    case Mark::Kind::Image:
      m.box = in.box(), m.source = in.box(), m.color = in.color(), m.text = in.text();
      break;
    case Mark::Kind::Pattern:
      m.box = in.box(), m.color = in.color(), m.size = in.number(), m.thickness = in.number();
      m.rounded = in.number(), m.text = in.text();
      break;
    case Mark::Kind::Shade:
      m.box = in.box(), m.color = in.color(), m.rounded = in.number(), m.text = in.text();
      break;
    }
    if (!in.ok) break;
    if (!out.empty() && out.back().layer > m.layer) sorted = false;
    out.push_back(std::move(m));
  }
  if (!sorted) {
    std::stable_sort(out.begin(), out.end(),
                     [](const Mark& a, const Mark& b) { return a.layer < b.layer; });
  }
  return out;
}

} // namespace zen
