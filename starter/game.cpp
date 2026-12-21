#include <zengine.hpp>

using namespace zen;

class MyGame : public GameState {
public:
  // What the game keeps. What is named in ZEN_KEEP is still there after the code has changed, when
  // the game is taken back in time, and in a save.
  Vector2 at{480, 300}, speed{0, 0};
  int bounces = 0;
  double gravity = 1400, push = 620;
  ZEN_KEEP(at, speed, bounces, gravity, push);

  // The screen.
  MyGame() {
    root.add<Text>("Bounces: {}", &bounces).text_size(32).pin(Spot::Top, {0, 24});
    root.add<Button>("Start over").pin(Spot::BottomRight, {-20, -20}).on_click([this] { go_to<MyGame>(); });
    root.add<Text>("Arrows or WASD to push the ball").faint().pin(Spot::Bottom, {0, -24});
  }

  // What happens in `dt` seconds.
  void update(double dt) override {
    speed += input.direction() * push * 3 * dt;
    speed.y += gravity * dt;
    at += speed * dt;
    const double floor = height() - 90;
    if (at.y > floor && speed.y > 0) {
      at.y = floor;
      speed.y = -std::max(push, speed.y * 0.85);
      ++bounces;
      play(Tone{.from = 200, .to = 420, .seconds = 0.08});
    }
    if ((at.x < 24 && speed.x < 0) || (at.x > width() - 24 && speed.x > 0)) speed.x = -speed.x;
  }

  // What it looks like. The components above are drawn over it.
  void draw(Graphics& g) override {
    g.fill_rectangle(screen(), Color::hex(0x24304a), Color::hex(0x10141f));
    g.fill_rectangle({0, height() - 66, width(), 66}, Color::hex(0x2c3a30));
    g.fill_circle(at, 24, colors::orange.lighter(0.3), colors::orange);
  }

  static Window window() { return {.title = "My game", .width = 960, .height = 600}; }
};

ZEN_GAME(MyGame)
