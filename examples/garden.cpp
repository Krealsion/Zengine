// What a game keeps. Click to plant; save, plant more, and go back to the save. Change this file
// while it runs, and the garden is still there. Close the window and open it: the most plants
// there ever were is remembered.
//
// The guide it goes with: docs/keeping-state.md

#include <zengine.hpp>

using namespace zen;

enum class Kind { Daisy, Poppy, Bluebell };

struct Plant {
  Vector2 at;
  Kind kind = Kind::Daisy;
  double age = 0; ///< seconds
  double sway = 0; ///< worked out again every frame, so it is not kept
  ZEN_KEEP(at, kind, age);
};

class Garden : public GameState {
public:
  std::vector<Plant> plants;
  std::map<Kind, int> planted;
  Timer seed{4};
  int most = 0;
  ZEN_KEEP(plants, planted, seed);
  ZEN_REMEMBER(most);

  Garden() {
    auto& bar = root.add<Layout>().horizontal().spacing(12).align(Align::Center)
                    .pin(Spot::TopLeft, {16, 16});
    bar.add<Button>("Save").on_click([this] { save_game(); });
    bar.add<Button>("Load").enabled_when([this] { return has_save(); })
        .on_click([this] { load_game(); });
    bar.add<Text>([this] { return std::format("{} plants, at most {}", plants.size(), most); })
        .color(Color::hex(0x1b2030));
  }

  // Once in a game: not when its code changes, and not when a save is loaded.
  void start() override { plant({width() / 2, height() - 80}); }

  void update(double dt) override {
    if (input.clicked()) plant(input.mouse());
    if (seed.every(dt)) plant(random.inside({40, 200, width() - 80, height() - 240}));
    for (Plant& p : plants) p.age += dt, p.sway = std::sin(time() * 2 + p.at.x) * 4;
    most = std::max(most, int(plants.size()));
  }

  void draw(Graphics& g) override {
    g.fill_rectangle(screen(), Color::hex(0x9fd3e8), Color::hex(0x4f8a4c));
    for (const Plant& p : plants) {
      const double grown = ease::out(std::min(1.0, p.age / 3));
      const Vector2 head = p.at + Vector2{p.sway, -70 * grown};
      g.draw_line(p.at, head, colors::green.darker(0.3), 4);
      for (int i = 0; i < 6; ++i) {
        const Vector2 petal = head + Vector2::from_angle(i * pi / 3) * 9 * grown;
        g.fill_circle(petal, 7 * grown, color_of(p.kind));
      }
      g.fill_circle(head, 6 * grown, colors::yellow);
    }
  }

  static Window window() { return {.title = "Garden", .width = 800, .height = 600}; }

private:
  void plant(Vector2 at) {
    const auto kind = Kind(random.whole(0, 2));
    plants.push_back({.at = at, .kind = kind});
    ++planted[kind];
  }

  static Color color_of(Kind kind) {
    return kind == Kind::Daisy ? colors::white : kind == Kind::Poppy ? colors::red : colors::blue;
  }
};

ZEN_GAME(Garden)
