// A game that is built three times, as if someone were at work on it. The test swaps one for the
// next while it runs. Each is a little further on than the one before:
//   1  counts up
//   2  counts down, and keeps something new
//   3  also hears a message, which Loom will not swap in under the same weave

#include <zengine.hpp>

using namespace zen;

struct Ping {
  std::int64_t n = 0;
  ZEN_SHAPE(Ping, 1, ZEN_FIELDS(n));
};

class Counting : public GameState {
public:
  int steps = 0, count = 0;
  bool said = false;
  int version = 0; // remembered, so that the test can read which one has run
  ZEN_REMEMBER(version);
#if LIVE_VERSION == 1
  ZEN_KEEP(steps, count);
#else
  int more = 7;
  ZEN_KEEP(steps, count, more);
#endif

  void update(double) override {
    ++steps, version = LIVE_VERSION;
    count += LIVE_VERSION == 1 ? 1 : -1;
    if (!std::exchange(said, true)) log("version {} at step {}", LIVE_VERSION, steps);
    if (LIVE_VERSION == 3 && ++_here == 30) exit();
  }
  static Window window() { return {.title = "Live", .width = 200, .height = 100}; }

private:
  int _here = 0;
};

#if LIVE_VERSION == 3
ZEN_GAME(Counting, Hears<Ping>)
#else
ZEN_GAME(Counting)
#endif
