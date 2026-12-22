// A game as an earlier Zengine built it: the Begin it hears is version 1, which said nothing of what
// is remembered.

#include <zengine/messages.hpp>

#include <zen/kernel/export.hpp>

namespace early {
struct Begin {
  std::string assets;
  std::int64_t seed = 0;
  std::vector<zen::msg::Save> saves;
  bool being_made = true;
  ZENGINE_SHAPE(Begin, "zengine.Begin", 1, ZEN_FIELDS(assets, seed, saves, being_made));
};
} // namespace early

class EarlyGame final
    : public loom::WeaveBase<EarlyGame, zen::msg::Held, loom::Accept<early::Begin, zen::msg::Step>,
                             loom::Emit<zen::msg::Picture>> {
public:
  void on(const early::Begin&, loom::Mail&) {}
  void on(const zen::msg::Step& s, loom::Mail& mail) {
    mail.send_to_role(zen::role::screen, zen::msg::Picture{.step = s.number});
  }
};

ZEN_EXPORT_WEAVE(EarlyGame)
