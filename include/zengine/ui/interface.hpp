#pragma once

// What ties one state's components together: which the mouse is on, which has the keyboard, and
// when each is laid out and drawn. Every state has one of its own, and a game does not call it: it
// adds to the state's `root`. A component of your own reaches it through `ui()`.

#include <zengine/ui/components.hpp>

#include <map>

namespace zen {

class Interface {
public:
  Interface(Theme* theme, Assets* assets) : _theme(theme), _assets(assets) {
    _root.attach(this);
    _over.stacked();
    _over.attach(this);
  }

  Layout& root() { return _root; }

  /// Give the components what the player did. `raw` is all of it; what they use is taken out of
  /// `left`, which is what the game sees.
  void handle(const Input& raw, Input& left);
  /// Move on, read every live value again, and put everything in its place.
  void lay_out(Vector2 size, double dt);
  void draw(Graphics& g);
  /// Another state is over this one, and has the mouse now: it rests on nothing here and holds
  /// nothing, also when this state is on top again.
  void let_go_of_mouse();
  /// The edges of every component, and what the one under the mouse is.
  void draw_boxes(Graphics& g) const;

  Component* focused() const { return _focused; }
  bool focus_shown() const { return _focused && _by_keys; }
  void focus(Component* c, bool by_keys = false);
  Component* held() const { return _held; }
  Cursor cursor() const { return _cursor; }
  bool wants_words() const;
  const Theme& theme() const { return *_theme; }
  Assets* assets() const { return _assets; }
  Vector2 size() const { return _size; }
  Vector2 mouse() const { return _mouse; }

  /// Words for the clipboard, put there by a text box.
  void copy(std::string words) { _copied = std::move(words); }
  std::optional<std::string> take_copied() { return std::exchange(_copied, std::nullopt); }

  /// What the component under the mouse is, following popups, clips and what covers what. With
  /// `telling`, one that has a tooltip counts too, though it covers nothing.
  Component* at(Vector2 where, bool telling = false) const;
  /// Click it, as if the mouse had.
  void click(Component& c);

  /// A context menu of `items` at `at`, over everything, in place of one already open.
  void open_menu(std::vector<MenuItem> items, Vector2 at);
  void close_menu();
  /// The menu open now, or null.
  Layout* open_menu_now() const { return _open_menu; }
  /// The hover card shown now, or null.
  Layout* card_now() const { return _card; }

  /// The part of the window in which `c` can be seen: what the scrolls around it leave, or all of it.
  Rectangle seen_in(const Component& c) const;

  /// Put where everything is scrolled to, who has the keyboard and the like into a Kept or back.
  /// False when something of it found no part to go to: a row that is built only once its list is
  /// scrolled to it is there after the next layout.
  bool keep(Keeper& k);

  /// Hold a component that was taken out until nothing can still be in the middle of using it.
  void bury(std::unique_ptr<Component> c);
  /// A component is going: let go of it everywhere.
  void forget(Component* c);

private:
  Component* hit(Component& c, Vector2 where, bool telling) const;
  void collect(Component& c, std::vector<Component*>& out) const;
  void move_focus(Vector2 toward);
  Component* with_key(const Input& raw, Component& c) const;
  /// The way to a part, from the root down, and what is kept under each: "root.0.#names.57".
  struct Paths {
    std::string path = "root";
    Keeper* into = nullptr;     ///< to keep, or
    const Kept* from = nullptr; ///< to take back
    bool by_number = false;     ///< as a Zengine from before kept it, by numbers alone
    std::string at;             ///< the way to the part that has the keyboard; empty for none
    Component* found = nullptr; ///< the part that is there
    std::size_t placed = 0;     ///< how many of those kept have found their part
  };
  void keep(Component& c, Paths& paths);
  void hover(Component* c);

  Layout _root;
  /// Over everything: an open context menu and a hover card.
  Layout _over;
  Layout* _open_menu = nullptr;
  std::vector<MenuItem> _also; ///< offered inside, while a right click is being answered
  Layout* _card = nullptr;
  const Component* _card_of = nullptr; ///< compared, never followed
  Vector2 _menu_at, _card_at;
  Theme* _theme;
  Assets* _assets;
  Vector2 _size;
  std::vector<std::unique_ptr<Component>> _buried;
  Component* _hovered = nullptr;
  Component* _telling = nullptr; ///< whose tooltip the mouse is resting on
  Component* _held = nullptr;
  Component* _focused = nullptr;
  bool _by_keys = false, _started = false;
  Vector2 _mouse;
  double _rested = 0, _told_for = 0; ///< seconds the mouse has been on _hovered, and on _telling
  double _clock = 0, _first_click_at = -1; ///< seconds laid out; when a double click's first came
  const Component* _first_click = nullptr;  ///< compared, never followed
  Cursor _cursor = Cursor::Arrow;
  std::optional<std::string> _copied;
};

} // namespace zen
