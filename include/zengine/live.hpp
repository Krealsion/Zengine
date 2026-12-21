#pragma once

// A value a component reads again every frame. It is one of three things: the value itself, a
// pointer to where it lives, or a function that works it out.
//
//   add<Text>("Paused");                       // says the same thing for good
//   add<Text>(&player_name);                   // says whatever the name is now
//   add<Text>("{} of {}", &found, &total);     // a sentence around values that change
//   add<Text>([this] { return describe(); });  // says whatever this returns
//
// Nothing ever has to be told that a value changed, because nothing holds a copy of it.

#include <concepts>
#include <format>
#include <functional>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>

namespace zen {

namespace detail {
template <class T>
std::string as_words(const T& v) {
  if constexpr (std::convertible_to<const T&, std::string>) {
    return std::string(v);
  } else if constexpr (std::is_same_v<T, bool>) {
    return v ? "yes" : "no";
  } else {
    return std::format("{}", v);
  }
}
template <class T>
inline constexpr bool is_char = std::is_same_v<std::remove_cv_t<T>, char>;

/// What an argument says right now: what a pointer points at, what a function returns, or itself.
template <class A>
decltype(auto) current(const A& a) {
  if constexpr (std::is_pointer_v<A> && !is_char<std::remove_pointer_t<A>>) {
    return static_cast<const std::remove_pointer_t<A>&>(*a);
  } else if constexpr (std::invocable<const A&>) {
    return a();
  } else {
    return static_cast<const A&>(a);
  }
}
} // namespace detail

template <class T>
class Live {
public:
  Live() : _is(T{}) {}

  template <class V>
    requires(!std::same_as<std::remove_cvref_t<V>, Live> && std::constructible_from<T, V &&> &&
             !std::invocable<V&> && // a lambda turns into a pointer, and a pointer into `true`
             (!std::is_pointer_v<std::decay_t<V>> ||
              detail::is_char<std::remove_pointer_t<std::decay_t<V>>>))
  Live(V&& value) : _is(T(std::forward<V>(value))) {}

  Live(const T* where) : _is(where) {}

  /// A function returning a T, or something a T can be made from. Words take any value at all.
  template <class F>
    requires(!std::same_as<std::remove_cvref_t<F>, Live> && std::invocable<F&>)
  Live(F f) : _is(std::function<T()>([f = std::move(f)]() mutable -> T {
    if constexpr (std::same_as<T, std::string>) {
      return detail::as_words(f());
    } else {
      return static_cast<T>(f());
    }
  })) {}

  /// A pointer to another kind of value: an int where a double is wanted, a number where words
  /// are.
  template <class V>
    requires(!std::same_as<V, T> && !detail::is_char<V> && std::is_object_v<V> &&
             (std::same_as<T, std::string> || std::convertible_to<V, T>))
  Live(V* where) : _is(std::function<T()>([where]() -> T {
    if constexpr (std::same_as<T, std::string>) {
      return detail::as_words(*where);
    } else {
      return static_cast<T>(*where);
    }
  })) {}

  T get() const {
    if (const T* value = std::get_if<T>(&_is)) return *value;
    if (const T* const* where = std::get_if<const T*>(&_is)) return **where;
    return std::get<std::function<T()>>(_is)();
  }
  T operator()() const { return get(); }

  /// Whether it is the value itself, and so never changes.
  bool is_constant() const { return std::holds_alternative<T>(_is); }

private:
  std::variant<T, const T*, std::function<T()>> _is;
};

using Words = Live<std::string>;

/// A sentence with live values in it. The text is a std::format one; each value may be a pointer,
/// a function, or the value itself.
template <class... Args>
  requires(sizeof...(Args) > 0)
Words live_text(std::string text, Args... args) {
  return Words([text = std::move(text), args = std::make_tuple(std::move(args)...)] {
    return std::apply(
        [&](const auto&... each) {
          return [&](const auto&... now) {
            return std::vformat(text, std::make_format_args(now...));
          }(detail::current(each)...);
        },
        args);
  });
}

} // namespace zen
