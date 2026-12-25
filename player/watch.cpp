#include "watch.hpp"

#include <algorithm>
#include <string_view>
#include <system_error>
#include <utility>

namespace zen {

namespace fs = std::filesystem;

namespace {
constexpr std::chrono::milliseconds pause{250};
constexpr int most_looks = 8; // at files that are written to all the time, which would never stand still

std::uint64_t mixed(std::uint64_t v) {
  v = (v ^ (v >> 30)) * 0xbf58476d1ce4e5b9ull;
  v = (v ^ (v >> 27)) * 0x94d049bb133111ebull;
  return v ^ (v >> 31);
}
} // namespace

Watch::Watch(fs::path folder) : _folder(std::move(folder)), _thread([this] { look_on(); }) {}

Watch::~Watch() {
  {
    const std::lock_guard lock(_m);
    _over = true;
  }
  _ends.notify_all();
  _thread.join();
}

std::uint64_t Watch::look() const {
  std::uint64_t all = 0;
  std::error_code bad;
  for (fs::recursive_directory_iterator it(_folder, fs::directory_options::skip_permission_denied, bad), end;
       !bad && it != end && !_over; it.increment(bad)) {
    std::error_code gone;
    if (!it->is_regular_file(gone)) continue;
    const std::uint64_t name = std::hash<std::basic_string_view<fs::path::value_type>>{}(it->path().native());
    const auto time = std::uint64_t(it->last_write_time(gone).time_since_epoch().count());
    // Added up, as nothing says in what order they come.
    all += mixed(mixed(mixed(name) + time) + it->file_size(gone));
  }
  return all;
}

void Watch::look_on() {
  using clock = std::chrono::steady_clock;
  std::uint64_t known = 0, before = 0;
  int looks = 0; // in a row that found something else than is known
  for (bool first = true; !_over; first = false) {
    const auto from = clock::now();
    const std::uint64_t now = look();
    const auto took = clock::now() - from;
    if (_over) return;
    if (first) {
      known = now;
      _changed = took > pause; // one that is read meanwhile may have been written to before it was looked at
    } else if (now == known) {
      looks = 0;
    } else if (now == before || ++looks == most_looks) {
      known = now, looks = 0;
      _changed = true;
    }
    before = now;
    std::unique_lock lock(_m);
    _ends.wait_for(lock, std::max<clock::duration>(pause, 19 * took), [this] { return _over.load(); });
  }
}

} // namespace zen
