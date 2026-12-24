#include "settings.cpp"

#include <zengine/rehearsal.hpp>

ZEN_TEST("each component changes the member it was given, and the summary follows") {
  Rehearsal<Settings> game;
  ZEN_CHECK(game.sees("Ada plays on Fair"));

  game.click("Fair"); // the list opens
  game.click(Vector2{200, 0}); // and a click elsewhere closes it, choosing nothing
  ZEN_CHECK(game.sees("Ada plays on Fair"));
  game.change("level", 2);
  ZEN_CHECK(game.sees("Ada plays on Hard"));

  game.click("Light colours");
  game.step();
  ZEN_CHECK(game.state<Settings>()->light);

  ZEN_CHECK(game.sees("Hints look like this one."));
  game.click("Hints");
  ZEN_CHECK(!game.sees("Hints look like this one."));
}

ZEN_TEST("the levels are listed once their heading is opened") {
  Rehearsal<Settings> game;
  ZEN_CHECK(!game.sees("Hard: 1 of 5 lives"));
  game.click("What each level means");
  ZEN_CHECK(game.sees("Hard: 1 of 5 lives"));
}

ZEN_TEST("nobody is done without a name") {
  Rehearsal<Settings> game;
  game.change("name", "");
  game.click("Done");
  ZEN_CHECK(!game.over());
  ZEN_CHECK(game.sees("Who is playing?"));
  game.change("name", "Grace");
  game.click("Done");
  ZEN_CHECK(game.over());
}

ZEN_TEST("whoever types a name has the keyboard by the box's name, for new code with another box above") {
  Rehearsal<Settings> game;
  game.change("name", "");
  game.press(Key::Tab); // to the text box, the first that can have the keyboard
  game.type("Gra");
  const Kept kept = *Kept::from_bytes(game.snapshot());
  const Kept* at = kept.at("states/0/ui/at");
  ZEN_CHECK(at && at->as_text() && at->as_text()->ends_with(".#name"));
  game.reload();
  game.type("ce");
  ZEN_CHECK(game.sees("Grace plays on Fair"));
}
