#pragma once

// Whether the files in a folder changed. They are looked at on a thread of their own, so that a folder with a hundred
// thousand of them holds up no game. That thread rests nineteen times as long as it looked: a large folder costs a
// twentieth of a core at most, and what changes in it is seen later.

#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <mutex>
#include <thread>

namespace zen {

class Watch {
public:
  /// The folder may come later, or never.
  explicit Watch(std::filesystem::path folder);
  ~Watch();
  Watch(const Watch&) = delete;
  Watch& operator=(const Watch&) = delete;

  /// Whether one of them came, went or was written since the last call that said so. A quarter of a second goes by
  /// between two looks, and what is new is said once two in a row found the same, so that no file is read while
  /// only half of it is saved.
  bool changed() { return _changed.exchange(false); }

private:
  void look_on();
  /// The names, the sizes and the times of all of them, in one number.
  std::uint64_t look() const;

  std::filesystem::path _folder;
  std::atomic<bool> _changed = false, _over = false;
  std::mutex _m;
  std::condition_variable _ends;
  std::thread _thread; ///< last, so that what it uses is made before it starts
};

} // namespace zen
