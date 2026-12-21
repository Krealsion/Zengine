#pragma once

// A TrueType font, read by Zengine itself. The game measures words with it to lay a screen out,
// and the window draws the same glyphs, so both agree about where every letter ends. It needs no
// window, so a layout can be tested without one.
//
// A character the font has no glyph for is measured and drawn from the next font that has one:
// those a game adds (`add_fallback`), then the machine's own symbol and emoji fonts (on Windows,
// Segoe UI Symbol, Segoe UI Emoji and Segoe UI Historic, read the first time one is needed). An
// emoji font's colours (OpenType COLR and CPAL, its layers) come out as a picture in colour. Marks
// that only join or choose (U+200B to U+200F, U+2060 to U+2064, U+FE00 to U+FE0F, U+FEFF) take no
// room, but U+FE0F after a character asks for it as an emoji (from the emoji font first) and U+FE0E
// as a sign; with neither, pictures from U+1F000 on are emoji and the rest signs. There is no
// shaping: an emoji joined of others (ZWJ, skin tones, flags) shows as its parts.

#include <zengine/types.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace zen {

/// One glyph as a picture: how much of each pixel it covers, 0 to 255.
struct Glyph {
  int width = 0;
  int height = 0;
  int left = 0; ///< from the pen to the picture's left edge
  int top = 0;  ///< from the baseline up to the picture's top edge
  std::vector<std::uint8_t> coverage;
  /// A glyph with colours of its own (an emoji's layers): red, green, blue and alpha for each
  /// pixel, not premultiplied, drawn as they are; empty for a glyph drawn in the text's colour.
  std::vector<std::uint8_t> pixels;
};

class Font {
public:
  /// The font Zengine carries, Basic by Sorkin Type.
  static const std::shared_ptr<const Font>& basic();
  /// From a .ttf file's bytes. Null when they are not a font this can read.
  static std::shared_ptr<const Font> from_bytes(std::string bytes);
  /// A font of this machine's own, by the name it calls itself ("Consolas", "Consolas Bold",
  /// "Segoe UI Semibold"), or by a kind, "monospace", "serif" or "sans", with " bold", " italic"
  /// or " bold italic" after it if wanted: the first of that kind the machine has. Only the
  /// machine's font folders are looked in, and each font is read once and kept. Null when there is
  /// none. Fonts of TrueType outlines only (not CFF's .otf).
  static std::shared_ptr<const Font> on_machine(std::string_view name);
  /// The file of the font `on_machine` would give, by the same name; empty when there is none.
  static std::string machine_file(std::string_view name);
  /// Every name `on_machine` knows, in order.
  static std::vector<std::string> machine_names();
  /// A font asked for every character no font before it has, before the machine's own.
  static void add_fallback(std::shared_ptr<const Font> font);
  /// Whether this font itself has a glyph for the character (not counting those it falls back on).
  bool has(char32_t character) const { return glyph_of(character) != 0; }
  /// Whether the character is drawn in colours of its own (an emoji's), here or where it falls.
  bool coloured(char32_t character, char32_t next = 0) const;

  /// From the top of one line to the top of the next.
  double line_height(double size) const { return (_ascent + _descent) * size / _units; }
  /// From the top of a line down to the baseline its letters stand on.
  double ascent(double size) const { return _ascent * size / _units; }
  /// `next`, the character after it, when that is U+FE0F or U+FE0E, chooses emoji or sign.
  double advance(char32_t character, double size, char32_t next = 0) const;
  /// The character at `at` in UTF-8 words, and the one after it (0 at the end); `at` moves past
  /// the first. What every measure and the window step by, so they agree on emoji and signs.
  static std::pair<char32_t, char32_t> next_two(std::string_view text, std::size_t& at);
  /// How wide one line of text is.
  double width(std::string_view text, double size) const;
  /// The box the text fills, broken into lines no wider than `widest`.
  Vector2 measure(std::string_view text, double size, double widest = 1e9) const;
  /// The lines text is broken into: at each new line, and between words where one would be wider
  /// than `widest`. A word wider than that on its own is broken inside.
  std::vector<std::string_view> lines(std::string_view text, double size,
                                      double widest = 1e9) const;
  /// Which character of one line is at `x`: where in the text a click there would put a cursor.
  std::size_t character_at(std::string_view line, double size, double x) const;

  /// A glyph drawn `size` pixels tall, its pen `shift` of a pixel right of a whole one. A glyph in
  /// colours of its own fills `pixels`, its layers in the text's own colour given `ink`.
  Glyph draw(char32_t character, double size, double shift = 0, Color ink = {255, 255, 255},
             char32_t next = 0) const;

private:
  struct Point {
    double x, y;
    bool on;
  };
  using Contour = std::vector<Point>;

  bool open();
  /// The font that draws the character, and its glyph there: this one, a fallback, or none.
  const Font* holder(char32_t character, std::uint32_t& glyph, char32_t next = 0) const;
  Glyph draw_glyph(std::uint32_t glyph, double size, double shift, Color ink) const;
  /// The layers of a glyph in colour, as (glyph, palette entry); none for a plain glyph.
  std::vector<std::pair<std::uint32_t, std::uint32_t>> layers(std::uint32_t glyph) const;
  std::uint32_t glyph_of(char32_t character) const;
  /// How much of each pixel of `box` (its size and place) the outlines cover.
  static std::vector<std::uint8_t> cover(std::vector<Contour> contours, const Glyph& box);
  double glyph_advance(std::uint32_t glyph) const;
  /// What one drawn glyph may still come to, so that a broken file cannot ask for hours or for all
  /// the memory there is. A font counts a glyph's points in sixteen bits.
  struct Allowance {
    int parts = 1024;
    std::size_t points = 65535;
  };
  /// Add a glyph's contours to `out`. False when the file is broken there.
  bool outline(std::uint32_t glyph, double a, double b, double c, double d, double x, double y,
               std::vector<Contour>& out, int depth, Allowance& left) const;

  std::uint32_t u8(std::size_t at) const;
  std::uint32_t u16(std::size_t at) const;
  std::int32_t i16(std::size_t at) const;
  std::uint32_t u32(std::size_t at) const;

  std::string _bytes;
  std::size_t _glyf = 0, _loca = 0, _hmtx = 0, _cmap = 0, _colr = 0, _cpal = 0;
  std::uint32_t _glyphs = 0, _wide = 0;
  int _cmap_format = 0;
  bool _long_loca = false;
  double _units = 1000, _ascent = 800, _descent = 200;
  std::vector<double> _ascii; ///< advances of the first 128 characters, in font units
};

} // namespace zen
