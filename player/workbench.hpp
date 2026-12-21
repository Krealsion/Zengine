#pragma once

// The workbench: F1, beside the game while it runs. It shows what the game keeps and lets it be
// changed, goes back and forth in time, and says how the last build went. It is a Zengine state
// like any other, in a stage of its own.

#include <zengine/stage.hpp>

#include <deque>
#include <set>

namespace zen {

class Workbench : public GameState {
public:
  Workbench();
  void update(double dt) override;
  static Window window() { return {.title = "Workbench", .width = 360, .height = 600, .scaled = false}; }

private:
  struct Row {
    std::string path, name, words;
    int depth = 0;
    bool opens = false, open = false;
    const Kept* value = nullptr;
  };
  void take(const msg::Watched& m);
  void list(const Kept& value, const std::string& path, const std::string& name, int depth);
  void drive(std::string what, std::int64_t to = 0) { tell(role::conductor, msg::Drive{std::move(what), to}); }
  void set(const std::string& path, Kept value);
  void begin_edit(const Row& row);
  void end_edit();
  TextBox* edit_box() const;
  void build_row(Layout& row, int i);

  msg::Watched _now;
  Kept _tree;
  std::vector<Row> _rows;
  std::set<std::string> _opened, _closed;
  std::deque<msg::Note> _notes;
  Repeat* _list = nullptr;
  ScrollView* _log = nullptr;
  std::string _editing, _edited;

  friend class ValueField;
};

using WorkbenchStage = Stage<Workbench, Hears<msg::Watched>, Says<msg::Drive, msg::Change>>;

} // namespace zen
