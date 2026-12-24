#include "handed.hpp"

#include <zengine/assets.hpp>

#include <algorithm>
#include <fstream>
#include <iterator>
#include <vector>

namespace zen {

msg::Files files_of(const std::filesystem::path& folder, std::size_t most, std::string* left_out) {
  namespace fs = std::filesystem;
  constexpr std::size_t of_a_picture = 64; // a .png says its size within its first 33 bytes
  msg::Files out;
  std::vector<fs::path> all;
  std::error_code bad;
  for (fs::recursive_directory_iterator it(folder, fs::directory_options::skip_permission_denied, bad), end; !bad && it != end; it.increment(bad))
    // What a link leads to is no file of the game's.
    if (std::error_code none; it->symlink_status(none).type() == fs::file_type::regular) all.push_back(it->path());
  std::ranges::sort(all); // which are left out is no matter of chance
  std::size_t taken = 0;
  for (const fs::path& path : all) {
    std::string name = detail::utf8(path.lexically_relative(folder));
    std::ranges::replace(name, '\\', '/');
    if (name.ends_with(".wav")) continue;
    std::error_code none;
    const std::size_t whole = std::size_t(fs::file_size(path, none)), size = name.ends_with(".png") ? std::min(whole, of_a_picture) : whole;
    if (none) continue;
    if (taken + size > most) {
      if (left_out) *left_out += (left_out->empty() ? "" : ", ") + name;
      continue;
    }
    std::ifstream in(path, std::ios::binary);
    loom::Bytes bytes(size);
    in.read(reinterpret_cast<char*>(bytes.data()), std::streamsize(size));
    if (std::size_t(in.gcount()) != size) continue;
    taken += size;
    out.files.push_back({std::move(name), std::move(bytes)});
  }
  return out;
}

} // namespace zen
