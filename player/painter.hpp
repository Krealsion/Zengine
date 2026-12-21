#pragma once

// Draws a game's marks with SDL. Every shape becomes triangles whose outermost ones fade to
// nothing over one pixel, which is what makes edges smooth on any renderer SDL has, and letters
// come from one texture holding every glyph drawn so far.

#include <zengine/bitmap.hpp>
#include <zengine/graphics.hpp>

#include <SDL3/SDL.h>

#include <map>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace zen {

class Painter {
public:
  explicit Painter(SDL_Renderer* renderer);
  ~Painter();
  Painter(const Painter&) = delete;
  Painter& operator=(const Painter&) = delete;

  /// Draw marks made for a surface of the game's own size, placed in the window by `view` and cut
  /// off at `pane`.
  void paint(const std::vector<Mark>& marks, const Placement& view, const Rectangle& pane,
             Assets& assets, bool pixelated);
  /// Read pictures again: their files changed.
  void forget_pictures();
  /// What could not be drawn since the last call, and why.
  std::vector<std::string> complaints() { return std::exchange(_complaints, {}); }
  /// How many triangles the last frame came to.
  std::size_t triangles() const { return _drawn; }
  /// A new frame: what was not drawn for a while of the patterns and shaders made is let go.
  void new_frame();

private:
  struct Cell {
    float u, v; ///< its corner in the atlas, in pixels
    int width, height, left, top;
    bool coloured = false; ///< drawn in its own colours, not the text's
  };
  struct Outline {
    std::vector<Vector2> points;
    std::vector<Vector2> out; ///< which way is outward at each point
  };

  void fill(const Mark& m, const Placement& at);
  void stroke(const Mark& m, const Placement& at);
  void oval(const Mark& m, const Placement& at);
  void ring(const Mark& m, const Placement& at);
  void line(const Mark& m, const Placement& at);
  void shape(const Mark& m, const Placement& at);
  void text(const Mark& m, const Placement& at, Assets& assets);
  void image(const Mark& m, const Placement& at, Assets& assets, bool pixelated);
  void pattern(const Mark& m, const Placement& at);
  void shade(const Mark& m, const Placement& at);
  /// One texture over the box, as an image is drawn.
  void cover(SDL_Texture* texture, const Mark& m, const Placement& at);

  void edge(const Outline& o, const Mark& m, double thick);
  Outline box_outline(const Rectangle& box, double rounded, const Placement& at) const;
  Outline oval_outline(const Rectangle& box, const Placement& at) const;
  /// Triangles between the outline moved out by `a` and by `b`.
  template <class A, class B>
  void band(const Outline& o, double a, double b, A&& ca, B&& cb);
  template <class ColorAt>
  void middle(const Outline& o, double inset, Vector2 center, SDL_FColor center_color, ColorAt&& c);

  void use(SDL_Texture* texture, bool glow);
  int vertex(Vector2 p, SDL_FColor c, float u, float v);
  int vertex(Vector2 p, SDL_FColor c) { return vertex(p, c, 1.5f, 1.5f); }
  void triangle(int a, int b, int c);
  void flush();
  /// `ink` reaches only a glyph in colours of its own whose layers are partly the text's colour.
  const Cell* glyph(const Font& font, char32_t c, double size, int shift, Color ink, char32_t next);
  void empty_atlas();

  SDL_Renderer* _renderer;
  SDL_Texture* _atlas = nullptr;
  SDL_Texture* _using = nullptr;
  bool _glow = false;
  int _atlas_size = 1024;
  int _pen_x = 0, _pen_y = 0, _row = 0;
  std::unordered_map<std::uint64_t, Cell> _cells;
  std::map<std::pair<std::uint64_t, std::uint32_t>, Cell> _inked; ///< glyphs in colour, by ink
  std::map<const Font*, std::pair<int, std::shared_ptr<const Font>>> _fonts;
  struct Picture {
    SDL_Texture* texture = nullptr;
    int width = 0, height = 0;
  };
  std::map<std::string, Picture> _pictures;
  std::vector<std::string> _complaints;
  /// A pattern's or a shader's pixels, made for a box of one size, kept while it is drawn.
  struct Made {
    SDL_Texture* texture = nullptr;
    std::shared_ptr<const Shader> shader; ///< null for a pattern, or a shader that cannot be read
    double drawn_at = -1;                 ///< the time its pixels were worked out for
    std::uint64_t frame = 0;              ///< the last frame it was drawn in
  };
  std::unordered_map<std::string, Made> _made;
  std::uint64_t _frame = 0;
  std::vector<SDL_Vertex> _vertices;
  std::vector<int> _indices;
  std::size_t _drawn = 0;
};

} // namespace zen
