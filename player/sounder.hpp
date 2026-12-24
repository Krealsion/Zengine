#pragma once

// The sound. A weave at "zengine.sound" that plays files and tones, as many at once as are asked
// for, and mixes them itself.

#include <zengine/assets.hpp>
#include <zengine/messages.hpp>

#include <SDL3/SDL.h>

#include <map>
#include <memory>
#include <vector>

namespace zen {

class Sounder : public loom::WeaveBase<Sounder, msg::Held, loom::Accept<msg::PlaySound, msg::StopSound>,
                                       loom::Emit<msg::Note>> {
public:
  Sounder(Assets* assets, bool silent) : _assets(assets), _silent(silent) {}
  ~Sounder() override;

  void on(const msg::PlaySound& m, loom::Mail& mail);
  void on(const msg::StopSound& m, loom::Mail& mail);
  /// As the first of them. Why it was not played, or nothing: a host of many games says whose sound it was.
  std::string play(const msg::PlaySound& m);

  /// Hold everything where it is, while the game stands still.
  void pause(bool paused);
  void forget_files() { _files.clear(); }
  /// Mix `frames` of stereo sound from what is playing. Public so a test can listen.
  void mix(float* out, int frames);

private:
  struct Samples {
    std::vector<float> left_right; ///< two a frame, 48,000 frames a second
  };
  struct Voice {
    std::shared_ptr<const Samples> samples;
    double at = 0, speed = 1;
    float left = 1, right = 1;
    bool loops = false;
    std::string channel;
  };
  std::shared_ptr<const Samples> load(const std::string& file, std::string& why);
  static std::shared_ptr<const Samples> synthesize(const msg::PlaySound& m);
  bool open();

  Assets* _assets;
  bool _silent, _failed = false;
  SDL_AudioStream* _stream = nullptr;
  std::map<std::string, std::shared_ptr<const Samples>> _files;
  std::vector<Voice> _voices; ///< touched only with the stream locked
};

} // namespace zen
