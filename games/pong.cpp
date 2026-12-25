// Pong, whole: a menu, the game, a pause screen and an ending, each a state of its own.
//
// Run it, then change something here and save. The game takes in the new code where it stands.

#include <zengine.hpp>

using namespace zen;

namespace {

constexpr Color ink = Color::hex(0xf2efe6);
constexpr Color night = Color::hex(0x10131a);
constexpr Color left_color = Color::hex(0xff7a59);
constexpr Color right_color = Color::hex(0x4cc2ff);

struct Spark {
  Vector2 at, speed;
  double life = 1;
  Color color;
  ZEN_KEEP(at, speed, life, color);
};

} // namespace

class Menu : public GameState {
public:
  int best = 0;
  ZEN_REMEMBER(best);

  Menu();
  void draw(Graphics& g) override {
    g.clear(night);
    const double t = time();
    const auto light = g.glowing();
    const Vector2 a{width() * (0.5 + 0.36 * std::sin(t * 0.5)), height() * (0.5 + 0.3 * std::cos(t * 0.8))};
    const Vector2 b{width() * (0.5 + 0.38 * std::cos(t * 0.4)), height() * (0.5 + 0.33 * std::sin(t * 0.7))};
    g.fill_circle(a, 300, left_color.faded(0.20), left_color.faded(0));
    g.fill_circle(b, 320, right_color.faded(0.18), right_color.faded(0));
  }

  static Window window() { return {.title = "Pong", .width = 960, .height = 540}; }
};

class Pause : public GameState {
public:
  Pause();
};

class Over : public GameState {
public:
  std::string winner;
  int rally = 0;
  ZEN_KEEP(winner, rally);

  Over();
};

class Pong : public GameState {
public:
  bool alone = true;
  double paddle_speed = 520, paddle_height = 96;
  double serve_speed = 420, faster = 1.045; ///< each hit makes the ball this many times faster
  int to_win = 7;

  Vector2 ball, speed;
  double left = 270, right = 270; ///< the middles of the paddles
  int left_score = 0, right_score = 0;
  int rally = 0, longest = 0;
  double shake = 0;
  Timer serve{0.9};
  std::vector<Spark> sparks;
  std::vector<Vector2> trail;
  ZEN_KEEP(alone, paddle_speed, paddle_height, serve_speed, faster, to_win, ball, speed, left, right,
           left_score, right_score, rally, longest, shake, serve, sparks, trail);

  Pong() {
    auto& score = root.add<Layout>().horizontal().spacing(70).pin(Spot::Top, {0, 22});
    score.add<Text>(&left_score).text_size(64).color(left_color.faded(0.8));
    score.add<Text>(&right_score).text_size(64).color(right_color.faded(0.8));
    root.add<Text>("rally {}", &rally).text_size(18).faint().pin(Spot::Bottom, {0, -14}).shown_when([this] { return rally > 2; });
  }

  void start() override { begin(); }

  void begin() {
    left_score = right_score = longest = 0;
    put_ball(random.chance(0.5) ? 1 : -1);
  }

  void update(double dt) override {
    if (input.pressed(Key::Escape) || input.pressed(Key::P)) push<Pause>();

    const double left_way = input.axis(Key::W, Key::S) + (alone ? input.axis(Key::Up, Key::Down) : 0);
    left += std::clamp(left_way, -1.0, 1.0) * paddle_speed * dt;
    right += (alone ? think() : input.axis(Key::Up, Key::Down)) * paddle_speed * dt;
    const double half = paddle_height / 2;
    left = std::clamp(left, half, height() - half);
    right = std::clamp(right, half, height() - half);

    for (Spark& s : sparks) s.at += s.speed * dt, s.speed *= std::exp(-3 * dt), s.life -= dt * 1.8;
    std::erase_if(sparks, [](const Spark& s) { return s.life <= 0; });
    shake = approach(shake, 0, dt * 30);

    trail.push_back(ball);
    if (trail.size() > 14) trail.erase(trail.begin());

    serve.tick(dt);
    if (!serve.done()) return;
    ball += speed * dt;
    if ((ball.y < radius && speed.y < 0) || (ball.y > height() - radius && speed.y > 0)) {
      speed.y = -speed.y;
      burst(ink, 5);
      play(Tone{.from = 220, .seconds = 0.05, .volume = 0.6});
    }
    if (speed.x < 0 && reaches(30, left)) hit(left, 1, left_color);
    if (speed.x > 0 && reaches(width() - 30, right)) hit(right, -1, right_color);
    if (ball.x < -40) point(right_score, 1);
    if (ball.x > width() + 40) point(left_score, -1);
  }

  void draw(Graphics& g) override {
    g.clear(night);
    const auto shaken = g.moved(Vector2::from_angle(shake * 9) * shake);
    for (double y = 10; y < height(); y += 28) g.fill_rectangle({width() / 2 - 2, y, 4, 14}, ink.faded(0.12), 2);
    {
      const auto light = g.glowing();
      for (const Spark& s : sparks) g.fill_circle(s.at, 2 + 3 * s.life, s.color.faded(s.life * 0.8));
      for (std::size_t i = 0; i < trail.size(); ++i) {
        const double part = double(i) / double(trail.size());
        g.fill_circle(trail[i], radius * part, ink.faded(part * 0.18));
      }
      g.fill_circle(ball, 46, ink.faded(0.16), ink.faded(0));
    }
    paddle(g, 20, left, left_color);
    paddle(g, width() - 20, right, right_color);
    const double ready = ease::out(serve.progress());
    g.fill_circle(ball, radius * ready, ink);
    if (!serve.done()) g.draw_circle(ball, radius + 40 * (1 - ready), ink.faded(ready * 0.5), 2);
  }

private:
  static constexpr double radius = 9;

  void paddle(Graphics& g, double x, double y, Color c) const {
    const Rectangle box = Rectangle::around({x, y}, {14, paddle_height});
    g.fill_shadow(box, c.faded(0.35), 30, 7);
    g.fill_rectangle(box, c.lighter(0.25), c, 7);
  }

  bool reaches(double x, double paddle_y) const {
    return std::abs(ball.x - x) < radius + 4 + std::abs(speed.x) / 120 && std::abs(ball.y - paddle_y) < paddle_height / 2 + radius;
  }

  void hit(double paddle_y, int way, Color c) {
    // The further from the middle of the paddle, the steeper it goes.
    const double off = (ball.y - paddle_y) / (paddle_height / 2 + radius);
    speed = Vector2::from_angle(off * 0.95) * (speed.length() * faster);
    speed.x = std::abs(speed.x) * way;
    ball.x = way > 0 ? 30 + radius : width() - 30 - radius;
    longest = std::max(longest, ++rally);
    shake = 5;
    burst(c, 18);
    play(Tone{.from = 330 + 20.0 * rally, .to = 520 + 30.0 * rally, .seconds = 0.08});
  }

  void point(int& score, int way) {
    ++score;
    shake = 14;
    play(Tone{.from = 300, .to = 70, .seconds = 0.35, .wave = Tone::Wave::Saw});
    if (score >= to_win) {
      auto& over = push<Over>();
      over.winner = alone ? (left_score > right_score ? "You win" : "The machine wins") : left_score > right_score ? "Left wins" : "Right wins";
      over.rally = longest;
      if (auto* menu = below<Menu>()) menu->best = std::max(menu->best, longest);
    }
    put_ball(way);
  }

  void put_ball(int way) {
    ball = {width() / 2, random.between(height() * 0.3, height() * 0.7)};
    speed = Vector2::from_angle(random.between(-0.5, 0.5)) * serve_speed;
    speed.x *= way;
    rally = 0;
    trail.clear();
    serve.restart();
  }

  void burst(Color c, int many) {
    for (int i = 0; i < many; ++i) {
      const Vector2 way = random.direction(); // on a line of its own: values.md, "Luck"
      sparks.push_back({ball, way * random.between(40, 320), random.between(0.4, 1), c});
    }
  }

  /// Where the machine wants to go: to where the ball will be, when it comes its way, but never
  /// quite fast enough to be perfect.
  double think() const {
    double goal = height() / 2;
    if (speed.x > 0 && serve.done()) {
      const double there = ball.y + speed.y * ((width() - 30 - ball.x) / speed.x);
      const double span = height() - 2 * radius;
      double folded = std::fmod(std::abs(there - radius), span * 2); // off the walls on the way
      goal = radius + (folded > span ? span * 2 - folded : folded);
    }
    return std::clamp((goal - right) / 40, -0.72, 0.72);
  }
};

Menu::Menu() {
  auto& box = root.add<Layout>().spacing(12).align(Align::Center).pin(Spot::Middle).menu();
  box.add<Text>("PONG").text_size(110).color(ink);
  box.add<Button>("Against the machine").width(260).primary().on_click([this] { push<Pong>(); });
  box.add<Button>("Two players").width(260).on_click([this] { push<Pong>().alone = false; });
  box.add<Button>("Quit").width(260).on_click([this] { exit(); });
  box.add<Text>("Longest rally so far: {}", &best).faint().margin({0, 18, 0, 0}).shown_when([this] { return best > 0; });
  root.add<Text>("W and S, or the arrows. Escape pauses.").faint().text_size(15).pin(Spot::Bottom, {0, -18});
}

Pause::Pause() {
  see_through = rests = true;
  root.background(colors::black.faded(0.55));
  auto& box = root.add<Layout>().panel().padding(28).spacing(12).align(Align::Center).pin(Spot::Middle).menu();
  box.add<Text>("Paused").text_size(34).margin({0, 0, 0, 6});
  box.add<Button>("Go on").width(200).primary().key(Key::Escape).on_click([this] { pop(); });
  box.add<Button>("To the menu").width(200).on_click([this] { go_to<Menu>(); });
}

Over::Over() {
  see_through = rests = true;
  root.background(colors::black.faded(0.6));
  auto& box = root.add<Layout>().spacing(14).align(Align::Center).pin(Spot::Middle).menu();
  box.add<Text>(&winner).text_size(56).color(ink);
  box.add<Text>("The longest rally was {}.", &rally).faint();
  box.add<Button>("Again").width(220).primary().margin({0, 14, 0, 0}).on_click([this] {
    below<Pong>()->begin();
    pop();
  });
  box.add<Button>("To the menu").width(220).on_click([this] { go_to<Menu>(); });
}

ZEN_GAME(Menu)
