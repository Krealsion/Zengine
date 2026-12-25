#pragma once

// The files a game brings with it, found by name in its assets folder: "ship.png",
// "fonts/Title.ttf". A game names them to Graphics, to an Image and to `play`, which look here; it
// needs no Assets of its own.

#include <zengine/font.hpp>

#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace zen {

namespace detail {
/// Names are UTF-8 everywhere in Zengine, whatever code page the machine has: a path from such a
/// name, and a path as one.
std::filesystem::path path_of(std::string_view name);
std::string utf8(const std::filesystem::path& path);
/// What is said of a picture that cannot be shown, whose file is there or is not.
std::string no_picture(const std::string& name, bool there);
/// The bytes of a file in this folder, `most` of them at most, or nothing when there is none. `real` is the folder as
/// std::filesystem::canonical has it. What a link leads to out of it is not read, nor what is in another that took its
/// place, however late: the file that was opened says where it is.
std::optional<std::string> bytes_in(const std::filesystem::path& real, std::string_view name, std::size_t most = std::string::npos);
} // namespace detail

class Assets {
public:
  Assets() = default;
  explicit Assets(std::filesystem::path folder) : _folder(std::move(folder)) {}

  /// The files themselves, by name, for a game that can read none: the folder is not looked in any more.
  void hand(std::shared_ptr<const std::map<std::string, std::string>> files);

  /// Read nothing but what is in the folder itself, whatever name is asked for, and look at no other place to find
  /// that out: for whoever shows what a game asks for that may not look at the rest of the machine.
  void stay_inside(bool yes) { _inside = yes, _real.reset(); }
  /// As that, and only while the folder is this one, as std::filesystem::canonical has it: whoever may write beside it can
  /// put a link in its place at any time. With an empty one nothing is read.
  void hold_to(std::filesystem::path real) { _inside = true, _real = std::move(real); }

  /// The file's bytes, or nothing when there is no such file.
  std::optional<std::string> read(const std::string& name) const;
  /// The font with that name, read once and kept. A name that begins `machine:` asks for one of
  /// the machine's own fonts, by the name it calls itself or by a kind ("machine:monospace"), as
  /// Font::on_machine finds it. The empty name gives the font Zengine carries. A font that cannot
  /// be read gives that one too, and a complaint.
  std::shared_ptr<const Font> font(const std::string& name);
  /// How big a .png is, in its own pixels, read once and kept. Zero, and a complaint, when it
  /// cannot be read.
  Vector2 image_size(const std::string& name);

  /// Forget the fonts and sizes kept, so that each is read again when it is next asked for.
  void forget();
  /// What could not be found or read since the last call, said once each.
  std::vector<std::string> complaints();

private:
  std::filesystem::path _folder;
  bool _inside = false;
  std::optional<std::filesystem::path> _real; ///< the one it is held to
  std::shared_ptr<const std::map<std::string, std::string>> _handed;
  std::map<std::string, std::shared_ptr<const Font>> _fonts;
  std::map<std::string, Vector2> _images;
  std::vector<std::string> _complaints;
};

} // namespace zen
