#include <cstring>
#include "painter.hpp"

#include <zengine/words.hpp>

#include <algorithm>
#include <cmath>
#include <format>

namespace zen {

namespace {

SDL_FColor lit(Color c, double solid = 1) {
  return {c.red / 255.f, c.green / 255.f, c.blue / 255.f, float(c.alpha / 255.0 * solid)};
}

bool upright(const Placement& p) { return p.b == 0 && p.c == 0 && p.a > 0 && p.d > 0; }
bool level(const Placement& p) { return p.b == 0 && p.c == 0; } ///< upright, or seen in a mirror

} // namespace

Painter::Painter(SDL_Renderer* renderer) : _renderer(renderer) {
  const auto most = SDL_GetNumberProperty(SDL_GetRendererProperties(renderer),
                                          SDL_PROP_RENDERER_MAX_TEXTURE_SIZE_NUMBER, 2048);
  _atlas_size = int(std::clamp<Sint64>(most, 512, 2048));
  _atlas = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, _atlas_size,
                             _atlas_size);
  SDL_SetTextureScaleMode(_atlas, SDL_SCALEMODE_LINEAR);
  empty_atlas();
}

Painter::~Painter() {
  forget_pictures();
  SDL_DestroyTexture(_atlas);
}

void Painter::forget_pictures() {
  for (auto& [name, p] : _pictures) SDL_DestroyTexture(p.texture);
  _pictures.clear();
  _picture_pixels = _made_pixels = 0;
  for (auto& [key, made] : _made) SDL_DestroyTexture(made.texture);
  _made.clear();
}

void Painter::new_frame() {
  _drawn = 0;
  ++_frame;
  _began = SDL_GetTicksNS(), _late = false, _spent = 0;
  if (_bounds.ms > 0) { // names cost it nothing, and us room
    if (_pictures.size() > 1024) forget_pictures();
    if (_complaints.size() > 64) _complaints.clear();
  }
  for (auto it = _made.begin(); it != _made.end();) {
    if (_frame - it->second.frame > 120) { // two seconds and more undrawn
      SDL_DestroyTexture(it->second.texture);
      _made_pixels -= it->second.pixels;
      it = _made.erase(it);
    } else {
      ++it;
    }
  }
}

void Painter::empty_atlas() {
  _cells.clear();
  _inked.clear();
  const std::vector<std::uint8_t> nothing(std::size_t(_atlas_size) * std::size_t(_atlas_size) * 4, 0);
  SDL_UpdateTexture(_atlas, nullptr, nothing.data(), _atlas_size * 4);
  // A solid corner, so that plain shapes can be drawn from the same texture as the letters and
  // go to the renderer together with them.
  const std::uint32_t solid[16] = {~0u, ~0u, ~0u, ~0u, ~0u, ~0u, ~0u, ~0u,
                                   ~0u, ~0u, ~0u, ~0u, ~0u, ~0u, ~0u, ~0u};
  const SDL_Rect corner{0, 0, 4, 4};
  SDL_UpdateTexture(_atlas, &corner, solid, 16);
  _pen_x = 5;
  _pen_y = 0;
  _row = 5;
}

bool Painter::out_of_time() {
  if (_unbounded) return false;
  if (_bounds.ms > 0 && !_late) _late = double(SDL_GetTicksNS() - _began) / 1e6 > _bounds.ms;
  return _late;
}

void Painter::spend(const Rectangle& where) {
  if (_unbounded) return;
  const Rectangle seen = where.common(_seen);
  if (_may_spend > 0 && !seen.empty() && (_spent += seen.width * seen.height) > _may_spend) _late = true;
}

// ---- triangles ----

int Painter::vertex(Vector2 p, SDL_FColor c, float u, float v) {
  SDL_Vertex out;
  out.position = {float(p.x), float(p.y)};
  out.color = c;
  out.tex_coord = {u / float(_atlas_size), v / float(_atlas_size)};
  _vertices.push_back(out);
  return int(_vertices.size()) - 1;
}

void Painter::triangle(int a, int b, int c) {
  _indices.push_back(a), _indices.push_back(b), _indices.push_back(c);
}

bool Painter::out_of_reach(const Vector2 (&corners)[4]) const {
  if (_bounds.ms <= 0) return false;
  for (const Vector2 p : corners)
    if (std::abs(p.x - _seen.x) > 65536 || std::abs(p.y - _seen.y) > 65536) return true;
  return false;
}

void Painter::quad(Vector2 from, Vector2 to, float u, float v, float u2, float v2, SDL_FColor c) {
  if (from.x > to.x) std::swap(from.x, to.x), std::swap(u, u2);
  if (from.y > to.y) std::swap(from.y, to.y), std::swap(v, v2);
  spend({from.x, from.y, to.x - from.x, to.y - from.y});
  const auto near = [](double& a, double& b, double low, double high, float& t, float& t2) {
    const double per = (double(t2) - t) / (b - a);
    if (a < low) t = float(t + (low - a) * per), a = low;
    if (b > high) t2 = float(t2 - (b - high) * per), b = high;
  };
  constexpr double far = 256;
  const Rectangle room = _seen.grown(far);
  if (from.x >= room.right() || to.x <= room.left() || from.y >= room.bottom() || to.y <= room.top()) return; // nobody sees it
  if (from.x < to.x) near(from.x, to.x, room.left(), room.right(), u, u2);
  if (from.y < to.y) near(from.y, to.y, room.top(), room.bottom(), v, v2);
  const int first = int(_vertices.size());
  const float at[4][4] = {{float(from.x), float(from.y), u, v}, {float(to.x), float(from.y), u2, v}, {float(to.x), float(to.y), u2, v2}, {float(from.x), float(to.y), u, v2}};
  for (const auto& p : at) _vertices.push_back({{p[0], p[1]}, c, {p[2], p[3]}});
  triangle(first, first + 1, first + 2), triangle(first, first + 2, first + 3);
}

void Painter::flush() {
  if (!_indices.empty()) {
    SDL_SetTextureBlendMode(_using, _glow ? SDL_BLENDMODE_ADD : SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(_renderer, _using, _vertices.data(), int(_vertices.size()), _indices.data(),
                       int(_indices.size()));
    _drawn += _indices.size() / 3;
  }
  _vertices.clear();
  _indices.clear();
}

void Painter::use(SDL_Texture* texture, bool glow) {
  if (texture == _using && glow == _glow && _vertices.size() < 60000) return;
  flush();
  _using = texture;
  _glow = glow;
}

void Painter::paint(const std::vector<Mark>& marks, const Placement& view, const Rectangle& pane,
                    Assets& assets, bool pixelated) {
  std::optional<Rectangle> clip = Rectangle{-1, -1, 0, 0};
  _may_spend = _bounds.times_over * pane.width * pane.height;
  _using = nullptr;
  for (const Mark& m : marks) {
    if (out_of_time()) break;
    Rectangle wanted = pane;
    if (m.clip) wanted = wanted.common(view.covering(*m.clip));
    if (wanted.empty()) continue;
    if (wanted != clip) {
      flush();
      clip = wanted;
      const int l = int(std::round(wanted.left())), t = int(std::round(wanted.top()));
      const SDL_Rect r{l, t, int(std::round(wanted.right())) - l, int(std::round(wanted.bottom())) - t};
      SDL_SetRenderClipRect(_renderer, &r);
    }
    const Placement at = view.after(m.place);
    const double room = m.thickness + m.soft * 2 + 2;
    const Rectangle covers = at.covering(m.box.grown(room));
    if (!covers.overlaps(wanted)) continue;
    _seen = wanted;
    if (m.kind != Mark::Kind::Text) spend(covers); // of letters, each by itself
    if (m.kind != Mark::Kind::Image) use(_atlas, m.glow);
    switch (m.kind) {
    case Mark::Kind::Fill: fill(m, at); break;
    case Mark::Kind::Stroke: stroke(m, at); break;
    case Mark::Kind::Oval: oval(m, at); break;
    case Mark::Kind::Ring: ring(m, at); break;
    case Mark::Kind::Line: line(m, at); break;
    case Mark::Kind::Shape: shape(m, at); break;
    case Mark::Kind::Text: text(m, at, assets); break;
    case Mark::Kind::Image: image(m, at, assets, pixelated); break;
    case Mark::Kind::Pattern: pattern(m, at); break;
    case Mark::Kind::Shade: shade(m, at); break;
    }
  }
  flush();
  SDL_SetRenderClipRect(_renderer, nullptr);
}

// ---- outlines ----

Painter::Outline Painter::box_outline(const Rectangle& box, double rounded, const Placement& at) const {
  Outline out;
  const double r = std::clamp(rounded, 0.0, std::min(box.width, box.height) / 2);
  const double scale = at.scale();
  // Enough corners that none can be seen: about a fifth of a pixel off the true curve.
  const int steps = r * scale < 0.5 ? 0 : std::clamp(int(std::ceil(std::sqrt(r * scale) * 1.3)), 2, 24);
  const Vector2 centers[] = {{box.right() - r, box.top() + r}, {box.right() - r, box.bottom() - r},
                             {box.left() + r, box.bottom() - r}, {box.left() + r, box.top() + r}};
  const double turn = std::atan2(at.b, at.a);
  const bool flipped = at.a * at.d - at.b * at.c < 0;
  for (int corner = 0; corner < 4; ++corner) {
    if (steps == 0) {
      const Vector2 way{corner < 2 ? 1.0 : -1.0, corner == 1 || corner == 2 ? 1.0 : -1.0};
      const Vector2 p = centers[corner] + way * r;
      out.points.push_back(at(p));
      // Out along both sides at once, so a side moved by one pixel stays straight.
      const Vector2 w = Vector2{flipped ? -way.x : way.x, way.y}.rotated(turn);
      out.out.push_back(w);
      continue;
    }
    for (int i = 0; i <= steps; ++i) {
      const double a = (corner - 1 + double(i) / steps) * pi / 2;
      const Vector2 way = Vector2::from_angle(a);
      out.points.push_back(at(centers[corner] + way * r));
      out.out.push_back(Vector2{flipped ? -way.x : way.x, way.y}.rotated(turn));
    }
  }
  return out;
}

Painter::Outline Painter::oval_outline(const Rectangle& box, const Placement& at) const {
  Outline out;
  const Vector2 c = box.center();
  const double rx = box.width / 2, ry = box.height / 2, scale = at.scale();
  const int steps = std::clamp(int(std::ceil(std::sqrt(std::max(rx, ry) * scale) * 5)), 8, 160);
  const double turn = std::atan2(at.b, at.a);
  const bool flipped = at.a * at.d - at.b * at.c < 0;
  for (int i = 0; i < steps; ++i) {
    const Vector2 way = Vector2::from_angle(2 * pi * i / steps);
    out.points.push_back(at(c + Vector2{way.x * rx, way.y * ry}));
    const Vector2 n = Vector2{way.x * ry, way.y * rx}.normalized();
    out.out.push_back(Vector2{flipped ? -n.x : n.x, n.y}.rotated(turn));
  }
  return out;
}

template <class A, class B>
void Painter::band(const Outline& o, double a, double b, A&& ca, B&& cb) {
  const int first = int(_vertices.size()), n = int(o.points.size());
  for (int i = 0; i < n; ++i) {
    const Vector2 p = o.points[std::size_t(i)], w = o.out[std::size_t(i)];
    vertex(p + w * a, ca(p));
    vertex(p + w * b, cb(p));
  }
  for (int i = 0; i < n; ++i) {
    const int p = first + i * 2, q = first + (i + 1) % n * 2;
    triangle(p, p + 1, q);
    triangle(q, p + 1, q + 1);
  }
}

template <class ColorAt>
void Painter::middle(const Outline& o, double inset, Vector2 center, SDL_FColor center_color,
                     ColorAt&& c) {
  const int hub = vertex(center, center_color), n = int(o.points.size());
  for (int i = 0; i < n; ++i) {
    const Vector2 p = o.points[std::size_t(i)];
    vertex(p + o.out[std::size_t(i)] * inset, c(p));
  }
  for (int i = 0; i < n; ++i) triangle(hub, hub + 1 + i, hub + 1 + (i + 1) % n);
}

// ---- the marks ----

void Painter::fill(const Mark& m, const Placement& at) {
  // Colour runs from top to bottom of the box, wherever the box has been turned to.
  const Vector2 top = at({m.box.center().x, m.box.top()}), bottom = at({m.box.center().x, m.box.bottom()});
  const Vector2 down = bottom - top;
  const double length = std::max(1e-6, down.length_squared());
  const bool plain = m.color == m.color2;
  const auto shade = [&](double solid) {
    return [&m, top, down, length, solid, plain, c = lit(m.color, solid)](Vector2 p) {
      if (plain) return c;
      const double t = std::clamp((p - top).dot(down) / length, 0.0, 1.0);
      return lit(m.color.mixed(m.color2, t), solid);
    };
  };
  const Vector2 center = at(m.box.center());

  if (m.soft > 0) {
    // A shadow: solid in the middle, and falling away on both sides of the edge.
    const double soft = m.soft * at.scale();
    const double half = std::min({soft / 2, m.box.width * at.scale() / 2, m.box.height * at.scale() / 2});
    const Outline o = box_outline(m.box, std::max(m.rounded, m.soft * 0.6), at);
    constexpr int rings = 6;
    const auto solid = [](double t) { return 1 - t * t * (3 - 2 * t); };
    middle(o, -half, center, shade(1)(center), shade(1));
    for (int i = 0; i < rings; ++i) {
      const double a = double(i) / rings, b = double(i + 1) / rings;
      band(o, lerp(-half, soft / 2, a), lerp(-half, soft / 2, b), shade(solid(a)), shade(solid(b)));
    }
    return;
  }

  if (upright(at) && m.rounded * at.scale() < 0.5) {
    const Vector2 a = at({m.box.left(), m.box.top()}), b = at({m.box.right(), m.box.bottom()});
    const auto whole = [](double v) { return std::abs(v - std::round(v)) < 0.02; };
    if (whole(a.x) && whole(a.y) && whole(b.x) && whole(b.y)) {
      const int v = vertex(a, lit(m.color));
      vertex({b.x, a.y}, lit(m.color)), vertex(b, lit(m.color2)), vertex({a.x, b.y}, lit(m.color2));
      triangle(v, v + 1, v + 2), triangle(v, v + 2, v + 3);
      return;
    }
  }
  const Outline o = box_outline(m.box, m.rounded, at);
  const double thin = std::min({0.5, m.box.width * at.scale() / 2, m.box.height * at.scale() / 2});
  const double solid = std::min(1.0, thin * 2); // thinner than a pixel covers less than one
  middle(o, -thin, center, shade(solid)(center), shade(solid));
  band(o, -thin, 0.5, shade(solid), shade(0));
}

void Painter::edge(const Outline& o, const Mark& m, double thick) {
  // The line lies just inside the outline. One pixel either side of it, it has faded to nothing.
  const double solid = std::min(1.0, thick);
  const double outer = thick >= 1 ? -0.5 : -thick / 2, inner = thick >= 1 ? -thick + 0.5 : -thick / 2;
  const auto on = [c = lit(m.color, solid)](Vector2) { return c; };
  const auto off = [c = lit(m.color, 0)](Vector2) { return c; };
  band(o, outer + 1, outer, off, on);
  if (inner < outer) band(o, outer, inner, on, on);
  band(o, inner, inner - 1, on, off);
}

void Painter::stroke(const Mark& m, const Placement& at) {
  edge(box_outline(m.box, m.rounded, at), m, m.thickness * at.scale());
}

void Painter::oval(const Mark& m, const Placement& at) {
  const Outline o = oval_outline(m.box, at);
  const double thin = std::min({0.5, m.box.width * at.scale() / 2, m.box.height * at.scale() / 2});
  const double solid = std::min(1.0, thin * 2);
  if (m.color.alpha != m.color2.alpha && std::max(m.box.width, m.box.height) * at.scale() > 16) {
    // A light. Fading in a straight line it would seem to stop at a ring around it, so it starts
    // to fade slowly and ends slowly.
    const Vector2 center = at(m.box.center());
    const int n = int(o.points.size()), hub = vertex(center, lit(m.color));
    constexpr int rings = 7;
    for (int r = 1; r <= rings; ++r) {
      const double t = double(r) / rings;
      const SDL_FColor c = lit(m.color.mixed(m.color2, t * t * (3 - 2 * t)));
      for (const Vector2 p : o.points) vertex(center + (p - center) * t, c);
      const int here = hub + 1 + (r - 1) * n, before = here - n;
      for (int i = 0; i < n; ++i) {
        const int j = (i + 1) % n;
        if (r == 1) {
          triangle(hub, here + i, here + j);
        } else {
          triangle(before + i, here + i, before + j);
          triangle(before + j, here + i, here + j);
        }
      }
    }
    if (m.color2.alpha > 0)
      band(o, 0, 1, [c = lit(m.color2)](Vector2) { return c; }, [c = lit(m.color2, 0)](Vector2) { return c; });
    return;
  }
  const auto edge = [c = lit(m.color2, solid)](Vector2) { return c; };
  middle(o, -thin, at(m.box.center()), lit(m.color, solid), edge);
  band(o, -thin, 0.5, edge, [c = lit(m.color2, 0)](Vector2) { return c; });
}

void Painter::ring(const Mark& m, const Placement& at) {
  edge(oval_outline(m.box, at), m, m.thickness * at.scale());
}

void Painter::line(const Mark& m, const Placement& at) {
  // A line is a long box with round ends, so that the pieces of a path join without gaps.
  const Vector2 a = at(m.points[0]), b = at(m.points[1]);
  const double thick = std::max(0.2, m.thickness * at.scale());
  const Vector2 along = (b - a).length() > 1e-6 ? (b - a).normalized() : Vector2{1, 0};
  const double r = thick / 2, turn = along.angle();
  const int steps = thick <= 2 ? 2 : std::clamp(int(std::ceil(std::sqrt(r) * 3)), 3, 24);
  Outline o;
  for (const bool end : {true, false}) {
    for (int i = 0; i <= steps; ++i) {
      const double angle = turn + (end ? -pi / 2 : pi / 2) + pi * i / steps;
      const Vector2 way = Vector2::from_angle(angle);
      o.points.push_back((end ? b : a) + way * r);
      o.out.push_back(way);
    }
  }
  const double thin = std::min(0.5, r), solid = std::min(1.0, thick);
  const auto on = [c = lit(m.color, solid)](Vector2) { return c; };
  middle(o, -thin, (a + b) / 2, lit(m.color, solid), on);
  band(o, -thin, 0.5, on, [c = lit(m.color, 0)](Vector2) { return c; });
}

void Painter::shape(const Mark& m, const Placement& at) {
  std::vector<Vector2> p;
  for (const Vector2 each : m.points) {
    const Vector2 there = at(each);
    if (p.empty() || there.distance_to(p.back()) > 1e-4) p.push_back(there);
  }
  while (p.size() > 1 && p.front().distance_to(p.back()) < 1e-4) p.pop_back();
  if (p.size() < 3) return;
  const auto cross = [](Vector2 a, Vector2 b) { return a.x * b.y - a.y * b.x; };
  double area = 0;
  for (std::size_t i = 0; i < p.size(); ++i) area += cross(p[i], p[(i + 1) % p.size()]);
  if (area < 0) std::reverse(p.begin(), p.end());

  Outline o{p, {}};
  const std::size_t n = p.size();
  for (std::size_t i = 0; i < n; ++i) {
    const Vector2 before = (p[i] - p[(i + n - 1) % n]).normalized(), after = (p[(i + 1) % n] - p[i]).normalized();
    const Vector2 a{before.y, -before.x}, b{after.y, -after.x};
    const Vector2 sum = a + b;
    // Out far enough to move both sides by one, and not much further at a sharp point.
    o.out.push_back(sum * (1 / std::max(0.35, 1 + a.dot(b))));
  }
  const SDL_FColor on = lit(m.color), off = lit(m.color, 0);
  const int first = int(_vertices.size());
  for (std::size_t i = 0; i < n; ++i) vertex(p[i] - o.out[i] * 0.5, on);
  // Cut one corner off at a time, taking any that has no other corner inside it.
  std::vector<int> left(n);
  for (std::size_t i = 0; i < n; ++i) left[i] = int(i);
  std::size_t tries = 0;
  for (std::size_t i = 0; left.size() > 2 && tries < left.size();) {
    const std::size_t k = left.size();
    const int ia = left[(i + k - 1) % k], ib = left[i % k], ic = left[(i + 1) % k];
    const Vector2 a = p[std::size_t(ia)], b = p[std::size_t(ib)], c = p[std::size_t(ic)];
    bool ear = cross(b - a, c - b) > 0;
    for (const int j : left) {
      if (!ear) break;
      if (j == ia || j == ib || j == ic) continue;
      const Vector2 q = p[std::size_t(j)];
      if (cross(b - a, q - a) >= 0 && cross(c - b, q - b) >= 0 && cross(a - c, q - c) >= 0) ear = false;
    }
    if (ear) {
      triangle(first + ia, first + ib, first + ic);
      left.erase(left.begin() + std::ptrdiff_t(i % k));
      tries = 0;
      if (i >= left.size()) i = 0;
    } else {
      i = (i + 1) % k;
      ++tries;
    }
  }
  band(o, -0.5, 0.5, [on](Vector2) { return on; }, [off](Vector2) { return off; });
}

// ---- letters ----

const Painter::Cell* Painter::glyph(const Font& font, char32_t c, double size, int shift,
                                    Color ink, char32_t next) {
  auto known = _fonts.find(&font);
  if (known == _fonts.end()) return nullptr;
  // An emoji asked for (U+FE0F after it) is another glyph than the sign: a bit above the character.
  const std::uint64_t asked = next == 0xFE0F ? 1u << 23 : next == 0xFE0E ? 1u << 22 : 0;
  const std::uint64_t key = (std::uint64_t(known->second.first) << 48) | ((std::uint64_t(c) | asked) << 24) |
                            (std::uint64_t(std::lround(size * 4)) << 4) | std::uint64_t(shift);
  const std::uint32_t inked = (std::uint32_t(ink.red) << 24) | (std::uint32_t(ink.green) << 16) |
                              (std::uint32_t(ink.blue) << 8) | ink.alpha;
  if (const auto found = _cells.find(key); found != _cells.end()) {
    if (!found->second.coloured) return &found->second;
    if (const auto in = _inked.find({key, inked}); in != _inked.end()) return &in->second;
  }

  const Glyph g = font.draw(c, size, shift / 4.0, ink, next);
  Cell cell{0, 0, g.width, g.height, g.left, g.top, !g.pixels.empty()};
  if (g.width > 0) {
    const int w = g.width + 2, h = g.height + 2; // a clear pixel all around
    if (_pen_x + w > _atlas_size) _pen_x = 0, _pen_y += _row, _row = 0;
    if (_pen_y + h > _atlas_size) {
      flush();
      empty_atlas();
    }
    std::vector<std::uint8_t> pixels(std::size_t(w) * std::size_t(h) * 4, 255);
    for (int y = 0; y < h; ++y) {
      for (int x = 0; x < w; ++x) {
        const bool in = x > 0 && y > 0 && x <= g.width && y <= g.height;
        const std::size_t from = std::size_t(y - 1) * std::size_t(g.width) + std::size_t(x - 1);
        std::uint8_t* to = &pixels[(std::size_t(y) * std::size_t(w) + std::size_t(x)) * 4];
        if (in && cell.coloured) {
          std::memcpy(to, &g.pixels[from * 4], 4);
        } else {
          to[3] = in ? g.coverage[from] : 0;
        }
      }
    }
    const SDL_Rect r{_pen_x, _pen_y, w, h};
    SDL_UpdateTexture(_atlas, &r, pixels.data(), w * 4);
    cell.u = float(_pen_x + 1), cell.v = float(_pen_y + 1);
    _pen_x += w;
    _row = std::max(_row, h);
  }
  if (cell.coloured) {
    _cells.emplace(key, cell); // says it is in colour; each ink has its own
    return &_inked.insert_or_assign({key, inked}, cell).first->second;
  }
  return &_cells.emplace(key, cell).first->second;
}

void Painter::text(const Mark& m, const Placement& at, Assets& assets) {
  const std::shared_ptr<const Font> font = assets.font(m.font);
  _fonts.try_emplace(font.get(), int(_fonts.size()) + 1, font);
  const double wanted = m.size * at.scale();
  if (wanted < 1) return;
  // Sizes near each other share glyphs, or a word that grows would fill the atlas by itself. The
  // quads are scaled by what is left.
  const double step = wanted < 48 ? 0.25 : wanted < 100 ? 1 : 8;
  const double drawn = std::min(240.0, std::max(1.0, std::round(wanted / step) * step));
  const double stretch = wanted / drawn;
  const bool straight = upright(at) && std::abs(at.a - at.d) < 1e-9;
  const SDL_FColor text_color = lit(m.color);

  const Vector2 along = Vector2{at.a, at.b}.normalized(), down = Vector2{at.c, at.d}.normalized();
  Vector2 pen = at({m.box.x, m.box.y + font->ascent(m.size)});
  if (straight) pen.y = std::round(pen.y); // on a whole pixel, so that flat strokes are sharp

  for (std::size_t i = 0, n = 0; i < m.text.size();) {
    if (++n % 32 == 0 && out_of_time()) return;
    const auto [c, next] = Font::next_two(m.text, i);
    const double step_on = font->advance(c, wanted, next);
    Vector2 at_pen = pen;
    int shift = 0;
    if (straight && stretch == 1) {
      const double whole = std::floor(pen.x);
      shift = int((pen.x - whole) * 4);
      at_pen.x = whole;
    }
    const Cell* g = c > 32 ? glyph(*font, c, drawn, shift, m.color, next) : nullptr;
    if (g && g->width > 0) {
      // A glyph in colours of its own is drawn as they are, as faint as the text is.
      const SDL_FColor color = g->coloured ? SDL_FColor{1, 1, 1, float(m.color.alpha / 255.0)} : text_color;
      const auto corner = [&](double x, double y) {
        return at_pen + along * ((g->left + x) * stretch) + down * ((-g->top + y) * stretch);
      };
      const double w = g->width, h = g->height;
      if (!level(at) && out_of_reach({corner(-1, -1), corner(w + 1, -1), corner(w + 1, h + 1), corner(-1, h + 1)})) return;
      if (level(at)) {
        quad(corner(-1, -1), corner(w + 1, h + 1), (g->u - 1) / float(_atlas_size), (g->v - 1) / float(_atlas_size),
             (g->u + float(w) + 1) / float(_atlas_size), (g->v + float(h) + 1) / float(_atlas_size), color);
        pen += along * step_on;
        continue;
      }
      // The clear pixel around it goes too, for an edge that falls between pixels to fade into.
      const int v = vertex(corner(-1, -1), color, g->u - 1, g->v - 1);
      vertex(corner(w + 1, -1), color, float(g->u + w + 1), g->v - 1);
      vertex(corner(w + 1, h + 1), color, float(g->u + w + 1), float(g->v + h + 1));
      vertex(corner(-1, h + 1), color, g->u - 1, float(g->v + h + 1));
      triangle(v, v + 1, v + 2), triangle(v, v + 2, v + 3);
    }
    pen += along * step_on;
  }
}

// ---- pictures ----

void Painter::image(const Mark& m, const Placement& at, Assets& assets, bool pixelated) {
  auto [found, fresh] = _pictures.try_emplace(m.text);
  Picture& p = found->second;
  if (fresh) {
    const auto bytes = assets.read(m.text);
    const auto size = bytes ? png_size(*bytes) : std::nullopt;
    const std::int64_t pixels = size ? std::int64_t(size->first) * size->second : 0;
    if (_bounds.pixels > 0 && _picture_pixels + pixels > _bounds.pixels) {
      _complaints.push_back("The picture " + m.text + " is not drawn: with it there would be more of them than this game may show.");
    } else if (const auto read = size ? read_png(*bytes) : std::nullopt) {
      _picture_pixels += pixels;
      p.width = read->width, p.height = read->height;
      p.texture = SDL_CreateTexture(_renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC,
                                    read->width, read->height);
      if (!p.texture) _complaints.push_back("The picture " + m.text + " could not be drawn: " + SDL_GetError());
      SDL_UpdateTexture(p.texture, nullptr, read->pixels.data(), read->width * 4);
    } else {
      _complaints.push_back(detail::no_picture(m.text, bytes.has_value()));
    }
  }
  const Vector2 corners[] = {at({m.box.left(), m.box.top()}), at({m.box.right(), m.box.top()}),
                             at({m.box.right(), m.box.bottom()}), at({m.box.left(), m.box.bottom()})};
  if (!p.texture) {
    // A picture that is missing is drawn as one that plainly is.
    use(_atlas, false);
    const SDL_FColor c{1, 0, 0.8f, 0.6f};
    const int v = vertex(corners[0], c);
    for (int i = 1; i < 4; ++i) vertex(corners[i], c);
    triangle(v, v + 1, v + 2), triangle(v, v + 2, v + 3);
    return;
  }
  SDL_SetTextureScaleMode(p.texture, pixelated ? SDL_SCALEMODE_NEAREST : SDL_SCALEMODE_LINEAR);
  use(p.texture, m.glow);
  const Rectangle s = m.source.empty() ? Rectangle(0, 0, p.width, p.height) : m.source;
  const SDL_FColor c = lit(m.color);
  const float l = float(s.left() / p.width), r = float(s.right() / p.width), t = float(s.top() / p.height),
              b = float(s.bottom() / p.height);
  if (level(at)) return quad(corners[0], corners[2], l, t, r, b, c);
  if (out_of_reach(corners)) return;
  const float uv[4][2] = {{l, t}, {r, t}, {r, b}, {l, b}};
  const int v = int(_vertices.size());
  for (int i = 0; i < 4; ++i) {
    vertex(corners[i], c);
    _vertices.back().tex_coord = {uv[i][0], uv[i][1]};
  }
  triangle(v, v + 1, v + 2), triangle(v, v + 2, v + 3);
}

// ---- patterns and shaders ----

void Painter::cover(SDL_Texture* texture, const Mark& m, const Placement& at) {
  const Vector2 corners[] = {at({m.box.left(), m.box.top()}), at({m.box.right(), m.box.top()}),
                             at({m.box.right(), m.box.bottom()}),
                             at({m.box.left(), m.box.bottom()})};
  use(texture, m.glow);
  const float uv[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
  const SDL_FColor c = texture == _atlas ? SDL_FColor{1, 0, 0.8f, 0.6f} : SDL_FColor{1, 1, 1, 1};
  if (level(at) && texture != _atlas) return quad(corners[0], corners[2], 0, 0, 1, 1, c);
  if (out_of_reach(corners)) return;
  const int v = int(_vertices.size());
  for (int i = 0; i < 4; ++i) {
    vertex(corners[i], c);
    if (texture != _atlas) _vertices.back().tex_coord = {uv[i][0], uv[i][1]};
  }
  triangle(v, v + 1, v + 2), triangle(v, v + 2, v + 3);
}

void Painter::pattern(const Mark& m, const Placement& at) {
  // Made at the pixels the box covers on the screen, so its lines are sharp at any size.
  const double scale = at.scale();
  const int w = std::clamp(int(std::ceil(m.box.width * scale)), 1, 4096);
  const int h = std::clamp(int(std::ceil(m.box.height * scale)), 1, 4096);
  const std::string key =
      std::format("p {} {} {} {} {} {} {} {} {} {}", m.text, m.color.red, m.color.green,
                  m.color.blue, m.color.alpha, m.size, m.thickness, m.rounded, w, h);
  if (_bounds.pixels > 0 && !_made.contains(key) && _made_pixels + std::int64_t(w) * h > _bounds.pixels) return cover(_atlas, m, at);
  Made& made = _made[key];
  made.frame = _frame;
  if (!made.texture) {
    _made_pixels += made.pixels = std::int64_t(w) * h;
    const auto pixels =
        pattern_pixels({m.text, m.color, m.size, m.thickness}, w, h, scale, m.rounded);
    made.texture =
        SDL_CreateTexture(_renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, w, h);
    SDL_SetTextureBlendMode(made.texture, SDL_BLENDMODE_BLEND);
    SDL_SetTextureScaleMode(made.texture, SDL_SCALEMODE_LINEAR);
    SDL_UpdateTexture(made.texture, nullptr, pixels.data(), w * 4);
  }
  cover(made.texture, m, at);
}

void Painter::shade(const Mark& m, const Placement& at) {
  // Worked out at a third of the box's pixels at most 320 across, and smoothed when drawn.
  const double scale = at.scale();
  const double bw = std::max(1.0, m.box.width * scale), bh = std::max(1.0, m.box.height * scale);
  const double fewer = std::max({1.0, bw / 320, bh / 320, 3.0});
  const int w = std::clamp(int(std::ceil(bw / fewer)), 1, 320);
  const int h = std::clamp(int(std::ceil(bh / fewer)), 1, 320);
  const std::string key = std::format("s {} {} {} {}", m.text, m.rounded, w, h);
  Made& made = _made[key];
  made.frame = _frame;
  if (!made.texture && made.drawn_at < 0) {
    std::string problem;
    made.shader = Shader::compile(m.text, &problem);
    if (made.shader && _bounds.steps > 0 && made.shader->steps() > _bounds.steps)
      made.shader = nullptr, problem = std::format("it is of more than the {} steps this game may ask for", _bounds.steps);
    if (!made.shader) {
      made.drawn_at = 0; // tried once
      _complaints.push_back(std::format("A shader could not be read: {}. It begins \"{}\".", problem,
                                        m.text.substr(0, m.text.find('\n'))));
    }
    if (made.shader) {
      made.texture =
          SDL_CreateTexture(_renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STREAMING, w, h);
      SDL_SetTextureBlendMode(made.texture, SDL_BLENDMODE_BLEND);
      SDL_SetTextureScaleMode(made.texture, SDL_SCALEMODE_LINEAR);
    }
  }
  if (!made.shader) return cover(_atlas, m, at); // drawn as plainly wrong, as a missing picture is
  const double t = double(SDL_GetTicks()) / 1000;
  if (made.drawn_at < 0 || (made.shader->moves() && t != made.drawn_at)) {
    const auto pixels = made.shader->pixels(w, h, bw, bh, t, m.rounded * scale);
    SDL_UpdateTexture(made.texture, nullptr, pixels.data(), w * 4);
    made.drawn_at = t;
  }
  SDL_SetTextureAlphaModFloat(made.texture, float(m.color.alpha / 255.0));
  cover(made.texture, m, at);
}

} // namespace zen
