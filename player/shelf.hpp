#pragma once

// Where saves are kept. A weave at "zengine.shelf", and the only one that writes them: one file
// for each, as text a person can read and change.

#include <zengine/messages.hpp>

#include <filesystem>
#include <string>
#include <utility>
#include <vector>

namespace zen {

class Shelf : public loom::WeaveBase<Shelf, msg::Held, loom::Accept<msg::Save, msg::DropSave, msg::Remember>,
                                     loom::Emit<msg::Note>> {
public:
  /// With no folder it keeps nothing.
  explicit Shelf(std::filesystem::path folder) : _folder(std::move(folder)) {}

  void on(const msg::Save& m, loom::Mail& mail);
  void on(const msg::DropSave& m, loom::Mail& mail);
  void on(const msg::Remember& m, loom::Mail& mail);
  /// As the first and the last of them. Why it was not kept, or nothing: a host of many games says whose it was.
  std::string keep(const msg::Save& m);
  std::string keep(const msg::Remember& m);

  /// Keep no more than this many bytes in all, or as much as is asked for with 0.
  void hold_to(std::uintmax_t most) { _most = most; }
  /// What was not kept for that reason, or nothing.
  std::string refused() { return std::exchange(_refused, {}); }

  std::vector<msg::Save> all() const;
  /// What is remembered between runs, or nothing.
  loom::Bytes remembered() const;

private:
  /// Put `kept` in the file `name` in the folder, whole or not at all: why not, or nothing.
  std::string write(const std::string& name, const loom::Bytes& kept);
  std::filesystem::path _folder;
  std::uintmax_t _most = 0;
  std::string _refused;
};

} // namespace zen
