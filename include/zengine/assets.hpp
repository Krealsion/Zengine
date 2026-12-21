#pragma once

// The files a game brings with it, found by name in its assets folder: "ship.png",
// "fonts/Title.ttf". Each is read once and kept.

#include <zengine/font.hpp>

#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace zen {

class Assets {
public:
  Assets() = default;
  explicit Assets(std::filesystem::path folder) : _folder(std::move(folder)) {}

  /// The file's bytes, or nothing when there is no such file.
  std::optional<std::string> read(const std::string& name) const;
  /// The font with that name. A name that begins `machine:` is one of the machine's own fonts by
  /// the name it calls itself, or a kind ("machine:monospace"; Font::on_machine). The empty name is
  /// the font Zengine carries, and so, after a complaint, is one that cannot be read.
  std::shared_ptr<const Font> font(const std::string& name);
  /// How big a .png is, in its own pixels; zero when it cannot be read.
  Vector2 image_size(const std::string& name);

  /// Forget what was read, because files changed.
  void forget();
  /// What could not be found or read since the last call, said once each.
  std::vector<std::string> complaints();

private:
  std::filesystem::path _folder;
  std::map<std::string, std::shared_ptr<const Font>> _fonts;
  std::map<std::string, Vector2> _images;
  std::vector<std::string> _complaints;
};

} // namespace zen
