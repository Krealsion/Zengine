#pragma once

#include <zengine/waker.hpp>

#include <atomic>
#include <cstdint>

namespace zen::detail {

/// What a waker rings, and the stage and the player hear: the stage by `rung`, the player, which
/// may be built apart from the game's code, by the event.
class Bell {
public:
  Bell();
  ~Bell();
  Bell(const Bell&) = delete;
  Bell& operator=(const Bell&) = delete;
  void ring() noexcept;
  /// Whether it was rung since the last time this was asked.
  bool rung() noexcept { return _rung.exchange(false); }
  /// An event of Windows', set until the player resets it; on Linux an eventfd, until the player reads it. 0 where
  /// there is none.
  std::int64_t handle() const { return _handle; }

private:
  std::atomic<bool> _rung = false;
  std::int64_t _handle = 0;
};

} // namespace zen::detail
