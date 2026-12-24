// A settings screen. Each component shows a member of the state and changes it, and the screen is
// arranged by how wide the window is: drag the window narrower, and the summary goes below.
//
// The guide it goes with: docs/screens.md

#include <zengine.hpp>

using namespace zen;

class Settings : public GameState {
public:
  std::string name = "Ada";
  double volume = 0.8;
  int level = 1;
  bool light = false, hints = true;
  bool more = false;
  ZEN_REMEMBER(name, volume, level, light, hints);
  ZEN_KEEP(more);

  Settings() {
    // One below the other, scrolled when the window is short, and side by side where there is room.
    auto& page = root.add<ScrollView>().size(fill(), fill()).padding(24).spacing(20).within(
        {.from_width = 640}, {.arrangement = Arrangement::Row});

    auto& form = page.add<Layout>().panel().spacing(14).width(fill()).max_width(340);
    form.add<Text>("Settings").text_size(28);
    form.add<Text>("Name").faint();
    form.add<TextBox>(&name).name("name").hint("Who is playing?").at_most(12).width(fill());
    form.add<Text>([this] { return std::format("Sound, {:.0f}%", volume * 100); }).faint();
    form.add<Slider>(&volume, 0, 1).width(fill());
    form.add<Text>("How hard").faint();
    form.add<DropDown>(levels, &level).width(fill());
    form.add<CheckBox>("Light colours", &light);
    form.add<CheckBox>("Hints", &hints);

    auto& summary = page.add<Layout>().panel().spacing(12).width(fill());
    summary.add<Text>("{} plays on {}", &name, [this] { return levels.at(std::size_t(level)); });
    summary.add<Bar>(&volume).width(fill());
    summary.add<Text>("Hints look like this one.").faint().shown_when(&hints);
    auto& about = summary.add<Fold>("What each level means", &more).inside();
    about.add<Repeat>([this] { return int(levels.size()); }, [this](Layout& row, int i) {
      row.add<Text>([this, i] { return meaning(i); }).width(fill());
    }).spacing(4);

    summary.add<Button>("Done").primary()
        .enabled_when([this] { return !name.empty(); })
        .on_click([this] { exit(); });
  }

  // What was remembered is there once the constructor is over, so the theme is chosen here.
  void update(double) override { theme = light ? Theme::light() : Theme::dark(); }

  // Not scaled: a wider window has room for more, and draws nothing larger.
  static Window window() {
    return {.title = "Settings", .width = 800, .height = 480, .scaled = false};
  }

private:
  const Choices levels{"Easy", "Fair", "Hard"};

  std::string meaning(int i) const {
    return std::format("{}: {} of 5 lives", levels.at(std::size_t(i)), 5 - 2 * i);
  }
};

ZEN_GAME(Settings)
