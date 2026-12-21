#pragma once

// What a game remembers, as a tree: named values, lists of them, and numbers, words and yes-or-no
// at the leaves. A state is put into one for a save, for a rewind and for a reload of its code,
// and taken out of it by name afterwards, so code that has gained a member, lost one or put them
// in another order still finds everything that kept its name.
//
// It has two spellings. `to_bytes` is small and quick, for the message that carries it. `to_text`
// is JSON, for a save file a person can open and read.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace zen {

class Kept {
public:
  using List = std::vector<Kept>;
  using Map = std::vector<std::pair<std::string, Kept>>; ///< in the order they were kept

  Kept() = default;
  Kept(bool v) : _is(v) {}
  Kept(int v) : _is(std::int64_t{v}) {}
  Kept(std::int64_t v) : _is(v) {}
  Kept(double v) : _is(v) {}
  Kept(const char* v) : _is(std::string(v)) {}
  Kept(std::string v) : _is(std::move(v)) {}
  Kept(List v) : _is(std::move(v)) {}
  Kept(Map v) : _is(std::move(v)) {}

  bool is_nothing() const { return std::holds_alternative<std::monostate>(_is); }
  bool is_bool() const { return std::holds_alternative<bool>(_is); }
  bool is_whole() const { return std::holds_alternative<std::int64_t>(_is); }
  bool is_number() const { return is_whole() || std::holds_alternative<double>(_is); }
  bool is_text() const { return std::holds_alternative<std::string>(_is); }
  bool is_list() const { return std::holds_alternative<List>(_is); }
  bool is_map() const { return std::holds_alternative<Map>(_is); }

  /// The value as that kind, or nothing when it is another. A whole number reads as a number, and
  /// a number with nothing after the point reads as a whole one.
  std::optional<bool> as_bool() const;
  std::optional<std::int64_t> as_whole() const;
  std::optional<double> as_number() const;
  const std::string* as_text() const { return std::get_if<std::string>(&_is); }

  const List* list() const { return std::get_if<List>(&_is); }
  List* list() { return std::get_if<List>(&_is); }
  const Map* map() const { return std::get_if<Map>(&_is); }
  Map* map() { return std::get_if<Map>(&_is); }

  /// The value kept under `name`, or null.
  const Kept* find(std::string_view name) const;
  Kept* find(std::string_view name);
  /// The value kept under `name`, made when there is none. What is not a map becomes one.
  Kept& operator[](std::string_view name);
  /// The value at a path such as "ball/x" or "foes/2/health", or null.
  const Kept* at(std::string_view path) const;
  Kept* at(std::string_view path);
  void push(Kept v);

  std::string to_bytes() const;
  /// Nothing when the bytes are not a whole tree, whatever they are.
  static std::optional<Kept> from_bytes(std::string_view bytes);
  std::string to_text() const;
  static std::optional<Kept> from_text(std::string_view text);

  /// A leaf as a person would read it; a list or a map says how much it holds.
  std::string in_words() const;

  bool operator==(const Kept&) const = default;

private:
  std::variant<std::monostate, bool, std::int64_t, double, std::string, List, Map> _is;
};

} // namespace zen
