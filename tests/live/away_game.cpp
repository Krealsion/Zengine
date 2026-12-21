// A game whose best score belongs to a state that is not on the stack when its code is replaced: a
// round is played and left, and the lobby waits for new code, then goes on for a while and ends.

#include <zengine.hpp>

using namespace zen;

class Round : public GameState {
public:
  int best = 0;
  ZEN_REMEMBER(best);
  void update(double) override { best = 100, pop(); }
};

class Lobby : public GameState {
public:
  int steps = 0, volume = 3;
  ZEN_KEEP(steps);
  ZEN_REMEMBER(volume);
  void start() override { push<Round>(); }
  void update(double) override {
    ++steps, ++_here;
    if (steps > _here && _here == 300) exit(); // made again, and noted since
  }

private:
  int _here = 0;
};

ZEN_GAME(Lobby)
