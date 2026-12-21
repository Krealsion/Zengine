#include <zengine/keep.hpp>
#include <zengine/random.hpp>
#include <zengine/rehearsal.hpp>
#include <zengine/timer.hpp>

#include <cmath>

using namespace zen;

namespace {

enum class Mood { Calm, Cross };

struct Foe {
  Vector2 at;
  int health = 3;
  Mood mood = Mood::Calm;
  int not_kept = 7;
  ZEN_KEEP(at, health, mood);
};

struct Everything {
  bool yes = false;
  int whole = 0;
  std::uint64_t big = 0;
  float real = 0;
  std::string words;
  std::vector<Foe> foes;
  std::vector<bool> flags;
  std::array<int, 3> three{};
  std::optional<Vector2> maybe;
  std::map<std::string, int> counts;
  std::pair<int, std::string> both;
  Color color;
  Rectangle box;
  Timer timer;
  ZEN_KEEP(yes, whole, big, real, words, foes, flags, three, maybe, counts, both, color, box, timer);
};

Kept kept_of(const auto& v) { return Keeper::save(v); }

} // namespace

ZEN_TEST("every kind of member goes out and comes back") {
  Everything a;
  a.yes = true, a.whole = -12, a.big = ~std::uint64_t{0}, a.real = 1.5f, a.words = "he said \"hi\"\n\t\x01 é";
  a.foes = {{{1, 2}, 9, Mood::Cross}, {{-3.25, 4}, 1, Mood::Calm}};
  a.flags = {true, false, true}, a.three = {4, 5, 6}, a.maybe = Vector2{7, 8};
  a.counts = {{"gold", 3}, {"", -1}}, a.both = {1, "two"};
  a.color = {1, 2, 3, 4}, a.box = {1, 2, 3, 4};
  a.timer = Timer(3), a.timer.tick(1);

  const Kept first = kept_of(a);
  const auto bytes = Kept::from_bytes(first.to_bytes());
  const auto text = Kept::from_text(first.to_text());
  ZEN_CHECK(bytes && *bytes == first);
  ZEN_CHECK(text && *text == first);

  Everything b;
  Keeper::load(*text, b);
  ZEN_CHECK(kept_of(b) == first);
  ZEN_CHECK_SAME(b.words, a.words);
  ZEN_CHECK(b.big == a.big && b.foes[0].mood == Mood::Cross && b.maybe == a.maybe);
  ZEN_CHECK_SAME(b.foes[1].not_kept, 7);
}

ZEN_TEST("what does not fit is left as it was") {
  Foe f;
  Keeper::load(*Kept::from_text(R"({"health": 5000000000, "mood": "x", "new": 1, "at": {"y": 9}})"), f);
  ZEN_CHECK_SAME(f.health, 3);
  ZEN_CHECK(f.at == Vector2(0, 9));
}

ZEN_TEST("broken bytes and broken text are refused") {
  const std::string good = kept_of(Everything{}).to_bytes();
  for (std::size_t n = 0; n < good.size(); ++n) ZEN_CHECK(!Kept::from_bytes(good.substr(0, n)));
  Random r(3);
  for (int i = 0; i < 3000; ++i) {
    std::string bad = good;
    for (int k = 0; k < 3; ++k) bad[std::size_t(r.whole(3, int(bad.size()) - 1))] = char(r.whole(0, 255));
    (void)Kept::from_bytes(bad); // it has only to come back
  }
  for (const char* bad : {"", "{", "[1,", "{\"a\"}", "tru", "1 2", "\"\\u12\"", "{1:2}", "nul"})
    ZEN_CHECK(!Kept::from_text(bad));
  ZEN_CHECK(!Kept::from_text(std::string(100000, '[')));
  ZEN_CHECK(!Kept::from_bytes("ZK1" + std::string(100000, '\x06')));
}

ZEN_TEST("numbers text cannot spell survive it") {
  for (const double v : {1e300, -0.1, 5.0, HUGE_VAL, -HUGE_VAL}) {
    const auto back = Kept::from_text(Kept(v).to_text());
    ZEN_CHECK(back && back->as_number() == v);
  }
  ZEN_CHECK(std::isnan(*Kept::from_text(Kept(std::nan("")).to_text())->as_number()));
}

ZEN_TEST("a path finds its way") {
  Kept k = kept_of(std::vector<Foe>(3));
  ZEN_CHECK(k.at("2/health") && k.at("2/health")->as_whole() == 3);
  ZEN_CHECK(!k.at("3/health") && !k.at("x") && !k.at("0/health/more"));
}

ZEN_TEST("a timer says each end once") {
  Timer t(1);
  int ends = 0;
  for (int i = 0; i < 150; ++i) ends += t.every(1.0 / 60);
  ZEN_CHECK_SAME(ends, 2);
  ZEN_CHECK_SAME(Timer(0.1).every(0.35), 3);
  Timer once(0.5);
  ends = 0;
  for (int i = 0; i < 100; ++i) ends += once.tick(1.0 / 60);
  ZEN_CHECK_SAME(ends, 1);
}

ZEN_TEST("luck stays inside what was asked") {
  Random r(1);
  int low = 0, high = 0;
  for (int i = 0; i < 6000; ++i) {
    const int d = r.whole(1, 6);
    ZEN_CHECK(d >= 1 && d <= 6);
    low += d == 1, high += d == 6;
  }
  ZEN_CHECK(low > 800 && low < 1200 && high > 800 && high < 1200);
}

ZEN_TEST("numbers as a person says them") {
  ZEN_CHECK_SAME(with_commas(-1234567), std::string("-1,234,567"));
  ZEN_CHECK_SAME(with_commas(999), std::string("999"));
  ZEN_CHECK_SAME(in_short(999999999), std::string("999.99 million"));
  ZEN_CHECK_SAME(in_short(12.34), std::string("12.3"));
  ZEN_CHECK_SAME(in_short(1234), std::string("1,234"));
  ZEN_CHECK_SAME(as_clock(3675), std::string("1:01:15"));
  ZEN_CHECK_SAME(type_name<Foe>().ends_with("Foe"), true);
}
