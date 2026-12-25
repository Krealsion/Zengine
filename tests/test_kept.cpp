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

ZEN_TEST("a list and a map load in place, so a pointer to an element that is still there stays good") {
  std::vector<Foe> foes(3);
  foes.reserve(8);
  foes[1].not_kept = 9;
  const Foe* const second = &foes[1];
  Kept k = kept_of(foes);
  (*k.list())[1]["health"] = 1;
  Keeper::load(k, foes);
  ZEN_CHECK(&foes[1] == second);
  ZEN_CHECK(foes[1].health == 1 && foes[1].not_kept == 9);
  for (const std::size_t many : {2, 5}) { // fewer, and then more, in the room it has
    k.list()->resize(many, k.list()->front());
    Keeper::load(k, foes);
    ZEN_CHECK_SAME(foes.size(), many);
    ZEN_CHECK(&foes[1] == second);
  }

  const auto in_place = [](auto counts) {
    counts = {{"gold", 3}, {"rope", 1}};
    const int* const gold = &counts["gold"];
    Kept now = kept_of(decltype(counts){{"gold", 7}, {"key", 2}});
    Keeper::load(now, counts);
    ZEN_CHECK(&counts["gold"] == gold);
    ZEN_CHECK((counts == decltype(counts){{"gold", 7}, {"key", 2}}));
  };
  in_place(std::map<std::string, int>{});
  in_place(std::unordered_map<std::string, int>{});

  std::vector<bool> flags{true, true, true};
  Keeper::load(kept_of(std::vector<bool>{false, true}), flags);
  ZEN_CHECK((flags == std::vector<bool>{false, true}));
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

ZEN_TEST("a large number in short is what it is, and never one hundredth less") {
  for (std::int64_t k = 100; k < 100000; ++k) {
    const std::string said = std::format("{}.{:02} million", k / 100, k % 100);
    if (in_short(double(k * 10000)) != said) return ZEN_CHECK_SAME(in_short(double(k * 10000)), said);
    ZEN_CHECK(in_short(double(k * 10000 + 9999)) == said); // and not the next before it is there
  }
  ZEN_CHECK_SAME(in_short(-1.15e9), std::string("-1.15 billion"));
  ZEN_CHECK_SAME(in_short(999999999999999.0), std::string("999.99 trillion"));
  ZEN_CHECK_SAME(in_short(1e15), std::string("1.00 quadrillion"));
}

namespace {
/// Keeps by hand: a name that comes again, one that is no longer there when it is, and many.
struct ByHand {
  std::string first = "one";
  int second = 2;
  std::vector<int> many;
  void zen_keep(Keeper& k) {
    k("a", first), k("b", second), k("c", second);
    k("b", first); // instead of the number, and where that was
    k("a", second);
    for (std::size_t i = 0; i < many.size(); ++i) k(("m" + std::to_string(i)).c_str(), many[i]);
  }
};
/// Its line names one thing twice.
struct Again {
  int a = 1, b = 2;
  ZEN_KEEP(a, b, a);
};
std::string in_hex(std::string_view bytes) {
  std::string out;
  for (const char c : bytes) out += std::format("{:02x}", std::uint8_t(c));
  return out;
}
} // namespace

ZEN_TEST("what is kept is written in the same bytes as ever, so what was kept before is still read") {
  Everything a;
  a.yes = true, a.whole = -12, a.big = 1ull << 40, a.real = 1.5f, a.words = "he said \"hi\"";
  a.foes = {{{1, 2}, 300, Mood::Cross}}, a.flags = {true, false}, a.maybe = Vector2{-7, 0.1};
  a.counts = {{"gold", 3}}, a.both = {1, "two"}, a.color = {1, 2, 3, 4}, a.box = {1, 2, 3, 4};
  a.timer = Timer(3);
  // Written down once, by the Zengine that first had these kinds, and not to be written anew.
  const std::string then =
      "5a4b31070e03796573020577686f6c6503170362696703808080808040047265616c04000000000000f83f05"
      "776f726473050c68652073616964202268692204666f6573060107030261740702017804000000000000f03f"
      "0179040000000000000040066865616c746803d804046d6f6f64030205666c61677306020201057468726565"
      "0603030003000300056d61796265060107020178040000000000001cc00179049a9999999999b93f06636f75"
      "6e7473060106020504676f6c64030604626f746806020302050374776f05636f6c6f72070403726564030205"
      "677265656e030404626c7565030605616c706861030803626f780704017804000000000000f03f0179040000"
      "000000000040057769647468040000000000000840066865696768740400000000000010400574696d657207"
      "03075f6c656e677468040000000000000840075f706173736564040000000000000000075f70617573656401";
  ZEN_CHECK_SAME(in_hex(kept_of(a).to_bytes()), then);
  ByHand few;
  ZEN_CHECK_SAME(in_hex(kept_of(few).to_bytes()), std::string("5a4b31070301610304016205036f6e6501630304"));
}

ZEN_TEST("a struct that keeps by hand may name one thing twice, and more than a byte can count") {
  ByHand a;
  for (int i = 0; i < 300; ++i) a.many.push_back(i * i);
  const Kept k = kept_of(std::vector<ByHand>{a, a});
  ZEN_CHECK(Kept::from_bytes(k.to_bytes()) == k);
  const Kept twice = kept_of(Again{});
  ZEN_CHECK(twice.map() && twice.map()->size() == 2 && Kept::from_bytes(twice.to_bytes()) == twice);
  for (const char* which : {"0", "1"}) {
    const Kept* one = k.at(which);
    ZEN_CHECK(one && one->map() && one->map()->size() == 303);
    ZEN_CHECK(one && one->map()->at(0) == std::pair(std::string("a"), Kept(2)));
    ZEN_CHECK(one && one->map()->at(1) == std::pair(std::string("b"), Kept("one")));
    ZEN_CHECK(one && one->map()->at(302) == std::pair(std::string("m299"), Kept(299 * 299)));
  }
}
