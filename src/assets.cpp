#include <zengine/assets.hpp>
#include <zengine/bitmap.hpp>
#include <zengine/words.hpp>

#include "files.hpp"

#include <algorithm>

#if !defined(__wasm__)
#include <fstream>
#include <iterator>
#endif
#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#elif !defined(__wasm__)
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>
#endif

namespace zen {

std::optional<std::string> detail::file_bytes([[maybe_unused]] const std::filesystem::path& path) {
#if !defined(__wasm__)
  if (std::ifstream in(path, std::ios::binary); in) return std::string(std::istreambuf_iterator<char>(in), {});
#endif
  return std::nullopt;
}

std::optional<std::string> detail::bytes_in([[maybe_unused]] const std::filesystem::path& real, [[maybe_unused]] std::string_view name,
                                            [[maybe_unused]] std::size_t most) {
  std::optional<std::string> out;
#if !defined(__wasm__)
  if (real.empty() || !inside(real, name)) return out;
  std::filesystem::path::string_type folder = real.native();
  if (folder.back() != std::filesystem::path::preferred_separator) folder += std::filesystem::path::preferred_separator;
  // Opened, and then asked where it is: between a look and a reading anything may have been put in its way.
  const std::filesystem::path file = real / path_of(name);
#endif
#if defined(_WIN32)
  const HANDLE h = CreateFileW(file.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
  if (h == INVALID_HANDLE_VALUE) return out;
  std::wstring at(32768, L'\0');
  at.resize(GetFinalPathNameByHandleW(h, at.data(), DWORD(at.size()), FILE_NAME_NORMALIZED | VOLUME_NAME_DOS));
  if (at.starts_with(L"\\\\?\\UNC\\")) at.replace(0, 8, L"\\\\"); // as std::filesystem::canonical has it
  else if (at.starts_with(L"\\\\?\\")) at.erase(0, 4);
  if (at.size() > folder.size() && CompareStringOrdinal(at.data(), int(folder.size()), folder.data(), int(folder.size()), TRUE) == CSTR_EQUAL) {
    out.emplace();
    char some[65536];
    for (DWORD n = 0; out->size() < most && ReadFile(h, some, DWORD(std::min(sizeof some, most - out->size())), &n, nullptr) && n > 0;) out->append(some, n);
  }
  CloseHandle(h);
#elif !defined(__wasm__)
  const int f = ::open(file.c_str(), O_RDONLY | O_CLOEXEC | O_NONBLOCK);
  if (f < 0) return out;
  std::string at(65536, '\0');
  const auto length = ::readlink(("/proc/self/fd/" + std::to_string(f)).c_str(), at.data(), at.size());
  at.resize(length > 0 ? std::size_t(length) : 0);
  struct stat what{};
  if (at.starts_with(folder) && ::fstat(f, &what) == 0 && S_ISREG(what.st_mode)) {
    out.emplace();
    char some[65536];
    for (ssize_t n = 0; out->size() < most && (n = ::read(f, some, std::min(sizeof some, most - out->size()))) > 0;) out->append(some, std::size_t(n));
  }
  ::close(f);
#endif
  return out;
}

std::filesystem::path detail::path_of(std::string_view name) {
  return std::u8string(name.begin(), name.end());
}

std::string detail::utf8(const std::filesystem::path& path) {
  std::filesystem::path::string_type name = path.native();
#ifdef _WIN32
  // Windows lets half of a character into a name. No text can say it, so it is read as U+FFFD.
  for (std::size_t i = 0; i < name.size(); ++i) {
    const auto high = [&](std::size_t at) { return at < name.size() && name[at] >= 0xD800 && name[at] < 0xDC00; };
    const auto low = [&](std::size_t at) { return at < name.size() && name[at] >= 0xDC00 && name[at] < 0xE000; };
    if (high(i) && low(i + 1)) ++i;
    else if (high(i) || low(i)) name[i] = 0xFFFD;
  }
#endif
  const std::u8string s = std::filesystem::path(name).u8string();
#ifdef _WIN32
  return {s.begin(), s.end()};
#else
  return whole_text(std::string_view(reinterpret_cast<const char*>(s.data()), s.size())); // Linux lets any bytes into one
#endif
}

bool detail::inside([[maybe_unused]] const std::filesystem::path& folder, [[maybe_unused]] std::string_view name) {
#if defined(__wasm__)
  return false; // there is no folder in there to ask about
#else
  // By its words first, so that no other place, and no other machine, is asked whether it is there. A colon names
  // a drive, or a second stream of a file.
  if (name.empty() || name.find(':') != std::string_view::npos) return false;
  const std::filesystem::path said = path_of(name);
  if (said.is_absolute() || said.has_root_path()) return false;
  std::filesystem::path at = folder;
  std::filesystem::file_type kind = std::filesystem::file_type::none;
  for (const std::filesystem::path& part : said) {
    if (part == ".." || part.empty()) return false;
    std::error_code bad;
    kind = std::filesystem::symlink_status(at /= part, bad).type();
    // A link is not followed to see where it leads.
    if (kind != std::filesystem::file_type::directory && kind != std::filesystem::file_type::regular) return false;
  }
  return kind == std::filesystem::file_type::regular;
#endif
}

std::string detail::no_picture(const std::string& name, bool there) {
  return there ? "The picture " + name + " could not be read: it has to be a whole .png, and not an interlaced one."
               : "There is no picture called " + name + ".";
}

std::optional<std::string> Assets::read(const std::string& name) const {
  if (name.empty() || detail::whole_text(name) != name) return std::nullopt; // no file is called what is no text
  if (_handed) {
    const auto at = _handed->find(name);
    return at == _handed->end() ? std::nullopt : std::optional(at->second);
  }
  if (_real) return detail::bytes_in(*_real, name);
  if (_inside && !detail::inside(_folder, name)) return std::nullopt;
  return detail::file_bytes(_folder / detail::path_of(name));
}

std::shared_ptr<const Font> Assets::font(const std::string& name) {
  if (name.empty()) return Font::basic();
  if (_inside && _fonts.size() >= 256 && !_fonts.contains(name)) return Font::basic(); // names cost it nothing, and us room
  auto [found, fresh] = _fonts.try_emplace(name);
  if (fresh) {
    // `machine:Consolas`, `machine:monospace bold`: one of the machine's own fonts (Font::on_machine).
    if (name.starts_with("machine:")) found->second = Font::on_machine(std::string_view(name).substr(8));
    else if (auto bytes = read(name)) found->second = Font::from_bytes(std::move(*bytes));
    if (!found->second) {
      _complaints.push_back("The font " + name + " could not be read, so Basic stands in for it.");
      found->second = Font::basic();
    }
  }
  return found->second;
}

Vector2 Assets::image_size(const std::string& name) {
  auto [found, fresh] = _images.try_emplace(name);
  if (fresh) {
    const auto bytes = read(name);
    const auto size = bytes ? png_size(*bytes) : std::nullopt;
    if (size) {
      found->second = Vector2(size->first, size->second);
    } else {
      _complaints.push_back(detail::no_picture(name, bytes.has_value()));
    }
  }
  return found->second;
}

void Assets::hand(std::shared_ptr<const std::map<std::string, std::string>> files) {
  _handed = std::move(files);
  forget();
  _complaints.clear(); // what was missed before they came is there now, or is missed again
}

void Assets::forget() {
  _fonts.clear();
  _images.clear();
}

std::vector<std::string> Assets::complaints() { return std::exchange(_complaints, {}); }

} // namespace zen
