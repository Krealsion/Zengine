// The machine's own fonts, found by the names they call themselves: each font file in the machine's
// font folders is opened once, only far enough to read its table of names, and the names kept. A
// font is read whole only when it is asked for, and kept after.

#include <zengine/font.hpp>

#if defined(__wasm__)
// In Loom's box there is no machine to look at: whoever asks for one of its fonts is told that there is none.
namespace zen {
std::shared_ptr<const Font> Font::on_machine(std::string_view) { return nullptr; }
std::string Font::machine_file(std::string_view) { return {}; }
std::vector<std::string> Font::machine_names() { return {}; }
} // namespace zen
#else

#include "files.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace zen {

namespace {

namespace fs = std::filesystem;

struct MachineFont {
  std::string full, family, style; ///< as it says them: "Consolas Bold", "Consolas", "Bold"
  fs::path path;
};

struct Machine {
  std::mutex lock;
  bool looked = false;
  std::vector<MachineFont> fonts;
  std::map<fs::path, std::shared_ptr<const Font>> read;
};

Machine& machine() {
  static Machine m;
  return m;
}

std::string env(const char* name) {
#ifdef _WIN32
  char* value = nullptr;
  std::size_t length = 0;
  std::string out = (_dupenv_s(&value, &length, name) == 0 && value) ? value : "";
  std::free(value);
  return out;
#else
  const char* value = std::getenv(name);
  return value ? value : "";
#endif
}

std::vector<fs::path> folders() {
  std::vector<fs::path> out;
#ifdef _WIN32
  const std::string windows = env("WINDIR");
  out.push_back(fs::path(windows.empty() ? "C:\\Windows" : windows) / "Fonts");
  if (const std::string local = env("LOCALAPPDATA"); !local.empty())
    out.push_back(fs::path(local) / "Microsoft" / "Windows" / "Fonts"); // fonts put in for one person
#elif defined(__APPLE__)
  out = {"/System/Library/Fonts", "/Library/Fonts"};
  if (const std::string home = env("HOME"); !home.empty()) out.push_back(fs::path(home) / "Library" / "Fonts");
#else
  out = {"/usr/share/fonts", "/usr/local/share/fonts"};
  if (const std::string home = env("HOME"); !home.empty()) {
    out.push_back(fs::path(home) / ".fonts");
    out.push_back(fs::path(home) / ".local" / "share" / "fonts");
  }
#endif
  return out;
}

std::string lower(std::string_view s) {
  std::string out;
  bool space = false;
  for (const char c : s) {
    if (std::isspace(static_cast<unsigned char>(c)) || c == '-' || c == '_') {
      space = !out.empty();
      continue;
    }
    if (space) out += ' ', space = false;
    out += char(std::tolower(static_cast<unsigned char>(c)));
  }
  return out;
}

void put_utf8(std::string& out, char32_t c) {
  if (c < 0x80) out += char(c);
  else if (c < 0x800) out += char(0xC0 | (c >> 6)), out += char(0x80 | (c & 0x3F));
  else if (c < 0x10000) out += char(0xE0 | (c >> 12)), out += char(0x80 | ((c >> 6) & 0x3F)), out += char(0x80 | (c & 0x3F));
  else
    out += char(0xF0 | (c >> 18)), out += char(0x80 | ((c >> 12) & 0x3F)), out += char(0x80 | ((c >> 6) & 0x3F)),
        out += char(0x80 | (c & 0x3F));
}

/// The names a font file calls itself, read from its `name` table alone. Only fonts of outlines
/// Zengine reads (TrueType's, not CFF's) are taken.
std::optional<MachineFont> names_of(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  if (!in) return std::nullopt;
  const auto bytes = [&](std::size_t at, std::size_t n) {
    std::string b(n, '\0');
    in.clear();
    in.seekg(std::streamoff(at));
    in.read(b.data(), std::streamsize(n));
    return in.gcount() == std::streamsize(n) ? b : std::string();
  };
  const auto u16 = [](const std::string& b, std::size_t at) {
    return std::uint32_t(static_cast<unsigned char>(b[at])) << 8 | static_cast<unsigned char>(b[at + 1]);
  };
  const auto u32 = [&](const std::string& b, std::size_t at) { return u16(b, at) << 16 | u16(b, at + 2); };
  const std::string head = bytes(0, 12);
  if (head.empty() || (u32(head, 0) != 0x00010000 && u32(head, 0) != 0x74727565)) return std::nullopt;
  const std::uint32_t tables = u16(head, 4);
  const std::string dir = bytes(12, std::size_t(tables) * 16);
  if (dir.empty()) return std::nullopt;
  std::uint32_t at = 0, length = 0;
  for (std::uint32_t i = 0; i < tables; ++i)
    if (dir.compare(i * 16, 4, "name") == 0) at = u32(dir, i * 16 + 8), length = u32(dir, i * 16 + 12);
  if (!at || length < 6 || length > (1u << 20)) return std::nullopt;
  const std::string name = bytes(at, length);
  if (name.empty()) return std::nullopt;
  const std::uint32_t count = u16(name, 2), strings = u16(name, 4);
  // Of each name: Windows's in US English first, then Windows's in any language, then the Mac's.
  std::map<std::uint32_t, std::pair<int, std::string>> found;
  for (std::uint32_t i = 0; i < count && 6 + i * 12 + 12 <= name.size(); ++i) {
    const std::size_t r = 6 + std::size_t(i) * 12;
    const std::uint32_t platform = u16(name, r), language = u16(name, r + 4), id = u16(name, r + 6);
    const std::uint32_t n = u16(name, r + 8), off = strings + u16(name, r + 10);
    if ((id != 1 && id != 2 && id != 4 && id != 16 && id != 17) || off + n > name.size()) continue;
    const int rank = platform == 3 ? (language == 0x409 ? 3 : 2) : platform == 1 && language == 0 ? 1 : 0;
    if (!rank || (found.count(id) && found[id].first >= rank)) continue;
    std::string words;
    if (platform == 3) {
      for (std::size_t k = 0; k + 1 < n; k += 2) {
        char32_t c = u16(name, off + k);
        if (c >= 0xD800 && c < 0xDC00 && k + 3 < n) c = 0x10000 + ((c - 0xD800) << 10) + (u16(name, off + k + 2) - 0xDC00), k += 2;
        put_utf8(words, c);
      }
    } else {
      words = name.substr(off, n);
    }
    found[id] = {rank, words};
  }
  const auto said = [&](std::uint32_t id) { return found.count(id) ? found[id].second : std::string(); };
  MachineFont f;
  f.family = said(16).empty() ? said(1) : said(16);
  f.style = said(17).empty() ? said(2) : said(17);
  f.full = said(4).empty() ? f.family + " " + f.style : said(4);
  f.path = path;
  if (f.family.empty()) return std::nullopt;
  return f;
}

void look(Machine& m) {
  if (m.looked) return;
  m.looked = true;
  for (const fs::path& folder : folders()) {
    std::error_code e;
    for (fs::recursive_directory_iterator it(folder, fs::directory_options::skip_permission_denied, e), end; !e && it != end;
         it.increment(e)) {
      if (!it->is_regular_file(e)) continue;
      const std::string ext = lower(it->path().extension().string());
      if (ext != ".ttf" && ext != ".otf") continue;
      if (auto f = names_of(it->path())) m.fonts.push_back(std::move(*f));
    }
  }
  std::stable_sort(m.fonts.begin(), m.fonts.end(), [](const MachineFont& a, const MachineFont& b) { return lower(a.full) < lower(b.full); });
}

const MachineFont* named(const Machine& m, std::string_view asked) {
  const std::string want = lower(asked);
  for (const MachineFont& f : m.fonts)
    if (lower(f.full) == want || lower(f.family + " " + f.style) == want) return &f;
  // A family by itself is its plain face.
  for (const MachineFont& f : m.fonts)
    if (lower(f.family) == want && (lower(f.style) == "regular" || lower(f.style) == "normal" || lower(f.style) == "roman"))
      return &f;
  for (const MachineFont& f : m.fonts)
    if (lower(f.family) == want) return &f;
  return nullptr;
}

/// The file of the first face asked for (a name, or a kind's faces in order) this machine has.
const MachineFont* chosen(const Machine& m, std::string_view name) {
  // A kind, and the faces of it to look for in order: the first this machine has.
  static const std::map<std::string, std::vector<std::string>> kinds{
      {"monospace", {"Cascadia Mono", "Consolas", "Courier New", "Menlo", "Monaco", "DejaVu Sans Mono", "Liberation Mono",
                     "Noto Sans Mono", "Ubuntu Sans Mono", "Ubuntu Mono", "Adwaita Mono", "Source Code Pro"}},
      {"serif", {"Georgia", "Times New Roman", "Cambria", "DejaVu Serif", "Liberation Serif", "Noto Serif", "Times"}},
      {"sans", {"Segoe UI", "Arial", "Helvetica Neue", "Helvetica", "DejaVu Sans", "Liberation Sans", "Noto Sans"}},
  };
  std::string asked = lower(name);
  std::string style;
  for (const char* s : {" bold italic", " italic", " bold"}) {
    if (asked.size() > std::strlen(s) && asked.ends_with(s)) {
      style = s + 1;
      asked.resize(asked.size() - std::strlen(s));
      break;
    }
  }
  if (asked == "sans serif" || asked == "sans-serif") asked = "sans";
  std::vector<std::string> tries;
  if (const auto kind = kinds.find(asked); kind != kinds.end()) {
    for (const std::string& family : kind->second) tries.push_back(style.empty() ? family : family + " " + style);
  } else {
    tries.push_back(std::string(name));
  }
  for (const std::string& t : tries) {
    const MachineFont* f = named(m, t);
    // A face asked by its style is that face: a family's plain one does not stand in for its bold.
    if (!f || (!style.empty() && lower(f->full) != lower(t) && lower(f->family + " " + f->style) != lower(t))) continue;
    return f;
  }
  return nullptr;
}

} // namespace

std::shared_ptr<const Font> Font::on_machine(std::string_view name) {
  Machine& m = machine();
  const std::lock_guard<std::mutex> hold(m.lock);
  look(m);
  const MachineFont* f = chosen(m, name);
  if (!f) return nullptr;
  auto& kept = m.read[f->path];
  if (!kept) {
    if (auto bytes = detail::file_bytes(f->path)) kept = Font::from_bytes(std::move(*bytes));
  }
  return kept;
}

std::string Font::machine_file(std::string_view name) {
  Machine& m = machine();
  const std::lock_guard<std::mutex> hold(m.lock);
  look(m);
  const MachineFont* f = chosen(m, name);
  return f ? f->path.string() : std::string();
}

std::vector<std::string> Font::machine_names() {
  Machine& m = machine();
  const std::lock_guard<std::mutex> hold(m.lock);
  look(m);
  std::vector<std::string> out;
  for (const MachineFont& f : m.fonts)
    if (out.empty() || out.back() != f.full) out.push_back(f.full);
  return out;
}

} // namespace zen

#endif
