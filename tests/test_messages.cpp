// What each message has held, version by version. A program that was built with one form of a
// message hears nothing at all of another with the same name and version, and nobody is told. So a
// message that is sent never changes: what it is to hold from now on is its next version.

#include <zengine/messages.hpp>
#include <zengine/rehearsal.hpp>

#include <fstream>
#include <iterator>
#include <map>
#include <set>

using namespace zen;

namespace {

/// Every message there has been. A changed message gets a line of its own, beside the one it had.
constexpr const char* messages[] = {
    "zengine.AssetsChanged 1:",
    "zengine.Begin 1: assets text, seed int, saves [zengine.Save 1], being_made bool",
    "zengine.Begin 2: assets text, seed int, saves [zengine.Save 1], remembered bytes, "
        "being_made bool",
    "zengine.Change 1: path text, kept bytes",
    "zengine.Closing 1:",
    "zengine.Copy 1: words text",
    "zengine.Drive 1: what text, to int",
    "zengine.DropSave 1: slot text",
    "zengine.Held 1: kept bytes",
    "zengine.InputEvent 1: kind int, which int, x float, y float, text text",
    "zengine.Note 1: words text, trouble bool",
    "zengine.Picture 1: step int, ink bytes, cursor int, wants_words bool, rests bool",
    "zengine.PlaySound 1: file text, volume float, pitch float, side float, wave int, from "
        "float, to float, seconds float, loops bool, channel text",
    "zengine.Quit 1:",
    "zengine.Recall 1: kept bytes",
    "zengine.Remember 1: kept bytes",
    "zengine.Save 1: slot text, kept bytes",
    "zengine.ShowBoxes 1: on bool",
    "zengine.Step 1: number int, dt float, times int, width float, height float, events "
        "[zengine.InputEvent 1]",
    "zengine.StopSound 1: channel text",
    "zengine.Watched 1: now int, first int, last int, dt float, paused bool, boxes bool, "
        "update_ms float, draw_ms float, triangles int, held_bytes int, status text, trouble "
        "bool, notes [zengine.Note 1], kept bytes",
    "zengine.WindowWays 1: on_top bool, frameless bool, place text, hotkey text, hide bool",
    "zengine.WindowWish 1: title text, width int, height int, scaled bool, resizable bool, "
        "pixelated bool",
};

std::string type_of(const loom::TypeRef& t) {
  switch (t.kind) {
    case loom::Kind::Int: return "int";
    case loom::Kind::Float: return "float";
    case loom::Kind::Text: return "text";
    case loom::Kind::Bool: return "bool";
    case loom::Kind::Bytes: return "bytes";
    case loom::Kind::List: return "[" + type_of(*t.element) + "]";
    case loom::Kind::Message:
    case loom::Kind::Union: return t.message->name() + " " + std::to_string(t.message->version());
    default: return "any";
  }
}

std::string name_of(const loom::Schema& s) { return s.name() + " " + std::to_string(s.version()) + ":"; }

std::string line_of(const loom::Schema& s) {
  std::string out = name_of(s);
  for (const loom::Field& f : s.fields()) out += (&f == &s.fields().front() ? " " : ", ") + f.name + " " + type_of(f.type);
  return out;
}

template <class... Shapes> std::vector<std::string> lines_of() { return {line_of(*loom::schema_of<Shapes>())...}; }

} // namespace

ZEN_TEST("a message that has been sent never changes: what it holds from now on is its next version") {
  using namespace msg;
  const auto now = lines_of<Save, Remember, Begin, InputEvent, Step, Picture, WindowWish, WindowWays, Copy, PlaySound,
                            StopSound, DropSave, Note, Quit, Closing, Recall, Change, ShowBoxes, Watched, Drive,
                            AssetsChanged, Held>();
  const std::set<std::string> known(std::begin(messages), std::end(messages));
  for (const std::string& line : now) {
    const std::string name = line.substr(0, line.find(':') + 1);
    std::string was = "nothing by that name and version: add its line to this list";
    for (const std::string& k : known)
      if (k.starts_with(name)) was = k;
    ZEN_CHECK_SAME(line, was);
  }
  // Each message the header has is among them.
  std::ifstream in(MESSAGES, std::ios::binary);
  const std::string text(std::istreambuf_iterator<char>(in), {});
  std::size_t shapes = 0;
  for (std::size_t at = 0; (at = text.find("  ZENGINE_SHAPE(", at)) != std::string::npos; ++at) ++shapes;
  ZEN_CHECK_SAME(now.size(), shapes);
}
