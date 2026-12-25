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
#include <cstring>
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

namespace detail {

/// What a value is kept under. All of it is known when a name that stands in the code is compiled,
/// and not worked out again for each value.
struct KeptName {
  const char* letters = "";
  std::uint32_t size = 0;
  std::uint32_t sum = 0; ///< of how long it is and a few of its letters, so that most need not be compared
  char written[24] = {}; ///< as it goes into the bytes, how long it is and its letters, when all of it fits

  constexpr KeptName(std::string_view name) : letters(name.data()), size(std::uint32_t(name.size())), sum(size) {
    if (short_enough()) {
      written[0] = char(size);
      for (std::uint32_t i = 0; i < size; ++i) written[i + 1] = letters[i];
    }
    if (size == 0) return;
    for (const std::uint32_t at : {0u, size / 4, size / 2, size - 1, size - size / 3 - 1})
      sum = (sum ^ std::uint8_t(letters[at])) * 0x01000193u;
  }
  constexpr KeptName(const char* name) : KeptName(std::string_view(name)) {}
  constexpr std::string_view view() const { return {letters, size}; }
  constexpr bool short_enough() const { return size < sizeof written; }
};

/// What is kept, written down as it goes: the bytes that Kept::to_bytes would give, with no tree
/// made for them first. A game that runs in a box is put down after each of its steps, so what one
/// member costs here is paid some thousand times for each picture.
class KeptWriter {
public:
  /// With room for about so many bytes from the start.
  explicit KeptWriter(std::size_t about = 0);
  KeptWriter(const KeptWriter&) = delete;
  KeptWriter& operator=(const KeptWriter&) = delete;

  void yes(bool v);
  void whole(std::int64_t v);
  void number(double v);
  void text(std::string_view v);
  void tree(const Kept& v);
  /// So many values follow, one after another.
  void list(std::size_t many);
  /// So many values follow, each after its `key`, and no two under the same.
  void map(std::size_t many);
  void key(std::string_view name);
  void key(const KeptName& name) {
    if (!name.short_enough()) return key(name.view());
    std::memcpy(room(sizeof name.written), name.written, sizeof name.written);
    _at += name.size + 1; // all of it is moved, whatever its length, and what is too much written over
  }
  /// {"x": x, "y": y}, which is what most of a game is made of.
  void point(double x, double y);

  /// A map whose values are counted as they come. A name that comes again takes the place of the
  /// value it had, as in a tree, wherever that was.
  struct Open {
    std::size_t at = 0;         ///< where its count goes
    std::size_t first = 0;      ///< of its names, among all that are open
    std::uint64_t some[4] = {}; ///< a bit for each name there is, and more than one may have the same
    std::size_t again = 0;      ///< the name that came again, counted from 1; 0 for none
    std::size_t again_at = 0;   ///< where its new value begins
  };
  Open open();
  /// The next value of the map is this one's: it is written between the two.
  void name(Open& map, const KeptName& name);
  void named(Open& map) {
    if (map.again) replace(map);
  }
  /// The last value is taken back, with its name, as if it had not been written.
  void unname(Open& map);
  bool empty(const Open& map) const { return _names.size() == map.first; }
  void close(const Open& map);

  /// All that was written, handed over: nothing is written after it.
  std::vector<std::uint8_t> bytes();
  Kept tree() const;

private:
  struct Name {
    std::uint32_t sum = 0;  ///< KeptName's
    std::uint32_t size = 0;
    std::size_t at = 0;     ///< where it begins in the bytes, with how long it is
    std::size_t letters() const; ///< where those begin
  };
  std::size_t written() const { return std::size_t(_at - _from); }
  /// Room for so many bytes more, and where.
  char* room(std::size_t bytes) { return std::size_t(_end - _at) >= bytes ? _at : grow(bytes); }
  char* grow(std::size_t bytes);
  void count(std::uint64_t n);
  void replace(Open& map);

  /// Longer than what is written, which ends at `_at`. Of the kind that Loom's messages carry: each
  /// time the bytes are moved once more costs a game in a box a step for every one of them.
  std::vector<std::uint8_t> _out;
  char *_from = nullptr, *_at = nullptr, *_end = nullptr;
  std::vector<Name> _names; ///< of every map that is open, the innermost last
};

} // namespace detail

} // namespace zen
