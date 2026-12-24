#include "riddles.cpp"

#include <zengine/rehearsal.hpp>

namespace {

/// Stands in for the riddler, and writes down what it was asked.
struct Asked {
  std::int64_t after = -1;
  ZEN_SHAPE(Asked, 1, ZEN_FIELDS(after));
};
class StandIn
    : public loom::WeaveBase<StandIn, Asked, loom::Accept<NextRiddle>, loom::Emit<Riddle>> {
public:
  void on(const NextRiddle& asked, loom::Mail& mail) {
    state_.after = asked.after;
    mail.reply(Riddle{asked.after + 1, std::format("Riddle {}", asked.after + 1), "yes"});
  }
  std::int64_t last() const { return state_.after; }
};

using Game = Rehearsal<Riddles, Hears<Riddle>, Says<NextRiddle>>;

} // namespace

ZEN_TEST("a right word is counted, and the next riddle is asked for") {
  Game game;
  auto made = std::make_unique<StandIn>();
  const StandIn& riddler = *made;
  loom::Grant grant = loom::emit_default_grant(*made);
  game.bus().register_weave(std::move(made), std::move(grant), std::string("riddler"));

  game.click("Another");
  ZEN_CHECK_SAME(riddler.last(), 0);
  ZEN_CHECK(game.sees("Riddle 1"));

  game.press(Key::Tab); // to the text box, the first that can have the keyboard
  game.type("no");
  const Kept kept = *Kept::from_bytes(game.snapshot());
  const Kept* at = kept.at("states/0/ui/at"); // by its name, for new code with another box above
  ZEN_CHECK(at && at->as_text() && at->as_text()->ends_with(".#guess"));
  game.press(Key::Enter);
  ZEN_CHECK(game.sees("Solved: 0"));
  game.press(Key::Backspace);
  game.press(Key::Backspace);
  game.type("yes");
  game.press(Key::Enter);
  ZEN_CHECK(game.sees("Solved: 1"));
  ZEN_CHECK_SAME(riddler.last(), 1);
  ZEN_CHECK(game.sees("Riddle 2"));
}

ZEN_TEST("a message is enough to play it, with nobody there to ask") {
  Game game;
  game.hears(Riddle{7, "What is asked here?", "this"});
  ZEN_CHECK(game.sees("What is asked here?"));
  ZEN_CHECK_SAME(game.trouble(), "");
}
