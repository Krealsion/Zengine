#pragma once

// Where saves are kept. A weave at "zengine.shelf", and the only one that writes them: one file
// for each, as text a person can read and change.

#include <zengine/messages.hpp>

#include <filesystem>
#include <vector>

namespace zen {

class Shelf : public loom::WeaveBase<Shelf, msg::Held, loom::Accept<msg::Save, msg::DropSave>,
                                     loom::Emit<msg::Note>> {
public:
  /// With no folder it keeps nothing.
  explicit Shelf(std::filesystem::path folder) : _folder(std::move(folder)) {}

  void on(const msg::Save& m, loom::Mail& mail);
  void on(const msg::DropSave& m, loom::Mail& mail);

  std::vector<msg::Save> all() const;

private:
  std::filesystem::path file_of(const std::string& slot) const;
  std::filesystem::path _folder;
};

} // namespace zen
