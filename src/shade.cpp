#include <zengine/shade.hpp>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <format>
#include <map>

namespace zen {

namespace {

constexpr double pi_value = 3.14159265358979323846;

/// How much of a pixel at (px, py) is inside a box `w` by `h` with corners rounded by `r`.
double inside_rounded(double px, double py, double w, double h, double r) {
  if (r <= 0) return 1;
  r = std::min(r, std::min(w, h) / 2);
  const double cx = std::clamp(px, r, w - r), cy = std::clamp(py, r, h - r);
  const double d = std::hypot(px - cx, py - cy);
  return std::clamp(r - d + 0.5, 0.0, 1.0);
}

double smooth(double edge0, double edge1, double v) {
  if (edge0 == edge1) return v < edge0 ? 0 : 1;
  const double t = std::clamp((v - edge0) / (edge1 - edge0), 0.0, 1.0);
  return t * t * (3 - 2 * t);
}

double hash(double x, double y) {
  const double h = std::sin(x * 127.1 + y * 311.7) * 43758.5453123;
  return h - std::floor(h);
}

double noise(double x, double y) {
  const double ix = std::floor(x), iy = std::floor(y), fx = x - ix, fy = y - iy;
  const double ux = fx * fx * (3 - 2 * fx), uy = fy * fy * (3 - 2 * fy);
  const double a = hash(ix, iy), b = hash(ix + 1, iy);
  const double c = hash(ix, iy + 1), d = hash(ix + 1, iy + 1);
  return a + (b - a) * ux + (c - a) * uy + (a - b - c + d) * ux * uy;
}

void put(std::vector<std::uint8_t>& out, std::size_t at, double r, double g, double b, double a) {
  const auto byte = [](double v) {
    return std::uint8_t(std::lround(std::clamp(v, 0.0, 1.0) * 255));
  };
  out[at] = byte(r), out[at + 1] = byte(g), out[at + 2] = byte(b), out[at + 3] = byte(a);
}

} // namespace

// ---- patterns ----

const std::vector<std::string>& pattern_kinds() {
  static const std::vector<std::string> kinds{"stripes", "columns", "diagonal", "grid",
                                              "checks",  "dots",    "waves"};
  return kinds;
}

std::vector<std::uint8_t> pattern_pixels(const Pattern& p, int width, int height, double scale,
                                         double rounded) {
  const std::size_t cells = std::size_t(std::max(0, width)) * std::size_t(std::max(0, height));
  std::vector<std::uint8_t> out(cells * 4, 0);
  const double s = std::max(2.0, p.size * scale), th = std::max(0.5, p.thickness * scale);
  const double r = p.color.red / 255.0, g = p.color.green / 255.0, b = p.color.blue / 255.0;
  const double solid = p.color.alpha / 255.0;
  // How much of a line `th` thick, at the start of every `s`, covers the pixel at `v`.
  const auto stripe = [&](double v) {
    const double m = v - std::floor(v / s) * s; // where in its cell
    return std::clamp(th - m + 0.5, 0.0, 1.0) * std::clamp(m + 0.5, 0.0, 1.0);
  };
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      const double px = x + 0.5, py = y + 0.5;
      double c = 0;
      if (p.kind == "stripes") c = stripe(py);
      else if (p.kind == "columns") c = stripe(px);
      else if (p.kind == "diagonal") c = stripe((px + py) / std::sqrt(2.0));
      else if (p.kind == "grid") c = std::max(stripe(px), stripe(py));
      else if (p.kind == "checks")
        c = (int(std::floor(px / s)) + int(std::floor(py / s))) % 2 == 0 ? 1 : 0;
      else if (p.kind == "dots") {
        const double cx = (std::floor(px / s) + 0.5) * s, cy = (std::floor(py / s) + 0.5) * s;
        c = std::clamp(th - std::hypot(px - cx, py - cy) + 0.5, 0.0, 1.0);
      } else if (p.kind == "waves") {
        const double m = py - std::floor(py / s) * s;
        const double mid = s / 2 + std::sin(px / s * 2 * pi_value) * s / 4;
        c = std::clamp(th / 2 - std::abs(m - mid) + 0.5, 0.0, 1.0);
      }
      c *= inside_rounded(px, py, width, height, rounded * scale);
      const std::size_t at = (std::size_t(y) * std::size_t(width) + std::size_t(x)) * 4;
      if (c > 0) put(out, at, r, g, b, c * solid);
    }
  }
  return out;
}

// ---- shaders ----

enum class Shader::Op : std::uint8_t {
  Push, Load, Store, Add, Sub, Mul, Div, Pow, Neg,
  Sin, Cos, Tan, Abs, Floor, Fract, Sqrt, Exp, Log,
  Min, Max, Mod, PowF, Atan2, Step, Length, Noise,
  Mix, Clamp, Smoothstep,
};

namespace {

struct Function {
  Shader::Op op;
  int arguments;
};

const std::map<std::string, Function, std::less<>>& functions() {
  using O = Shader::Op;
  static const std::map<std::string, Function, std::less<>> all{
      {"sin", {O::Sin, 1}},     {"cos", {O::Cos, 1}},     {"tan", {O::Tan, 1}},
      {"abs", {O::Abs, 1}},     {"floor", {O::Floor, 1}}, {"fract", {O::Fract, 1}},
      {"sqrt", {O::Sqrt, 1}},   {"exp", {O::Exp, 1}},     {"log", {O::Log, 1}},
      {"min", {O::Min, 2}},     {"max", {O::Max, 2}},     {"mod", {O::Mod, 2}},
      {"pow", {O::PowF, 2}},    {"atan2", {O::Atan2, 2}}, {"step", {O::Step, 2}},
      {"length", {O::Length, 2}}, {"noise", {O::Noise, 2}}, {"mix", {O::Mix, 3}},
      {"clamp", {O::Clamp, 3}}, {"smoothstep", {O::Smoothstep, 3}},
  };
  return all;
}

/// The names every shader is given: x, y, px, py, w, h, t, pi, in these slots.
const char* given[] = {"x", "y", "px", "py", "w", "h", "t", "pi"};
constexpr int given_count = 8;

/// Reads one statement's formula into steps: a parser by how tightly each operator binds.
class Reader {
public:
  Reader(std::string_view text, std::map<std::string, int, std::less<>>& names,
         std::vector<Shader::Step>& out, bool& moves)
      : _s(text), _names(names), _out(out), _moves(moves) {}

  bool formula(std::string* problem) {
    _problem = problem;
    if (!sum()) return false;
    blank();
    if (_at != _s.size()) return fail(std::format("'{}' is not understood", _s.substr(_at)));
    return true;
  }

private:
  bool fail(std::string why) {
    if (_problem->empty()) *_problem = std::move(why);
    return false;
  }
  void blank() {
    while (_at < _s.size() && std::isspace(static_cast<unsigned char>(_s[_at]))) ++_at;
  }
  bool see(char c) {
    blank();
    if (_at < _s.size() && _s[_at] == c) return ++_at, true;
    return false;
  }
  void emit(Shader::Op op, int slot = 0, double value = 0) { _out.push_back({op, slot, value}); }

  /// One formula inside another, or one sign before another. Each is a call here, and there is an end to those.
  struct Deeper {
    int& deep;
    explicit Deeper(int& d) : deep(++d) {}
    ~Deeper() { --deep; }
  };
  bool too_deep() { return _deep > 200 && !fail("its brackets go too deep"); }

  bool sum() {
    if (!product()) return false;
    for (;;) {
      if (see('+')) {
        if (!product()) return false;
        emit(Shader::Op::Add);
      } else if (see('-')) {
        if (!product()) return false;
        emit(Shader::Op::Sub);
      } else {
        return true;
      }
    }
  }
  bool product() {
    if (!power()) return false;
    for (;;) {
      if (see('*')) {
        if (!power()) return false;
        emit(Shader::Op::Mul);
      } else if (see('/')) {
        if (!power()) return false;
        emit(Shader::Op::Div);
      } else {
        return true;
      }
    }
  }
  bool power() {
    const Deeper here(_deep);
    if (too_deep() || !unary()) return false;
    if (see('^')) {
      if (!power()) return false;
      emit(Shader::Op::Pow);
    }
    return true;
  }
  bool unary() {
    const Deeper here(_deep);
    if (too_deep()) return false;
    if (see('-')) {
      if (!unary()) return false;
      emit(Shader::Op::Neg);
      return true;
    }
    if (see('+')) return unary();
    return atom();
  }
  bool atom() {
    blank();
    if (_at >= _s.size()) return fail("a formula ends where a number or a name was wanted");
    if (see('(')) {
      if (!sum()) return false;
      return see(')') ? true : fail("a bracket is not closed");
    }
    const char c = _s[_at];
    if (std::isdigit(static_cast<unsigned char>(c)) || c == '.') {
      std::size_t used = 0;
      double v = 0;
      try {
        v = std::stod(std::string(_s.substr(_at, 64)), &used);
      } catch (...) {
        return fail("a number cannot be read");
      }
      _at += used;
      emit(Shader::Op::Push, 0, v);
      return true;
    }
    if (!std::isalpha(static_cast<unsigned char>(c)) && c != '_')
      return fail(std::format("'{}' is not understood", _s.substr(_at, 1)));
    const std::size_t from = _at;
    const auto part_of_name = [](char ch) {
      return std::isalnum(static_cast<unsigned char>(ch)) || ch == '_';
    };
    while (_at < _s.size() && part_of_name(_s[_at])) ++_at;
    const std::string name(_s.substr(from, _at - from));
    if (see('(')) {
      const auto f = functions().find(name);
      if (f == functions().end()) return fail(std::format("there is no function '{}'", name));
      for (int i = 0; i < f->second.arguments; ++i) {
        if (i > 0 && !see(',')) return fail(std::format("{} takes {}", name, f->second.arguments));
        if (!sum()) return false;
      }
      if (!see(')'))
        return fail(std::format("{} takes {}, then a closing bracket", name, f->second.arguments));
      emit(f->second.op);
      return true;
    }
    const auto slot = _names.find(name);
    if (slot == _names.end()) return fail(std::format("'{}' is not set before it is used", name));
    if (name == "t") _moves = true;
    emit(Shader::Op::Load, slot->second);
    return true;
  }

  std::string_view _s;
  std::size_t _at = 0;
  std::map<std::string, int, std::less<>>& _names;
  std::vector<Shader::Step>& _out;
  bool& _moves;
  std::string* _problem = nullptr;
  int _deep = 0;
};

std::string_view trimmed(std::string_view s) {
  while (!s.empty() && std::isspace(static_cast<unsigned char>(s.front()))) s.remove_prefix(1);
  while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) s.remove_suffix(1);
  return s;
}

} // namespace

std::shared_ptr<const Shader> Shader::compile(std::string_view source, std::string* problem) {
  problem->clear();
  auto s = std::make_shared<Shader>();
  std::map<std::string, int, std::less<>> names;
  for (int i = 0; i < given_count; ++i) names[given[i]] = i;
  int count = 0;
  if (source.size() > 65536) return *problem = "a shader is at most 65536 letters", nullptr;
  std::size_t from = 0;
  while (from <= source.size()) {
    std::size_t end = source.find_first_of(";\n", from);
    if (end == std::string_view::npos) end = source.size();
    const std::string_view statement = trimmed(source.substr(from, end - from));
    from = end + 1;
    if (statement.empty() || statement.starts_with('#')) continue;
    const auto eq = statement.find('=');
    if (eq == std::string_view::npos)
      return *problem = std::format("'{}' is not name = formula", statement), nullptr;
    const std::string name(trimmed(statement.substr(0, eq)));
    if (name.empty() || !std::isalpha(static_cast<unsigned char>(name[0])))
      return *problem = std::format("'{}' is not a name to set", name), nullptr;
    for (const char* g : given)
      if (name == g)
        return *problem = std::format("'{}' is given, and cannot be set", name), nullptr;
    if (++count > 64) return *problem = "a shader has at most 64 statements", nullptr;
    Reader r(statement.substr(eq + 1), names, s->_steps, s->_moves);
    if (!r.formula(problem)) return *problem = std::format("{}: {}", name, *problem), nullptr;
    auto [slot, fresh] = names.try_emplace(name, int(names.size()));
    s->_steps.push_back({Op::Store, slot->second, 0});
  }
  if (count == 0) return *problem = "a shader sets r, g and b", nullptr;
  s->_slots = int(names.size());
  const auto slot_of = [&](const char* n) {
    const auto at = names.find(n);
    return at == names.end() ? -1 : at->second;
  };
  s->_r = slot_of("r"), s->_g = slot_of("g"), s->_b = slot_of("b"), s->_a = slot_of("a");
  if (s->_r < 0 && s->_g < 0 && s->_b < 0) return *problem = "a shader sets r, g or b", nullptr;
  if (s->_steps.size() > 4096) return *problem = "a shader is at most 4096 steps", nullptr;
  return s;
}

void Shader::run(double* v, double* stack) const {
  int top = 0;
  for (const Step& st : _steps) {
    switch (st.op) {
    case Op::Push: stack[top++] = st.value; break;
    case Op::Load: stack[top++] = v[st.slot]; break;
    case Op::Store: v[st.slot] = stack[--top]; break;
    case Op::Add: --top, stack[top - 1] += stack[top]; break;
    case Op::Sub: --top, stack[top - 1] -= stack[top]; break;
    case Op::Mul: --top, stack[top - 1] *= stack[top]; break;
    case Op::Div: --top, stack[top - 1] = stack[top] == 0 ? 0 : stack[top - 1] / stack[top]; break;
    case Op::Pow:
    case Op::PowF: --top, stack[top - 1] = std::pow(stack[top - 1], stack[top]); break;
    case Op::Neg: stack[top - 1] = -stack[top - 1]; break;
    case Op::Sin: stack[top - 1] = std::sin(stack[top - 1]); break;
    case Op::Cos: stack[top - 1] = std::cos(stack[top - 1]); break;
    case Op::Tan: stack[top - 1] = std::tan(stack[top - 1]); break;
    case Op::Abs: stack[top - 1] = std::abs(stack[top - 1]); break;
    case Op::Floor: stack[top - 1] = std::floor(stack[top - 1]); break;
    case Op::Fract: stack[top - 1] -= std::floor(stack[top - 1]); break;
    case Op::Sqrt: stack[top - 1] = std::sqrt(std::max(0.0, stack[top - 1])); break;
    case Op::Exp: stack[top - 1] = std::exp(std::min(80.0, stack[top - 1])); break;
    case Op::Log: stack[top - 1] = std::log(std::max(1e-12, stack[top - 1])); break;
    case Op::Min: --top, stack[top - 1] = std::min(stack[top - 1], stack[top]); break;
    case Op::Max: --top, stack[top - 1] = std::max(stack[top - 1], stack[top]); break;
    case Op::Mod: {
      --top;
      const double m = stack[top];
      stack[top - 1] = m == 0 ? 0 : stack[top - 1] - std::floor(stack[top - 1] / m) * m;
      break;
    }
    case Op::Atan2: --top, stack[top - 1] = std::atan2(stack[top - 1], stack[top]); break;
    case Op::Step: --top, stack[top - 1] = stack[top] < stack[top - 1] ? 0 : 1; break;
    case Op::Length: --top, stack[top - 1] = std::hypot(stack[top - 1], stack[top]); break;
    case Op::Noise: --top, stack[top - 1] = noise(stack[top - 1], stack[top]); break;
    case Op::Mix: top -= 2, stack[top - 1] += (stack[top] - stack[top - 1]) * stack[top + 1]; break;
    case Op::Clamp:
      top -= 2;
      stack[top - 1] = std::clamp(stack[top - 1], stack[top], std::max(stack[top], stack[top + 1]));
      break;
    case Op::Smoothstep:
      top -= 2, stack[top - 1] = smooth(stack[top - 1], stack[top], stack[top + 1]);
      break;
    }
  }
}

Color Shader::at(double x, double y, double bw, double bh, double t) const {
  std::vector<double> v(std::size_t(_slots), 0.0), stack(_steps.size() + 4, 0.0);
  v[0] = x, v[1] = y, v[2] = x * bw, v[3] = y * bh, v[4] = bw, v[5] = bh, v[6] = t, v[7] = pi_value;
  run(v.data(), stack.data());
  const auto byte = [](double c) {
    return std::uint8_t(std::lround(std::clamp(c, 0.0, 1.0) * 255));
  };
  return Color(byte(_r >= 0 ? v[std::size_t(_r)] : 0), byte(_g >= 0 ? v[std::size_t(_g)] : 0),
               byte(_b >= 0 ? v[std::size_t(_b)] : 0), byte(_a >= 0 ? v[std::size_t(_a)] : 1));
}

std::vector<std::uint8_t> Shader::pixels(int width, int height, double bw, double bh, double t,
                                         double rounded) const {
  const std::size_t cells = std::size_t(std::max(0, width)) * std::size_t(std::max(0, height));
  std::vector<std::uint8_t> out(cells * 4, 0);
  std::vector<double> v(std::size_t(_slots), 0.0), stack(_steps.size() + 4, 0.0);
  for (int y = 0; y < height; ++y) {
    for (int x = 0; x < width; ++x) {
      const double fx = (x + 0.5) / width, fy = (y + 0.5) / height;
      v[0] = fx, v[1] = fy, v[2] = fx * bw, v[3] = fy * bh;
      v[4] = bw, v[5] = bh, v[6] = t, v[7] = pi_value;
      run(v.data(), stack.data());
      const double a =
          (_a >= 0 ? v[std::size_t(_a)] : 1) * inside_rounded(fx * bw, fy * bh, bw, bh, rounded);
      const auto slot = [&](int i) { return i >= 0 ? v[std::size_t(i)] : 0.0; };
      put(out, (std::size_t(y) * std::size_t(width) + std::size_t(x)) * 4, slot(_r), slot(_g),
          slot(_b), a);
    }
  }
  return out;
}

} // namespace zen
