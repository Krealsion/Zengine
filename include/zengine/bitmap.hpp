#pragma once

// A picture held as pixels, and PNG files read and written.

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace zen {

struct Bitmap {
  int width = 0;
  int height = 0;
  std::vector<std::uint8_t> pixels; ///< red, green, blue, alpha; rows from the top

  Bitmap() = default;
  Bitmap(int width_, int height_)
      : width(width_), height(height_),
        pixels(std::size_t(width_) * std::size_t(height_) * 4) {}
};

/// The picture in a PNG file's bytes, or nothing when they are not one this can read. It reads
/// every kind of PNG except the interlaced; one with sixteen bits to a channel comes out with
/// eight, and one colour marked clear in a picture without a palette comes out solid.
std::optional<Bitmap> read_png(std::string_view bytes);
/// A PNG file's bytes.
std::string write_png(const Bitmap& picture);
/// Only its size, read from the first few bytes.
std::optional<std::pair<int, int>> png_size(std::string_view bytes);

} // namespace zen
