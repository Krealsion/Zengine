// A game that speaks with another weave. It asks for a riddle by the role "riddler" and hears one
// back; what answers it is in riddler.cpp, a library of its own.
//
// The guide it goes with: docs/making-a-game.md, "Speak with other weaves"

#include "riddle.hpp"

#include <zengine.hpp>

using namespace zen;

class Riddles : public GameState {
public:
  int number = 0, solved = 0;
  std::string words = "Nobody has asked anything yet.", answer, guess;
  ZEN_KEEP(number, solved, words, answer, guess);

  Riddles() {
    auto& page = root.add<Layout>().spacing(16).align(Align::Center).pin(Spot::Middle);
    page.add<Text>(&words).text_size(28);
    page.add<TextBox>(&guess).name("guess").hint("One word").on_enter([this] { check(); });
    page.add<Button>("Another").quiet().on_click([this] { ask(); });
    page.add<Text>("Solved: {}", &solved).faint();

    hear<Riddle>([this](const Riddle& r) {
      number = int(r.number), words = r.words, answer = r.answer;
      guess.clear();
      log("Riddle {} came", number);
    });
  }

  void start() override { ask(); }

  static Window window() { return {.title = "Riddles", .width = 800, .height = 400}; }

private:
  void ask() { tell("riddler", NextRiddle{number}); }
  void check() {
    if (answer.empty() || guess != answer) return;
    ++solved;
    ask();
  }
};

ZEN_GAME(Riddles, Hears<Riddle>, Says<NextRiddle>)
