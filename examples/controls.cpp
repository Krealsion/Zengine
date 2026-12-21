// What the player does: a direction held, keys pressed, held, tapped twice and chosen anew, and
// the mouse aimed, clicked and its wheel turned.
//
// The guide it goes with: docs/input.md

#include <zengine.hpp>

using namespace zen;

struct Shot {
  Vector2 at, speed;
  ZEN_KEEP(at, speed);
};

class Controls : public GameState {
public:
  Vector2 at{400, 300}, dash{0, 0};
  double size = 20, charge = 0;
  int choosing = 0; // which action is waiting for its new key; 0 for none
  std::vector<Shot> shots;
  Key shield = Key::Space, burst = Key::E;
  ZEN_KEEP(at, dash, size, charge, choosing, shots);
  ZEN_REMEMBER(shield, burst);

  Controls() {
    auto& keys = root.add<Layout>().panel().spacing(8).pin(Spot::TopLeft, {16, 16});
    keys.add<Text>("Click one, then press its new key").faint().text_size(14);
    key_button(keys, 1, "Shield (hold)", shield);
    key_button(keys, 2, "Burst (hold, let go)", burst);
    root.add<Text>("WASD or arrows move, twice quickly to dash. The mouse shoots, its wheel sizes.")
        .faint().text_size(15).pin(Spot::Bottom, {0, -14});
  }

  void update(double dt) override {
    if (choosing) {
      Key pressed = Key::None;
      if (input.any_pressed(&pressed)) (choosing == 1 ? shield : burst) = pressed, choosing = 0;
      return; // the key that was chosen does nothing else this time
    }

    // Held: a direction from the arrows or WASD, never longer than 1.
    at += (input.direction() * 260 + dash) * dt;
    dash = approach(dash, {0, 0}, 3000 * dt);
    for (const Key key : ways)
      if (input.double_tapped(key)) dash = input.direction() * 900;

    // Held, and let go: how long says how strong.
    charge = input.held(burst) ? std::min(1.0, input.held_for(burst)) : 0;
    if (input.released(burst)) {
      const int many = 4 + int(16 * std::min(1.0, input.held_for(burst)));
      for (int i = 0; i < many; ++i)
        shots.push_back({at, Vector2::from_angle(2 * pi * i / many) * 420});
    }

    // The mouse. A click on one of the buttons above does not come here.
    if (input.clicked()) shots.push_back({at, (input.mouse() - at).normalized() * 700});
    size = std::clamp(size + input.wheel().y * 3, 8.0, 60.0);

    for (Shot& s : shots) s.at += s.speed * dt;
    std::erase_if(shots, [this](const Shot& s) { return !screen().contains(s.at); });
    at = {std::clamp(at.x, 0.0, width()), std::clamp(at.y, 0.0, height())};
  }

  void draw(Graphics& g) override {
    if (input.mouse_over()) g.draw_line(at, input.mouse(), colors::white.faded(0.12), 2);
    for (const Shot& s : shots) g.fill_circle(s.at, 5, colors::yellow);
    if (shielded()) g.draw_circle(at, size + 10, colors::teal, 4);
    g.fill_circle(at, size, colors::orange.mixed(colors::white, charge));
  }

  bool shielded() const { return input.held(shield); }

  static Window window() { return {.title = "Controls", .width = 800, .height = 600}; }

private:
  static constexpr Key ways[] = {Key::W,  Key::A,    Key::S,    Key::D,
                                 Key::Up, Key::Left, Key::Down, Key::Right};

  void key_button(Layout& in, int action, std::string what, Key& key) {
    in.add<Button>([this, action, what, &key] {
      return choosing == action ? what + ": press a key" : what + ": " + name_of(key);
    }).width(fill()).chosen_when([this, action] { return choosing == action; })
        .on_click([this, action] { choosing = action; });
  }
};

ZEN_GAME(Controls)
