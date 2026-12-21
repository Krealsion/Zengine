#include <zengine/bitmap.hpp>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <cstring>

namespace zen {

namespace {

constexpr std::string_view signature{"\x89PNG\r\n\x1a\n", 8};

std::uint32_t big(std::string_view s, std::size_t at) {
  const auto b = [&](std::size_t i) { return std::uint32_t(std::uint8_t(s[at + i])); };
  return (b(0) << 24) | (b(1) << 16) | (b(2) << 8) | b(3);
}

// ---- unpacking ----

struct Bits {
  std::string_view in;
  std::size_t at = 0;
  std::uint64_t held = 0;
  int count = 0;
  bool ok = true;

  void fill(int n) {
    while (count < n) {
      if (at >= in.size() + 8) ok = false; // a little past the end is how the last code is read
      held |= std::uint64_t(at < in.size() ? std::uint8_t(in[at]) : 0) << count;
      ++at;
      count += 8;
    }
  }
  std::uint32_t take(int n) {
    if (n == 0) return 0;
    fill(n);
    const auto v = std::uint32_t(held & ((std::uint64_t(1) << n) - 1));
    held >>= n;
    count -= n;
    return v;
  }
};

struct Codes {
  std::array<std::uint16_t, 16> count{};
  std::vector<std::uint16_t> symbols;

  explicit Codes(const std::vector<std::uint8_t>& lengths) : symbols(lengths.size()) {
    for (const std::uint8_t l : lengths) ++count[l];
    count[0] = 0;
    std::array<std::uint16_t, 16> next{};
    for (int i = 1; i < 15; ++i) next[std::size_t(i) + 1] = std::uint16_t(next[std::size_t(i)] + count[std::size_t(i)]);
    for (std::size_t s = 0; s < lengths.size(); ++s)
      if (lengths[s]) symbols[next[lengths[s]]++] = std::uint16_t(s);
  }
  int read(Bits& in) const {
    int code = 0, first = 0, index = 0;
    for (std::size_t length = 1; length < 16; ++length) {
      code |= int(in.take(1));
      const int n = count[length];
      if (code - first < n) return symbols[std::size_t(index + code - first)];
      index += n;
      first = (first + n) << 1;
      code <<= 1;
    }
    in.ok = false;
    return 0;
  }
};

constexpr std::uint16_t length_base[] = {3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27,
                                         31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
constexpr std::uint8_t length_extra[] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
                                         2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
constexpr std::uint16_t far_base[] = {1,   2,   3,   4,   5,   7,    9,    13,   17,   25,
                                      33,  49,  65,  97,  129, 193,  257,  385,  513,  769,
                                      1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
constexpr std::uint8_t far_extra[] = {0, 0, 0, 0, 1, 1, 2, 2,  3,  3,  4,  4,  5,  5,  6,
                                      6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};

std::vector<std::uint8_t> fixed_lengths() {
  std::vector<std::uint8_t> l(288, 8);
  std::fill(l.begin() + 144, l.begin() + 256, std::uint8_t(9));
  std::fill(l.begin() + 256, l.begin() + 280, std::uint8_t(7));
  return l;
}

/// Unpack, stopping at `most` bytes: the file says how big its picture is, and one that unpacks to
/// more is not to be believed.
std::optional<std::string> unpack(std::string_view packed, std::size_t most) {
  if (packed.size() < 6 || (packed[0] & 15) != 8) return std::nullopt;
  Bits in{packed.substr(2)};
  std::string out;
  out.reserve(most);
  bool last = false;
  while (!last && in.ok) {
    last = in.take(1) != 0;
    const std::uint32_t kind = in.take(2);
    if (kind == 0) {
      in.take(in.count % 8);
      const std::uint32_t n = in.take(16);
      in.take(16);
      for (std::uint32_t i = 0; i < n && in.ok; ++i) out.push_back(char(in.take(8)));
    } else if (kind == 1 || kind == 2) {
      std::vector<std::uint8_t> letters = fixed_lengths(), far(30, 5);
      if (kind == 2) {
        const std::size_t n_letters = in.take(5) + 257, n_far = in.take(5) + 1, n = in.take(4) + 4;
        static constexpr std::uint8_t order[] = {16, 17, 18, 0, 8,  7, 9,  6, 10, 5,
                                                 11, 4,  12, 3, 13, 2, 14, 1, 15};
        std::vector<std::uint8_t> lengths(19, 0);
        for (std::size_t i = 0; i < n; ++i) lengths[order[i]] = std::uint8_t(in.take(3));
        const Codes meta(lengths);
        std::vector<std::uint8_t> all;
        while (all.size() < n_letters + n_far && in.ok) {
          const int s = meta.read(in);
          if (s < 16) {
            all.push_back(std::uint8_t(s));
          } else {
            const std::uint8_t again = s == 16 && !all.empty() ? all.back() : 0;
            const std::uint32_t times =
                s == 16 ? 3 + in.take(2) : s == 17 ? 3 + in.take(3) : 11 + in.take(7);
            all.insert(all.end(), times, again);
          }
        }
        if (all.size() != n_letters + n_far) return std::nullopt;
        letters.assign(all.begin(), all.begin() + std::ptrdiff_t(n_letters));
        far.assign(all.begin() + std::ptrdiff_t(n_letters), all.end());
      }
      const Codes letter(letters), distance(far);
      while (in.ok) {
        const int s = letter.read(in);
        if (s == 256) break;
        if (s < 256) {
          out.push_back(char(s));
        } else {
          if (s > 285) return std::nullopt;
          const std::size_t i = std::size_t(s - 257);
          const std::size_t n = length_base[i] + in.take(length_extra[i]);
          const int d = distance.read(in);
          if (d > 29) return std::nullopt;
          const std::size_t back = far_base[d] + in.take(far_extra[d]);
          if (back > out.size()) return std::nullopt;
          for (std::size_t k = 0; k < n; ++k) out.push_back(out[out.size() - back]);
        }
        if (out.size() > most) return std::nullopt;
      }
    } else {
      return std::nullopt;
    }
    if (out.size() > most) return std::nullopt;
  }
  if (!in.ok) return std::nullopt;
  return out;
}

// ---- packing ----

struct Writer {
  std::string out;
  std::uint64_t held = 0;
  int count = 0;

  void put(std::uint32_t v, int n) {
    held |= std::uint64_t(v) << count;
    count += n;
    while (count >= 8) {
      out.push_back(char(held & 255));
      held >>= 8;
      count -= 8;
    }
  }
  void code(std::uint32_t v, int n) { // codes are written from their top bit
    std::uint32_t turned = 0;
    for (int i = 0; i < n; ++i) turned |= ((v >> i) & 1) << (n - 1 - i);
    put(turned, n);
  }
  void letter(std::uint32_t s) {
    if (s < 144) {
      code(0x30 + s, 8);
    } else if (s < 256) {
      code(0x190 + s - 144, 9);
    } else if (s < 280) {
      code(s - 256, 7);
    } else {
      code(0xC0 + s - 280, 8);
    }
  }
};

/// One block of the fixed codes, matching against the last place each three bytes were seen.
/// Pictures of a screen are mostly rows like the one above, which this finds.
std::string pack(std::string_view in) {
  Writer w;
  w.out = "\x78\x01";
  w.put(1, 1);
  w.put(1, 2);
  std::vector<std::int64_t> seen(1 << 15, -1);
  for (std::size_t at = 0; at < in.size();) {
    std::size_t best = 0, back = 0;
    if (at + 3 <= in.size()) {
      std::uint32_t three = 0;
      std::memcpy(&three, in.data() + at, 3);
      std::int64_t& slot = seen[(three * 2654435761u) >> 17];
      if (slot >= 0 && at - std::size_t(slot) <= 32768) {
        const std::size_t from = std::size_t(slot);
        while (best < 258 && at + best < in.size() && in[from + best] == in[at + best]) ++best;
        back = at - from;
      }
      slot = std::int64_t(at);
    }
    if (best < 4) {
      w.letter(std::uint8_t(in[at++]));
      continue;
    }
    const auto l = std::size_t(std::upper_bound(std::begin(length_base), std::end(length_base),
                                                best) - std::begin(length_base) - 1);
    w.letter(std::uint32_t(257 + l));
    w.put(std::uint32_t(best - length_base[l]), length_extra[l]);
    const auto d = std::size_t(std::upper_bound(std::begin(far_base), std::end(far_base), back) -
                               std::begin(far_base) - 1);
    w.code(std::uint32_t(d), 5);
    w.put(std::uint32_t(back - far_base[d]), far_extra[d]);
    at += best;
  }
  w.letter(256);
  w.put(0, 7);
  std::uint32_t a = 1, b = 0;
  for (const char c : in) {
    a = (a + std::uint8_t(c)) % 65521;
    b = (b + a) % 65521;
  }
  for (const std::uint32_t v : {b >> 8, b, a >> 8, a}) w.out.push_back(char(v & 255));
  return w.out;
}

std::uint32_t checksum(std::string_view bytes) {
  static const auto table = [] {
    std::array<std::uint32_t, 256> t{};
    for (std::uint32_t i = 0; i < 256; ++i) {
      std::uint32_t c = i;
      for (int k = 0; k < 8; ++k) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
      t[i] = c;
    }
    return t;
  }();
  std::uint32_t c = 0xFFFFFFFFu;
  for (const char b : bytes) c = table[(c ^ std::uint8_t(b)) & 255] ^ (c >> 8);
  return ~c;
}

int nearest(int a, int b, int c) {
  const int p = a + b - c, pa = std::abs(p - a), pb = std::abs(p - b), pc = std::abs(p - c);
  return pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
}

} // namespace

std::optional<std::pair<int, int>> png_size(std::string_view bytes) {
  if (bytes.size() < 33 || !bytes.starts_with(signature)) return std::nullopt;
  const std::uint32_t w = big(bytes, 16), h = big(bytes, 20);
  if (w == 0 || h == 0 || w > 16384 || h > 16384) return std::nullopt;
  return std::pair{int(w), int(h)};
}

std::optional<Bitmap> read_png(std::string_view bytes) {
  const auto size = png_size(bytes);
  if (!size) return std::nullopt;
  const int depth = bytes[24], color = bytes[25];
  if (bytes[28] != 0) return std::nullopt; // interlaced
  const int channels = color == 0 || color == 3 ? 1 : color == 2 ? 3 : color == 4 ? 2 : color == 6 ? 4 : 0;
  if (channels == 0 || (depth != 1 && depth != 2 && depth != 4 && depth != 8 && depth != 16))
    return std::nullopt;

  std::string packed;
  std::string_view palette, clear;
  for (std::size_t at = 8; at + 12 <= bytes.size();) {
    const std::size_t n = big(bytes, at);
    if (n > bytes.size() - at - 12) return std::nullopt;
    const std::string_view tag = bytes.substr(at + 4, 4), body = bytes.substr(at + 8, n);
    if (tag == "IDAT") packed += body;
    if (tag == "PLTE") palette = body;
    if (tag == "tRNS") clear = body;
    if (tag == "IEND") break;
    at += n + 12;
  }

  const std::size_t row = (std::size_t(size->first) * std::size_t(channels * depth) + 7) / 8;
  const std::size_t step = std::size_t(std::max(1, channels * depth / 8));
  auto raw = unpack(packed, (row + 1) * std::size_t(size->second));
  if (!raw || raw->size() < (row + 1) * std::size_t(size->second)) return std::nullopt;

  Bitmap out(size->first, size->second);
  std::vector<std::uint8_t> before(row, 0), line(row, 0);
  for (int y = 0; y < out.height; ++y) {
    const std::size_t from = std::size_t(y) * (row + 1);
    const int filter = (*raw)[from];
    for (std::size_t i = 0; i < row; ++i) {
      const int a = i >= step ? line[i - step] : 0, b = before[i],
                c = i >= step ? before[i - step] : 0;
      const int guess = filter == 1   ? a
                        : filter == 2 ? b
                        : filter == 3 ? (a + b) / 2
                        : filter == 4 ? nearest(a, b, c)
                                      : 0;
      line[i] = std::uint8_t(std::uint8_t((*raw)[from + 1 + i]) + guess);
    }
    for (int x = 0; x < out.width; ++x) {
      const auto sample = [&](int channel) -> int {
        const std::size_t i = std::size_t(x) * std::size_t(channels) + std::size_t(channel);
        if (depth == 8) return line[i];
        if (depth == 16) return line[i * 2];
        const std::size_t bit = i * std::size_t(depth);
        return (line[bit / 8] >> (8 - depth - int(bit % 8))) & ((1 << depth) - 1);
      };
      std::uint8_t* p = &out.pixels[(std::size_t(y) * std::size_t(out.width) + std::size_t(x)) * 4];
      p[3] = 255;
      if (color == 3) {
        const std::size_t i = std::size_t(sample(0));
        for (std::size_t k = 0; k < 3; ++k)
          p[k] = i * 3 + k < palette.size() ? std::uint8_t(palette[i * 3 + k]) : 0;
        if (i < clear.size()) p[3] = std::uint8_t(clear[i]);
      } else if (channels <= 2) {
        const int most = depth < 8 ? (1 << depth) - 1 : 255;
        p[0] = p[1] = p[2] = std::uint8_t(sample(0) * 255 / most);
        if (channels == 2) p[3] = std::uint8_t(sample(1));
      } else {
        for (int k = 0; k < channels; ++k) p[k] = std::uint8_t(sample(k));
      }
    }
    std::swap(before, line);
  }
  return out;
}

std::string write_png(const Bitmap& picture) {
  std::string raw;
  const std::size_t row = std::size_t(picture.width) * 4;
  raw.reserve((row + 1) * std::size_t(picture.height));
  for (int y = 0; y < picture.height; ++y) {
    raw.push_back(y ? 2 : 0); // as what it differs by from the row above
    const std::uint8_t* line = picture.pixels.data() + std::size_t(y) * row;
    for (std::size_t i = 0; i < row; ++i)
      raw.push_back(char(std::uint8_t(line[i] - (y ? line[i - row + 0] : 0))));
  }
  std::string out(signature);
  const auto number = [](std::uint32_t v) {
    return std::string{char(v >> 24), char((v >> 16) & 255), char((v >> 8) & 255), char(v & 255)};
  };
  const auto chunk = [&](std::string_view tag, const std::string& body) {
    const std::string tagged = std::string(tag) + body;
    out += number(std::uint32_t(body.size())) + tagged + number(checksum(tagged));
  };
  chunk("IHDR", number(std::uint32_t(picture.width)) + number(std::uint32_t(picture.height)) +
                    std::string{8, 6, 0, 0, 0});
  chunk("IDAT", pack(raw));
  chunk("IEND", "");
  return out;
}

} // namespace zen
