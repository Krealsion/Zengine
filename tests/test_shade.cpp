#include <zengine/rehearsal.hpp>
#include <zengine/shade.hpp>

using namespace zen;

namespace {
/// The alpha of the pixel at (x, y) of `pixels`, `width` wide.
int alpha(const std::vector<std::uint8_t>& pixels, int width, int x, int y) {
  return pixels[(std::size_t(y) * std::size_t(width) + std::size_t(x)) * 4 + 3];
}
} // namespace

ZEN_TEST("a shader is read from its formulas and worked out for each pixel") {
  std::string problem;
  const auto s =
      Shader::compile("r = x; g = 1 - y\nb = mix(0, 1, 0.5); a = clamp(2, 0, 1)", &problem);
  ZEN_CHECK(s != nullptr);
  ZEN_CHECK_SAME(problem, std::string());
  ZEN_CHECK(!s->moves());
  const Color c = s->at(1, 0, 100, 100, 0);
  ZEN_CHECK_SAME(int(c.red), 255);
  ZEN_CHECK_SAME(int(c.green), 255);
  ZEN_CHECK_SAME(int(c.blue), 128);
  ZEN_CHECK_SAME(int(c.alpha), 255);
  const auto shine = Shader::compile(
      "k = 2 * pi\nr = 0.5 + 0.5 * sin(k * x + t)\ng = r ^ 2\nb = noise(px, py)", &problem);
  ZEN_CHECK(shine != nullptr);
  ZEN_CHECK(shine->moves());
  const auto pixels = shine->pixels(8, 4, 80, 40, 1.5);
  ZEN_CHECK_SAME(pixels.size(), std::size_t(8 * 4 * 4));
}

ZEN_TEST("a shader that cannot be read says why, by its name") {
  std::string problem;
  ZEN_CHECK(Shader::compile("r = sin(x", &problem) == nullptr);
  ZEN_CHECK(problem.find("r:") != std::string::npos);
  ZEN_CHECK(Shader::compile("r = wobble(x)", &problem) == nullptr);
  ZEN_CHECK(problem.find("wobble") != std::string::npos);
  ZEN_CHECK(Shader::compile("r = q * 2", &problem) == nullptr);
  ZEN_CHECK(problem.find("'q'") != std::string::npos);
  ZEN_CHECK(Shader::compile("x = 1", &problem) == nullptr);
  ZEN_CHECK(Shader::compile("", &problem) == nullptr);
  // As deep as its words go: reading it goes no deeper than there is room for.
  for (const char* again : {"(", "-", "+", "2^", "sin("}) {
    std::string deep = "r = ";
    while (deep.size() < 60'000) deep += again;
    ZEN_CHECK(Shader::compile(deep, &problem) == nullptr);
    ZEN_CHECK(problem.find("too deep") != std::string::npos);
  }
  ZEN_CHECK(Shader::compile("r = " + std::string(70'000, ' '), &problem) == nullptr);
  ZEN_CHECK(Shader::compile("r = " + std::string(60, '(') + "x" + std::string(60, ')'), &problem) != nullptr);
}

ZEN_TEST("a pattern's pixels are its colour where it is drawn and clear between") {
  const Pattern stripes{"stripes", Color(255, 0, 0), 10, 2};
  const auto p = pattern_pixels(stripes, 20, 20);
  ZEN_CHECK_SAME(alpha(p, 20, 5, 0), 255); // on a line
  ZEN_CHECK_SAME(alpha(p, 20, 5, 5), 0);   // between
  ZEN_CHECK_SAME(alpha(p, 20, 5, 10), 255);
  ZEN_CHECK_SAME(int(p[0]), 255);
  const auto checks = pattern_pixels({"checks", colors::white, 10, 1}, 20, 20);
  ZEN_CHECK_SAME(alpha(checks, 20, 2, 2), 255);
  ZEN_CHECK_SAME(alpha(checks, 20, 12, 2), 0);
  const auto dots = pattern_pixels({"dots", colors::white, 10, 3}, 20, 20);
  ZEN_CHECK_SAME(alpha(dots, 20, 5, 5), 255);
  ZEN_CHECK_SAME(alpha(dots, 20, 0, 0), 0);
  // Rounded: a corner is clear though a line runs through it.
  const auto round = pattern_pixels({"grid", colors::white, 10, 2}, 40, 40, 1, 12);
  ZEN_CHECK_SAME(alpha(round, 40, 0, 0), 0);
  ZEN_CHECK_SAME(alpha(round, 40, 20, 0), 255);
  ZEN_CHECK_SAME(pattern_kinds().size(), 7u);
}
