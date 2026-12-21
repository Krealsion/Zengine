// A weave in a library of its own. The game speaks with it by its role, "riddler", which
// CMakeLists.txt gives it. Change a riddle and save, and the next one asked is by the new code.

#include "riddle.hpp"

#include <zen/kernel/export.hpp>

/// What it keeps when its code is replaced.
struct Asked {
  std::int64_t times = 0;
  ZEN_SHAPE(Asked, 1, ZEN_FIELDS(times));
};

class Riddler
    : public loom::WeaveBase<Riddler, Asked, loom::Accept<NextRiddle>, loom::Emit<Riddle>> {
public:
  void on(const NextRiddle& asked, loom::Mail& mail) {
    static const Riddle riddles[] = {
        {1, "What has hands and cannot clap?", "clock"},
        {2, "What gets wetter the more it dries?", "towel"},
        {3, "What has a neck and no head?", "bottle"},
    };
    ++state_.times;
    mail.reply(riddles[std::size_t(asked.after) % std::size(riddles)]);
  }
};

ZEN_EXPORT_WEAVE(Riddler)
