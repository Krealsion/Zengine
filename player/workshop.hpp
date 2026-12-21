#pragma once

// Watches a game's source while it runs, and has it built when it changes. What is built is
// picked up by the player, whoever built it: an IDE will do as well.

#include <SDL3/SDL.h>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace zen {

/// How a game in development is built, as CMake wrote it down beside the program.
struct Recipe {
  std::string name;                           ///< "pong"
  std::string cmake, build_folder, config;
  std::vector<std::string> targets;           ///< what to build
  std::vector<std::filesystem::path> sources; ///< the files that matter, and their neighbours
  std::filesystem::path assets;
  std::vector<std::string> weaves;            ///< "<library>|<role>" for each

  /// Read `<program>.zengine`, if it is there.
  static std::optional<Recipe> beside(const std::filesystem::path& program);
};

class Workshop {
public:
  explicit Workshop(Recipe recipe);
  ~Workshop();

  /// Look at the files and start a build when they changed. Call it often; it looks four times a
  /// second.
  void look();
  bool building() const { return _building; }
  /// A build ended since the last call: whether it went well, and if not, what was said.
  struct Outcome {
    bool ok = false;
    std::vector<std::string> errors;
    double seconds = 0;
  };
  std::optional<Outcome> finished();
  /// An asset changed since the last call.
  bool assets_changed() { return std::exchange(_assets_changed, false); }

private:
  using Stamps = std::map<std::filesystem::path, std::filesystem::file_time_type>;
  Stamps sources() const;
  Stamps assets() const;
  void build();

  Recipe _recipe;
  Stamps _sources, _assets;
  std::chrono::steady_clock::time_point _looked{};
  bool _assets_changed = false, _again = false;
  std::atomic<bool> _building = false;
  std::thread _worker;
  std::mutex _lock;
  std::optional<Outcome> _outcome;
};

} // namespace zen
