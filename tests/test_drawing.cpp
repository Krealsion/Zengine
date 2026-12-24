#include <zengine/assets.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <zengine/bitmap.hpp>
#include <zengine/graphics.hpp>
#include <zengine/random.hpp>
#include <zengine/rehearsal.hpp>

extern const unsigned char zen_basic_font[];
extern const unsigned long long zen_basic_font_size;

using namespace zen;

namespace {

/// Basic, to be broken: the bytes of a font whose tables can be put in another's place.
struct Broken {
  std::string bytes{reinterpret_cast<const char*>(zen_basic_font), std::size_t(zen_basic_font_size)};

  static std::string number(std::uint32_t v, int size) {
    std::string out;
    while (size--) out += char(v >> (8 * size));
    return out;
  }
  std::uint32_t read(std::size_t at, int size) const {
    std::uint32_t v = 0;
    while (size--) v = v << 8 | std::uint8_t(bytes[at++]);
    return v;
  }
  void write(std::size_t at, std::uint32_t v, int size) { bytes.replace(at, std::size_t(size), number(v, size)); }
  /// Where the directory says where the table `tag` is.
  std::size_t place(const char* tag) const { return bytes.find(tag) + 8; }
  std::size_t table(const char* tag) const { return read(place(tag), 4); }
  void put(const char* tag, const std::string& table) {
    write(place(tag), std::uint32_t(bytes.size()), 4);
    bytes += table;
  }
  /// Have this glyph in the place of every one there is.
  void every_glyph(const std::string& glyph) {
    write(table("head") + 50, 1, 2); // places in four bytes each
    const std::size_t count = read(table("maxp") + 4, 2);
    std::string places, all;
    for (std::size_t i = 0; i <= count; ++i) {
      places += number(std::uint32_t(all.size()), 4);
      if (i < count) all += glyph;
    }
    put("glyf", all);
    put("loca", places);
  }
};

double seconds_of(const auto& what) {
  const auto from = std::chrono::steady_clock::now();
  what();
  return std::chrono::duration<double>(std::chrono::steady_clock::now() - from).count();
}

} // namespace

ZEN_TEST("a picture goes out as a png and comes back") {
  Random r(4);
  for (const auto& [w, h] : {std::pair{1, 1}, {7, 3}, {200, 120}}) {
    Bitmap a(w, h);
    for (std::size_t i = 0; i < a.pixels.size(); ++i)
      a.pixels[i] = std::uint8_t(i % 400 < 300 ? (i / 40) * 7 : r.whole(0, 255));
    const std::string png = write_png(a);
    ZEN_CHECK(png_size(png) == std::pair(w, h));
    const auto b = read_png(png);
    ZEN_CHECK(b && b->pixels == a.pixels);
    for (int i = 0; i < 200; ++i) {
      std::string bad = png;
      bad[std::size_t(r.whole(0, int(bad.size()) - 1))] = char(r.whole(0, 255));
      (void)read_png(bad);
    }
  }
}

ZEN_TEST("the font measures and breaks lines") {
  const Font& f = *Font::basic();
  ZEN_CHECK(f.width("WWW", 20) > f.width("iii", 20));
  ZEN_CHECK_NEAR(f.width("abc", 40), 2 * f.width("abc", 20), 1e-9);
  const auto lines = f.lines("one two three\nfour", 20, f.width("one two", 20));
  ZEN_CHECK_SAME(lines.size(), std::size_t(3));
  ZEN_CHECK(lines[0] == "one two" && lines[1] == "three" && lines[2] == "four");
  ZEN_CHECK(f.lines("", 20).size() == 1);
  ZEN_CHECK(f.lines("abcdefgh", 20, f.width("abcd", 20)).size() >= 2);
  ZEN_CHECK_SAME(f.character_at("hello", 20, f.width("hel", 20) + 1), std::size_t(3));
}

ZEN_TEST("a glyph is drawn solid where it is solid") {
  const Glyph l = Font::basic()->draw('l', 100);
  ZEN_CHECK(l.height > 50 && l.width > 5);
  int solid = 0;
  for (const auto c : l.coverage) solid += c == 255;
  ZEN_CHECK(solid > 300);
  ZEN_CHECK(Font::basic()->draw(' ', 100).coverage.empty());
  ZEN_CHECK(!Font::from_bytes("not a font"));
}

ZEN_TEST("a font whose map of characters says it is larger than the file is refused") {
  Broken f;
  using B = Broken;
  // One map, of format 12, with more groups than there are bytes to hold them.
  f.put("cmap", B::number(0, 2) + B::number(1, 2) + B::number(3, 2) + B::number(10, 2) + B::number(12, 4) +
                    B::number(12, 2) + std::string(10, '\0') + B::number(0xFFFFFFFF, 4) + B::number(1, 4) +
                    B::number(2, 4) + B::number(3, 4));
  ZEN_CHECK(!Font::from_bytes(f.bytes));
}

ZEN_TEST("a letter whose contours do not follow one another is left out, and at once") {
  Broken f;
  std::string glyph = Broken::number(1000, 2) + std::string(8, '\0');
  for (int i = 0; i < 1000; ++i) glyph += Broken::number(i % 2 ? 40000 : 0, 2);
  glyph += std::string(2, '\0') + std::string(3, '\x37'); // no hinting, and three points that move
  for (int i = 0; i < 160; ++i) glyph += "\x39\xff"; // and thousands that stay where those ended
  f.every_glyph(glyph + "\x64\x64\x64\x64\x64\x64");
  const auto font = Font::from_bytes(f.bytes);
  ZEN_CHECK(font != nullptr);
  if (font) ZEN_CHECK(seconds_of([&] { ZEN_CHECK_SAME(font->draw('A', 20).width, 0); }) < 1);
}

ZEN_TEST("a letter made of itself, or of too many others, is left out, and at once") {
  for (const bool of_itself : {true, false}) {
    Broken f;
    const std::uint32_t parts = 16; // to the seventh power, were each followed all the way down
    std::string glyph = Broken::number(0xFFFF, 2) + std::string(8, '\0');
    for (std::uint32_t i = 0; i < parts; ++i)
      glyph += Broken::number(i + 1 < parts ? 0x22 : 0x02, 2) + Broken::number(36, 2) + std::string(2, '\0');
    f.every_glyph(glyph);
    if (!of_itself) { // six deep, and then a glyph that is not there
      const std::size_t at = f.table("glyf"), count = f.read(f.table("maxp") + 4, 2);
      for (std::uint32_t g = 0; g < count; ++g)
        for (std::uint32_t i = 0; i < parts; ++i)
          f.write(at + g * glyph.size() + 12 + i * 6, g < 5 ? g + 1 : 0xFFF0, 2);
      f.put("cmap", Broken::number(0, 2) + Broken::number(1, 2) + Broken::number(3, 2) + Broken::number(10, 2) +
                        Broken::number(12, 4) + Broken::number(12, 2) + std::string(10, '\0') + Broken::number(1, 4) +
                        Broken::number('A', 4) + Broken::number('A', 4) + Broken::number(0, 4));
    }
    const auto font = Font::from_bytes(f.bytes);
    ZEN_CHECK(font != nullptr);
    if (font) ZEN_CHECK(seconds_of([&] { ZEN_CHECK_SAME(font->draw('A', 20).width, 0); }) < 0.05);
  }
}

ZEN_TEST("a sign or an emoji Basic lacks comes from the machine's fonts, an emoji in colour") {
  const Font& f = *Font::basic();
  [[maybe_unused]] const char32_t star = 0x2605, check = 0x2714, smile = 0x1F600, joiner = 0x200D, choose = 0xFE0F;
  ZEN_CHECK(!f.has(star) && !f.has(smile) && f.has(U'a'));
  // Basic draws what it has as before: a letter is not in colour and has no pixels of its own.
  ZEN_CHECK(!f.coloured(U'a') && f.draw(U'a', 40).pixels.empty());
  // Marks that join or choose take no room and draw nothing.
  ZEN_CHECK(f.advance(joiner, 40) == 0 && f.advance(choose, 40) == 0);
  ZEN_CHECK(f.draw(joiner, 40).width == 0);
#ifdef _WIN32
  // A sign from Segoe UI Symbol: drawn in the text's colour, with room of its own.
  const Glyph s = f.draw(star, 40);
  ZEN_CHECK(s.width > 10 && s.pixels.empty() && !f.coloured(star));
  ZEN_CHECK(f.advance(star, 40) > 10);
  ZEN_CHECK(f.draw(check, 40).width > 5);
  // An emoji from Segoe UI Emoji, in colour: some of its pixels are not grey.
  ZEN_CHECK(f.coloured(smile));
  const Glyph e = f.draw(smile, 40);
  ZEN_CHECK(e.width > 20 && e.pixels.size() == std::size_t(e.width * e.height) * 4);
  int warm = 0;
  for (std::size_t i = 0; i + 3 < e.pixels.size(); i += 4) {
    if (e.pixels[i + 3] > 200 && e.pixels[i] > 200 && e.pixels[i + 2] < 120) ++warm; // yellow
  }
  ZEN_CHECK(warm > 100);
  // Words with one measure their parts: the emoji, joined or chosen, is as wide as alone.
  ZEN_CHECK(std::abs(f.width("a\U0001F600\uFE0F", 40) - f.width("a\U0001F600", 40)) < 1e-9);
  // U+FE0F after a sign asks for its emoji, in colour; U+FE0E after an emoji for its sign.
  const char32_t heart = 0x2764;
  ZEN_CHECK(!f.coloured(heart) && f.coloured(heart, 0xFE0F));
  ZEN_CHECK(!f.draw(heart, 40, 0, {255, 255, 255}, 0xFE0F).pixels.empty());
  ZEN_CHECK(f.width("\u2764\uFE0F", 40) == f.advance(heart, 40, 0xFE0F));
#endif
}

ZEN_TEST("what is drawn is written down, in order of layer") {
  Graphics g({100, 100}, nullptr);
  {
    const auto over = g.layer(2);
    g.fill_circle({50, 50}, 10, colors::red);
  }
  {
    const auto at = g.moved({10, 0});
    const auto big = g.scaled(2);
    const auto cut = g.clipped({0, 0, 5, 5});
    g.fill_rectangle({1, 1, 4, 4}, colors::blue, 1);
  }
  g.draw_text("hi", {50, 50}, 20, colors::white, Align::Center);
  const auto marks = read_ink(g.take_ink());
  ZEN_CHECK_SAME(marks.size(), std::size_t(3));
  ZEN_CHECK(marks[0].kind == Mark::Kind::Fill && marks[0].covers() == Rectangle(12, 2, 8, 8));
  ZEN_CHECK(marks[0].clip == Rectangle(10, 0, 10, 10));
  ZEN_CHECK(marks[1].text == "hi" && !marks[1].clip);
  ZEN_CHECK_NEAR(marks[1].box.center().x, 50, 1e-3);
  ZEN_CHECK(marks[2].kind == Mark::Kind::Oval && marks[2].color == colors::red);
}

ZEN_TEST("a placement undoes itself") {
  Graphics g({100, 100}, nullptr);
  const auto a = g.turned(0.7, {30, 20});
  const auto b = g.camera({5, 6}, 3);
  const Vector2 there = g.placement()({11, 12});
  const Vector2 back = g.placement().back(there);
  ZEN_CHECK_NEAR(back.x, 11, 1e-9);
  ZEN_CHECK_NEAR(back.y, 12, 1e-9);
}

ZEN_TEST("broken ink is read as far as it makes sense") {
  Graphics g({100, 100}, nullptr);
  for (int i = 0; i < 20; ++i) {
    g.fill_rectangle({double(i), 1, 4, 4}, colors::blue);
    g.draw_text("words", {1, 2}, 20, colors::red);
    g.fill_shape({{0, 0}, {5, 0}, {5, 5}}, colors::red);
  }
  const std::string ink = g.take_ink();
  ZEN_CHECK_SAME(read_ink(ink).size(), std::size_t(60));
  Random r(9);
  for (int i = 0; i < 3000; ++i) {
    std::string bad = ink;
    for (int k = 0; k < 4; ++k) bad[std::size_t(r.whole(0, int(bad.size()) - 1))] = char(r.whole(0, 255));
    (void)read_ink(bad);
  }
}

ZEN_TEST("a font of the machine's own is found by the name it calls itself, or by its kind") {
  if (Font::machine_names().empty()) return; // a machine with no fonts of its own to find
  ZEN_CHECK(!Font::on_machine("no font is called this").get());
  const auto mono = Font::on_machine("monospace");
  ZEN_CHECK(mono != nullptr);
  if (!mono) return;
  // Monospace: every letter as wide as every other.
  ZEN_CHECK(std::abs(mono->width("iiii", 20) - mono->width("WWWW", 20)) < 0.01);
  ZEN_CHECK(std::abs(Font::basic()->width("iiii", 20) - Font::basic()->width("WWWW", 20)) > 1);
  ZEN_CHECK(Font::on_machine("MONOSPACE") == mono);           // asked again: the same, kept
  const auto bold = Font::on_machine("monospace bold");
  ZEN_CHECK(bold != nullptr && bold != mono);                 // its bold face, a font of its own
#ifdef _WIN32
  ZEN_CHECK(Font::on_machine("Consolas") != nullptr);
  ZEN_CHECK(Font::on_machine("consolas bold") != nullptr && Font::on_machine("consolas bold") != Font::on_machine("Consolas"));
  const auto names = Font::machine_names();
  ZEN_CHECK(std::find(names.begin(), names.end(), std::string("Consolas")) != names.end());
#endif
  // Through the assets, as a Text's font is found; a name of no font is Basic, and said.
  Assets assets;
  ZEN_CHECK(assets.font("machine:monospace") == mono);
  ZEN_CHECK(assets.font("machine:no font is called this") == Font::basic());
  ZEN_CHECK(!assets.complaints().empty());
}
