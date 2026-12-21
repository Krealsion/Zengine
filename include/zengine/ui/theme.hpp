#pragma once

// How components look when nobody has said otherwise. Every state has a `theme`; a state that
// another puts in place starts with that one's.

#include <zengine/keep.hpp>
#include <zengine/types.hpp>

#include <string>

namespace zen {

struct Theme {
  Color ground = Color::hex(0x14161c);   ///< behind everything
  Color panel = Color::hex(0x1e222b);    ///< a box that holds other things
  Color raised = Color::hex(0x2c323f);   ///< a button, a field
  Color line = Color::hex(0x3d4555);     ///< borders and dividers
  Color text = Color::hex(0xeceff5);     ///< words
  Color faint = Color::hex(0x98a1b3);    ///< words that matter less
  Color accent = Color::hex(0x5b8cff);   ///< what is chosen, filled or focused
  Color on_accent = Color::hex(0xffffff); ///< words on the accent
  Color danger = Color::hex(0xe5484d);
  double text_size = 18;
  double rounded = 8;
  /// A .ttf from the game's assets, or "machine:" and one of the machine's own fonts; empty for the
  /// one Zengine carries.
  std::string font;

  ZEN_KEEP(ground, panel, raised, line, text, faint, accent, on_accent, danger, text_size, rounded, font);
  bool operator==(const Theme&) const = default;

  static Theme dark() { return {}; }
  static Theme light() {
    Theme t;
    t.ground = Color::hex(0xf4f5f8);
    t.panel = Color::hex(0xffffff);
    t.raised = Color::hex(0xe8ebf1);
    t.line = Color::hex(0xcdd3de);
    t.text = Color::hex(0x1b2030);
    t.faint = Color::hex(0x5f687b);
    t.accent = Color::hex(0x2f66e0);
    return t;
  }
  /// The same theme around another colour.
  Theme with_accent(Color c) const {
    Theme t = *this;
    t.accent = c;
    t.on_accent = c.brightness() > 0.62 ? Color::hex(0x14161c) : colors::white;
    return t;
  }
};

} // namespace zen
