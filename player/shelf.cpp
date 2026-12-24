#include "shelf.hpp"

#include <zengine/assets.hpp>
#include <zengine/words.hpp>
#include <zengine/kept.hpp>

#include <format>
#include <fstream>
#include <iterator>

namespace zen {

using detail::utf8;

namespace {
constexpr const char* memory = "remembered.json"; // no save is called this: each has the ending
constexpr const char* ending = ".save.json";

// A slot is any words at all, and a file name is not: whatever a file name may not hold is
// written as its number between percent signs.
std::string spelled(const std::string& slot) {
  std::string out;
  for (const char c : slot) {
    const bool plain = std::isalnum(std::uint8_t(c)) || c == '-' || c == '_' || c == ' ';
    out += plain ? std::string(1, c) : std::format("%{:02x}", std::uint8_t(c));
  }
  return out;
}

std::string unspelled(const std::string& name) {
  std::string out;
  for (std::size_t i = 0; i < name.size(); ++i) {
    if (name[i] == '%' && i + 2 < name.size()) {
      out += char(std::strtol(name.substr(i + 1, 2).c_str(), nullptr, 16));
      i += 2;
    } else {
      out += name[i];
    }
  }
  return detail::whole_text(out); // a file somebody else put there may say anything
}

/// The bytes of what is kept in a file, or none when it is not whole.
loom::Bytes read(const std::filesystem::path& file) {
  std::ifstream in(file, std::ios::binary);
  const auto kept = Kept::from_text(std::string(std::istreambuf_iterator<char>(in), {}));
  return kept ? as_bytes(kept->to_bytes()) : loom::Bytes{};
}
} // namespace

std::string Shelf::write(const std::string& name, const loom::Bytes& bytes) {
  const auto kept = Kept::from_bytes(as_text(bytes));
  if (!kept || _folder.empty()) return {};
  std::error_code ignored;
  std::filesystem::create_directories(_folder, ignored);
  // Written beside the old one and put in its place whole, so that losing power in the middle
  // loses the new save and not both.
  const std::filesystem::path file = _folder / name;
  const std::string text = kept->to_text();
  if (_most > 0) {
    std::uintmax_t all = text.size() + 4096, n = 0; // a file costs room, also with little in it
    for (std::filesystem::directory_iterator it(_folder, ignored), end; !ignored && it != end; it.increment(ignored))
      if (std::error_code gone; it->path() != file) ++n, all += it->file_size(gone) + 4096;
    if (all > _most || n > 1000) {
      _refused = std::format("what it wanted kept was not: it may keep {} MB in all, in 1000 files at most", _most >> 20);
      return {};
    }
  }
  std::filesystem::path beside = file;
  beside += ".new";
  bool written = false;
  {
    std::ofstream out(beside, std::ios::binary);
    out << text;
    out.flush();
    written = bool(out);
  }
  std::error_code failed;
  if (written) std::filesystem::rename(beside, file, failed);
  return !written || failed ? "The game could not be saved to " + utf8(file) + "." : std::string{};
}

std::string Shelf::keep(const msg::Save& m) {
  return m.slot.empty() ? "A save without a name was not kept." : write(spelled(m.slot) + ending, m.kept);
}
std::string Shelf::keep(const msg::Remember& m) { return write(memory, m.kept); }

void Shelf::on(const msg::Save& m, loom::Mail& mail) {
  if (std::string why = keep(m); !why.empty()) mail.send_to_role(role::conductor, msg::Note{std::move(why), true});
}
void Shelf::on(const msg::Remember& m, loom::Mail& mail) {
  if (std::string why = keep(m); !why.empty()) mail.send_to_role(role::conductor, msg::Note{std::move(why), true});
}

void Shelf::on(const msg::DropSave& m, loom::Mail&) {
  if (_folder.empty() || m.slot.empty()) return;
  std::error_code ignored;
  std::filesystem::remove(_folder / (spelled(m.slot) + ending), ignored);
}

std::vector<msg::Save> Shelf::all() const {
  std::vector<msg::Save> out;
  if (_folder.empty()) return out;
  std::error_code ignored;
  for (const auto& entry : std::filesystem::directory_iterator(_folder, ignored)) {
    const std::string name = utf8(entry.path().filename());
    if (!name.ends_with(ending)) continue;
    std::string slot = unspelled(name.substr(0, name.size() - std::string_view(ending).size()));
    if (loom::Bytes kept = read(entry.path()); !kept.empty() && !slot.empty())
      out.push_back({std::move(slot), std::move(kept)});
  }
  return out;
}

loom::Bytes Shelf::remembered() const {
  return _folder.empty() ? loom::Bytes{} : read(_folder / memory);
}

} // namespace zen
