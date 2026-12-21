#include "shelf.hpp"

#include <zengine/kept.hpp>

#include <format>
#include <fstream>
#include <iterator>

namespace zen {

namespace {
constexpr const char* remembered = "remembered.json";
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
  return out;
}
} // namespace

std::filesystem::path Shelf::file_of(const std::string& slot) const {
  return _folder / (slot.empty() ? std::string(remembered) : spelled(slot) + ending);
}

void Shelf::on(const msg::Save& m, loom::Mail& mail) {
  const auto kept = Kept::from_bytes(as_text(m.kept));
  if (!kept || _folder.empty()) return;
  std::error_code ignored;
  std::filesystem::create_directories(_folder, ignored);
  // Written beside the old one and put in its place whole, so that losing power in the middle
  // loses the new save and not both.
  const std::filesystem::path file = file_of(m.slot);
  std::filesystem::path beside = file;
  beside += ".new";
  bool written = false;
  {
    std::ofstream out(beside, std::ios::binary);
    out << kept->to_text();
    out.flush();
    written = bool(out);
  }
  std::error_code failed;
  if (written) std::filesystem::rename(beside, file, failed);
  if (!written || failed)
    mail.send_to_role(role::conductor, msg::Note{"The game could not be saved to " + file.string() + ".", true});
}

void Shelf::on(const msg::DropSave& m, loom::Mail&) {
  if (_folder.empty()) return;
  std::error_code ignored;
  std::filesystem::remove(file_of(m.slot), ignored);
}

std::vector<msg::Save> Shelf::all() const {
  std::vector<msg::Save> out;
  if (_folder.empty()) return out;
  std::error_code ignored;
  for (const auto& entry : std::filesystem::directory_iterator(_folder, ignored)) {
    const std::string name = entry.path().filename().string();
    const bool memory = name == remembered;
    if (!memory && !name.ends_with(ending)) continue;
    std::ifstream in(entry.path(), std::ios::binary);
    const std::string text(std::istreambuf_iterator<char>(in), {});
    const auto kept = Kept::from_text(text);
    if (!kept) continue;
    out.push_back({memory ? std::string{} : unspelled(name.substr(0, name.size() - std::string_view(ending).size())),
                   as_bytes(kept->to_bytes())});
  }
  return out;
}

} // namespace zen
