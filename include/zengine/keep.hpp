#pragma once

// ZEN_KEEP names the members of a state worth keeping:
//
//   class Pong : public zen::GameState {
//     zen::Vector2 ball{400, 300};
//     int score = 0;
//     ZEN_KEEP(ball, score);
//   };
//
// One line, and those members are saved by save_game, stepped back through by a rewind, carried
// into new code when the game is rebuilt while it runs, and shown in the workbench, where they
// can be changed. A member left out is, each time, as the constructor leaves it.
//
// A struct of your own is kept the same way, with a ZEN_KEEP in it. These keep themselves: bool,
// numbers, enums, std::string, std::vector, std::array, std::optional, std::pair, std::map and
// std::unordered_map of what can be kept, and Vector2, Rectangle, Color, Timer, Random and Kept.
// Anything else, a pointer among them, does not compile.
//
// Values are loaded where they stand, so what points at a kept member goes on pointing at it, and
// so does what points at an element of a kept vector or map that is still there afterwards. An
// element that is gone takes its place with it, and nothing may go on pointing there. A vector
// that comes back with more in it than it has room for moves its elements, as push_back does:
// give it the room with `reserve`, in the constructor, before anything points into it.

#include <zengine/kept.hpp>
#include <zengine/types.hpp>

#include <algorithm>
#include <array>
#include <concepts>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

namespace zen {

/// Puts members into a Kept, or takes them back out. One function describes both directions, so
/// what is saved and what is loaded cannot drift apart.
class Keeper {
public:
  static Keeper saving(Kept& into) { return Keeper(&into, nullptr); }
  static Keeper loading(const Kept& from) { return Keeper(nullptr, &from); }

  bool is_saving() const { return _from == nullptr; }

  template <class T>
  void operator()(const detail::KeptName& name, T& member) {
    if (_from) {
      if constexpr (!std::is_const_v<T>) {
        if (const Kept* found = find(name.view())) load(*found, member);
      }
    } else if (_to) {
      _sure ? _to->key(name) : _to->name(*_map, name);
      write(member, *_to);
      if (!_sure) _to->named(*_map);
    } else {
      (*_into)[name.view()] = save(member);
    }
  }

  template <class T>
  static Kept save(const T& value) {
    detail::KeptWriter to;
    write(value, to);
    return to.tree();
  }
  /// Take `value` from `from`. What does not fit it, words for a number or a number too large for
  /// its type, leaves it as it was.
  template <class T>
  static void load(const Kept& from, T& value);

private:
  friend class Interface;
  friend class StageCore;
  Keeper(Kept* into, const Kept* from) : _into(into), _from(from) {}
  /// Write a map to `to`, by the calls until `close`.
  explicit Keeper(detail::KeptWriter& to) : _to(&to), _map(to.open()) {}
  /// The same of so many names, of which it is known that no two are the same; it needs no `close`.
  Keeper(detail::KeptWriter& to, std::size_t names) : _to(&to), _sure(true) { to.map(names); }
  void close() { _to->close(*_map); }
  /// Write what `value` keeps, as each kind of value is kept.
  template <class T>
  static void write(const T& value, detail::KeptWriter& to);
  /// Write a map under this name, which `fill` is given a Keeper for; without `empty`, only when
  /// there is something in it.
  template <class F>
  void inside(std::string_view name, F&& fill, bool empty = true) {
    std::optional<detail::KeptWriter> alone; // for a tree
    if (_to) _to->name(*_map, name);
    Keeper within(_to ? *_to : alone.emplace());
    fill(within);
    const bool there = empty || !within._to->empty(*within._map);
    within.close();
    if (_to) there ? _to->named(*_map) : _to->unname(*_map);
    else if (there) (*_into)[name] = alone->tree();
  }
  /// The value kept under this name. Most are asked for in the order they were kept in, so the next
  /// one is looked at first, for as long as that has held from the beginning.
  const Kept* find(std::string_view name) {
    const Kept::Map* all = _from->map();
    if (all && _next < all->size() && (*all)[_next].first == name) return &(*all)[_next++].second;
    const Kept* found = _from->find(name);
    if (found) _next = std::size_t(-1);
    return found;
  }

  Kept* _into = nullptr;
  const Kept* _from = nullptr;
  std::size_t _next = 0;
  detail::KeptWriter* _to = nullptr;
  bool _sure = false; ///< that no name comes twice
  std::optional<detail::KeptWriter::Open> _map; ///< the one it writes to `_to`, but for a sure one
};

namespace detail {
/// What a ZEN_KEEP line says of itself: how many names are in it, when no two of them are the same.
template <std::size_t Names>
struct Named {};
template <class T>
inline constexpr std::size_t named = 0;
template <std::size_t Names>
inline constexpr std::size_t named<Named<Names>> = Names;

/// How many names are in "a, b, c"; 0 when one is there twice.
consteval std::size_t names_in(std::string_view list) {
  std::vector<std::string_view> all;
  while (!list.empty()) {
    const std::size_t end = std::min(list.find(','), list.size());
    std::string_view name = list.substr(0, end);
    list.remove_prefix(std::min(end + 1, list.size()));
    while (name.starts_with(' ')) name.remove_prefix(1);
    while (name.ends_with(' ')) name.remove_suffix(1);
    if (name.empty()) continue; // after a last comma
    for (const std::string_view other : all)
      if (other == name) return 0;
    all.push_back(name);
  }
  return all.size();
}

struct KeepAccess {
  template <class T>
  static void keep(T& object, Keeper& k) { object.zen_keep(k); }
  /// How many names it keeps under, when that is known: by a ZEN_KEEP, and not by hand.
  template <class T>
  static consteval std::size_t names() {
    if constexpr (requires(T& t, Keeper& k) { t.zen_keep(k); })
      return named<decltype(std::declval<T&>().zen_keep(std::declval<Keeper&>()))>;
    else return 0;
  }
  template <class T>
  static constexpr bool keeps = requires(T& t, Keeper& k) { t.zen_keep(k); };
  template <class T>
  static void remember(T& object, Keeper& k) { object.zen_remember(k); }
  template <class T>
  static constexpr bool remembers = requires(T& t, Keeper& k) { t.zen_remember(k); };
};

template <class T>
inline constexpr bool is_vector = false;
template <class T, class A>
inline constexpr bool is_vector<std::vector<T, A>> = true;
template <class T>
inline constexpr bool is_array = false;
template <class T, std::size_t N>
inline constexpr bool is_array<std::array<T, N>> = true;
template <class T>
inline constexpr bool is_optional = false;
template <class T>
inline constexpr bool is_optional<std::optional<T>> = true;
template <class T>
inline constexpr bool is_pair = false;
template <class A, class B>
inline constexpr bool is_pair<std::pair<A, B>> = true;
template <class T>
inline constexpr bool is_dictionary = false;
template <class K, class V>
inline constexpr bool is_dictionary<std::map<K, V>> = true;
template <class K, class V>
inline constexpr bool is_dictionary<std::unordered_map<K, V>> = true;
template <class T>
inline constexpr bool cannot_keep = false;
} // namespace detail

template <class T>
void Keeper::write(const T& value, detail::KeptWriter& to) {
  using namespace detail;
  const auto part = [&to](std::string_view name, const auto& of) { to.key(name), write(of, to); };
  if constexpr (std::is_same_v<T, bool>) {
    to.yes(value);
  } else if constexpr (std::is_enum_v<T> || std::integral<T>) {
    to.whole(std::int64_t(value));
  } else if constexpr (std::floating_point<T>) {
    to.number(double(value));
  } else if constexpr (std::is_same_v<T, std::string>) {
    to.text(value);
  } else if constexpr (std::is_same_v<T, Kept>) {
    to.tree(value);
  } else if constexpr (std::is_same_v<T, Vector2>) {
    to.point(value.x, value.y);
  } else if constexpr (std::is_same_v<T, Rectangle>) {
    to.map(4);
    part("x", value.x), part("y", value.y), part("width", value.width), part("height", value.height);
  } else if constexpr (std::is_same_v<T, Color>) {
    to.map(4);
    part("red", value.red), part("green", value.green), part("blue", value.blue), part("alpha", value.alpha);
  } else if constexpr (is_vector<T> || is_array<T>) {
    to.list(value.size());
    // Named by its type, so a std::vector<bool>'s stand-in for a bool is read as one.
    for (std::size_t i = 0; i < value.size(); ++i) write<typename T::value_type>(value[i], to);
  } else if constexpr (is_optional<T>) {
    to.list(value ? 1 : 0);
    if (value) write(*value, to);
  } else if constexpr (is_pair<T>) {
    to.list(2);
    write(value.first, to), write(value.second, to);
  } else if constexpr (is_dictionary<T>) {
    to.list(value.size());
    for (const auto& [k, v] : value) to.list(2), write(k, to), write(v, to);
  } else if constexpr (KeepAccess::names<T>() > 0) {
    Keeper k(to, KeepAccess::names<T>());
    KeepAccess::keep(const_cast<T&>(value), k);
  } else if constexpr (KeepAccess::keeps<T>) {
    Keeper k(to);
    KeepAccess::keep(const_cast<T&>(value), k);
    k.close();
  } else {
    static_assert(cannot_keep<T>,
                  "zen: this member's type cannot be kept. Give the struct a ZEN_KEEP(...) line "
                  "naming its own members, or leave the member out.");
  }
}

template <class T>
void Keeper::load(const Kept& from, T& value) {
  using namespace detail;
  if constexpr (std::is_same_v<T, bool>) {
    if (const auto v = from.as_bool()) value = *v;
  } else if constexpr (std::is_enum_v<T>) {
    if (const auto v = from.as_whole()) value = T(*v);
  } else if constexpr (std::is_same_v<T, char>) {
    if (const auto v = from.as_whole()) value = char(*v);
  } else if constexpr (std::integral<T>) {
    // A number another build kept may not fit the type this build gave the member.
    if (const auto v = from.as_whole()) {
      if constexpr (std::is_same_v<T, std::uint64_t>) {
        value = T(*v); // the whole range crosses, as the same bits
      } else if (std::in_range<T>(*v)) {
        value = T(*v);
      }
    }
  } else if constexpr (std::floating_point<T>) {
    if (const auto v = from.as_number()) value = T(*v);
  } else if constexpr (std::is_same_v<T, std::string>) {
    if (const auto* v = from.as_text()) value = *v;
  } else if constexpr (std::is_same_v<T, Kept>) {
    value = from;
  } else if constexpr (std::is_same_v<T, Vector2>) {
    Keeper k = loading(from);
    k("x", value.x), k("y", value.y);
  } else if constexpr (std::is_same_v<T, Rectangle>) {
    Keeper k = loading(from);
    k("x", value.x), k("y", value.y), k("width", value.width), k("height", value.height);
  } else if constexpr (std::is_same_v<T, Color>) {
    Keeper k = loading(from);
    k("red", value.red), k("green", value.green), k("blue", value.blue), k("alpha", value.alpha);
  } else if constexpr (is_vector<T>) {
    if (const Kept::List* list = from.list()) {
      // In place: a component may point at an element, which keeps its unkept members too.
      value.resize(list->size());
      for (std::size_t i = 0; i < list->size(); ++i) {
        if constexpr (std::is_same_v<typename T::value_type, bool>) {
          bool each = value[i]; // a std::vector<bool> has only a stand-in for it
          load((*list)[i], each);
          value[i] = each;
        } else {
          load((*list)[i], value[i]);
        }
      }
    }
  } else if constexpr (is_array<T>) {
    if (const Kept::List* list = from.list()) {
      for (std::size_t i = 0; i < value.size() && i < list->size(); ++i) load((*list)[i], value[i]);
    }
  } else if constexpr (is_optional<T>) {
    if (const Kept::List* list = from.list()) {
      if (list->empty()) {
        value.reset();
      } else {
        if (!value) value.emplace();
        load(list->front(), *value);
      }
    }
  } else if constexpr (is_pair<T>) {
    if (const Kept::List* list = from.list(); list && list->size() == 2) {
      load((*list)[0], value.first);
      load((*list)[1], value.second);
    }
  } else if constexpr (is_dictionary<T>) {
    if (const Kept::List* list = from.list()) {
      // A key that is still there keeps its own place in memory, and its unkept members.
      T before = std::exchange(value, T{});
      for (const Kept& entry : *list) {
        const Kept::List* pair = entry.list();
        if (!pair || pair->size() != 2) continue;
        typename T::key_type key{};
        load((*pair)[0], key);
        if (auto kept = before.extract(key)) value.insert(std::move(kept));
        load((*pair)[1], value[key]);
      }
    }
  } else if constexpr (KeepAccess::keeps<T>) {
    if (from.is_map()) {
      Keeper k = loading(from);
      KeepAccess::keep(value, k);
    }
  } else {
    static_assert(cannot_keep<T>,
                  "zen: this member's type cannot be kept. Give the struct a ZEN_KEEP(...) line "
                  "naming its own members, or leave the member out.");
  }
}

} // namespace zen

#define ZEN_DETAIL_KEEP_EACH(member, ...)                                                          \
  {                                                                                                \
    static constexpr ::zen::detail::KeptName zen_name(#member);                                    \
    zen_keeper(zen_name, this->member);                                                            \
  }                                                                                                \
  __VA_OPT__(ZEN_DETAIL_KEEP_AGAIN ZEN_DETAIL_KEEP_PARENS(__VA_ARGS__))
#define ZEN_DETAIL_KEEP_AGAIN() ZEN_DETAIL_KEEP_EACH
#define ZEN_DETAIL_KEEP_PARENS ()
// Each member past the first waits for one more reading of the line; this reads it enough times
// for 256 of them.
#define ZEN_DETAIL_READ(...)                                                                       \
  ZEN_DETAIL_READ_A(ZEN_DETAIL_READ_A(ZEN_DETAIL_READ_A(ZEN_DETAIL_READ_A(__VA_ARGS__))))
#define ZEN_DETAIL_READ_A(...)                                                                     \
  ZEN_DETAIL_READ_B(ZEN_DETAIL_READ_B(ZEN_DETAIL_READ_B(ZEN_DETAIL_READ_B(__VA_ARGS__))))
#define ZEN_DETAIL_READ_B(...)                                                                     \
  ZEN_DETAIL_READ_C(ZEN_DETAIL_READ_C(ZEN_DETAIL_READ_C(ZEN_DETAIL_READ_C(__VA_ARGS__))))
#define ZEN_DETAIL_READ_C(...)                                                                     \
  ZEN_DETAIL_READ_D(ZEN_DETAIL_READ_D(ZEN_DETAIL_READ_D(ZEN_DETAIL_READ_D(__VA_ARGS__))))
#define ZEN_DETAIL_READ_D(...) __VA_ARGS__

/// Keep these members, 256 at most: through a save, a rewind, and a rebuild of the code while it
/// runs. Each is found again by its name.
#define ZEN_KEEP(...)                                                                              \
  friend struct ::zen::detail::KeepAccess;                                                         \
  ::zen::detail::Named<::zen::detail::names_in(#__VA_ARGS__)> zen_keep(::zen::Keeper& zen_keeper) { \
    ZEN_DETAIL_READ(ZEN_DETAIL_KEEP_EACH(__VA_ARGS__))                                             \
    return {};                                                                                     \
  }                                                                                                \
  static_assert(true, "") /* swallow the trailing semicolon */

/// Remember these members of a state between runs of the game: a best score, the settings. They
/// are kept as ZEN_KEEP keeps them too, and need no mention there, except that loading a save
/// leaves them as they are. They are noted every 120 pictures, when a state is made or taken away,
/// before a save is loaded, and when the game is closed; a state that is made has what its type
/// last noted.
#define ZEN_REMEMBER(...)                                                                          \
  friend struct ::zen::detail::KeepAccess;                                                         \
  void zen_remember(::zen::Keeper& zen_keeper) {                                                   \
    ZEN_DETAIL_READ(ZEN_DETAIL_KEEP_EACH(__VA_ARGS__))                                             \
  }                                                                                                \
  static_assert(true, "") /* swallow the trailing semicolon */
