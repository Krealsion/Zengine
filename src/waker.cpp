#include "waker.hpp"

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#elif defined(__linux__)
#include <algorithm>
#include <sys/eventfd.h>
#include <unistd.h>
#endif

namespace zen {

namespace detail {

#if defined(_WIN32)
Bell::Bell() : _handle(std::int64_t(reinterpret_cast<std::intptr_t>(CreateEventW(nullptr, TRUE, FALSE, nullptr)))) {}
Bell::~Bell() {
  if (_handle) CloseHandle(reinterpret_cast<HANDLE>(std::intptr_t(_handle)));
}
void Bell::ring() noexcept {
  _rung = true; // before the event: who is woken by it finds this set
  if (_handle) SetEvent(reinterpret_cast<HANDLE>(std::intptr_t(_handle)));
}
#elif defined(__linux__)
Bell::Bell() : _handle(std::max(0, eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC))) {}
Bell::~Bell() {
  if (_handle) close(int(_handle));
}
void Bell::ring() noexcept {
  _rung = true; // before the event: who is woken by it finds this set
  if (_handle) (void)!eventfd_write(int(_handle), 1);
}
#else
Bell::Bell() = default;
Bell::~Bell() = default;
void Bell::ring() noexcept { _rung = true; }
#endif

} // namespace detail

void Waker::wake() const noexcept {
  if (_bell) _bell->ring();
}

} // namespace zen
