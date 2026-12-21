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

#include <array>
#include <concepts>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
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

  bool is_saving() const { return _into != nullptr; }

  template <class T>
  void operator()(const char* name, T& member) {
    if (_into) {
      (*_into)[name] = save(member);
    } else if (const Kept* found = _from->find(name)) {
      load(*found, member);
    }
  }

  template <class T>
  static Kept save(const T& value);
  /// Take `value` from `from`. What does not fit it, words for a number or a number too large for
  /// its type, leaves it as it was.
  template <class T>
  static void load(const Kept& from, T& value);

private:
  Keeper(Kept* into, const Kept* from) : _into(into), _from(from) {}
  Kept* _into;
  const Kept* _from;
};

namespace detail {
struct KeepAccess {
  template <class T>
  static void keep(T& object, Keeper& k) { object.zen_keep(k); }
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
Kept Keeper::save(const T& value) {
  using namespace detail;
  if constexpr (std::is_same_v<T, bool>) {
    return Kept(value);
  } else if constexpr (std::is_enum_v<T>) {
    return Kept(std::int64_t(value));
  } else if constexpr (std::integral<T>) {
    return Kept(std::int64_t(value));
  } else if constexpr (std::floating_point<T>) {
    return Kept(double(value));
  } else if constexpr (std::is_same_v<T, std::string>) {
    return Kept(value);
  } else if constexpr (std::is_same_v<T, Kept>) {
    return value;
  } else if constexpr (std::is_same_v<T, Vector2>) {
    return Kept(Kept::Map{{"x", value.x}, {"y", value.y}});
  } else if constexpr (std::is_same_v<T, Rectangle>) {
    return Kept(Kept::Map{
        {"x", value.x}, {"y", value.y}, {"width", value.width}, {"height", value.height}});
  } else if constexpr (std::is_same_v<T, Color>) {
    return Kept(Kept::Map{{"red", int(value.red)},
                          {"green", int(value.green)},
                          {"blue", int(value.blue)},
                          {"alpha", int(value.alpha)}});
  } else if constexpr (is_vector<T> || is_array<T>) {
    Kept::List out;
    out.reserve(value.size());
    for (std::size_t i = 0; i < value.size(); ++i) {
      // Named, so a std::vector<bool>'s stand-in for a bool is read as one.
      const typename T::value_type each = value[i];
      out.push_back(save(each));
    }
    return Kept(std::move(out));
  } else if constexpr (is_optional<T>) {
    return value ? Kept(Kept::List{save(*value)}) : Kept(Kept::List{});
  } else if constexpr (is_pair<T>) {
    return Kept(Kept::List{save(value.first), save(value.second)});
  } else if constexpr (is_dictionary<T>) {
    Kept::List out;
    for (const auto& [k, v] : value) out.push_back(Kept(Kept::List{save(k), save(v)}));
    return Kept(std::move(out));
  } else if constexpr (KeepAccess::keeps<T>) {
    Kept out(Kept::Map{});
    Keeper k = saving(out);
    KeepAccess::keep(const_cast<T&>(value), k);
    return out;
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
  zen_keeper(#member, this->member);                                                               \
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
  void zen_keep(::zen::Keeper& zen_keeper) {                                                       \
    ZEN_DETAIL_READ(ZEN_DETAIL_KEEP_EACH(__VA_ARGS__))                                             \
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
