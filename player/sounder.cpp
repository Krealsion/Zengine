#include "sounder.hpp"

#include <zengine/sound.hpp>
#include <zengine/types.hpp>

#include <algorithm>
#include <cmath>
#include <format>
#include <utility>

namespace zen {

namespace {
constexpr int rate = 48000;
constexpr std::size_t most_voices = 64;
} // namespace

Sounder::~Sounder() {
  if (_stream) SDL_DestroyAudioStream(_stream);
}

bool Sounder::open() {
  if (_stream || _failed || _silent) return _stream != nullptr;
  const SDL_AudioSpec spec{SDL_AUDIO_F32, 2, rate};
  _stream = SDL_OpenAudioDeviceStream(
      SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec,
      [](void* self, SDL_AudioStream* stream, int wanted, int) {
        std::vector<float> out(std::size_t(wanted) / sizeof(float));
        static_cast<Sounder*>(self)->mix(out.data(), int(out.size() / 2));
        SDL_PutAudioStreamData(stream, out.data(), int(out.size() * sizeof(float)));
      },
      this);
  if (_stream) SDL_ResumeAudioStreamDevice(_stream);
  _failed = _stream == nullptr; // no sound device: the game is played in silence
  return _stream != nullptr;
}

void Sounder::pause(bool paused) {
  if (_stream) paused ? SDL_PauseAudioStreamDevice(_stream) : SDL_ResumeAudioStreamDevice(_stream);
}

void Sounder::mix(float* out, int frames) {
  std::fill(out, out + frames * 2, 0.f);
  for (Voice& v : _voices) {
    const std::vector<float>& s = v.samples->left_right;
    const auto length = double(s.size() / 2);
    for (int i = 0; i < frames; ++i) {
      if (v.at >= length) {
        if (!v.loops || length < 1) break;
        v.at = std::fmod(v.at, length);
      }
      const auto a = std::size_t(v.at);
      const std::size_t b = a + 1 < s.size() / 2 ? a + 1 : v.loops ? 0 : a;
      const auto t = float(v.at - double(a));
      out[i * 2] += (s[a * 2] + (s[b * 2] - s[a * 2]) * t) * v.left;
      out[i * 2 + 1] += (s[a * 2 + 1] + (s[b * 2 + 1] - s[a * 2 + 1]) * t) * v.right;
      v.at += v.speed;
    }
  }
  std::erase_if(_voices, [](const Voice& v) {
    return !v.loops && v.at >= double(v.samples->left_right.size() / 2);
  });
  // Many loud sounds at once are pressed together smoothly instead of clipped.
  for (int i = 0; i < frames * 2; ++i) out[i] = std::tanh(out[i]);
}

std::shared_ptr<const Sounder::Samples> Sounder::load(const std::string& file, std::string& why) {
  if (_files.size() >= 1024 && !_files.contains(file)) _files.clear(); // names of what is not there are kept too
  auto [found, fresh] = _files.try_emplace(file);
  if (!fresh) return found->second;
  const auto bytes = _assets->read(file);
  if (!bytes) return why = "There is no sound called " + file + ".", nullptr;
  SDL_AudioSpec spec;
  Uint8* raw = nullptr;
  Uint32 size = 0;
  if (!SDL_LoadWAV_IO(SDL_IOFromConstMem(bytes->data(), bytes->size()), true, &spec, &raw, &size))
    return why = "The sound " + file + " could not be read (it has to be a .wav): " + SDL_GetError(), nullptr;
  const SDL_AudioSpec ours{SDL_AUDIO_F32, 2, rate};
  Uint8* made = nullptr;
  int made_size = 0;
  if (SDL_ConvertAudioSamples(&spec, raw, int(size), &ours, &made, &made_size)) {
    auto out = std::make_shared<Samples>();
    const auto* f = reinterpret_cast<const float*>(made);
    out->left_right.assign(f, f + made_size / int(sizeof(float)));
    found->second = std::move(out);
  }
  SDL_free(made);
  SDL_free(raw);
  return found->second;
}

std::shared_ptr<const Sounder::Samples> Sounder::synthesize(const msg::PlaySound& m) {
  auto out = std::make_shared<Samples>();
  const double seconds = std::clamp(m.seconds, 0.005, 10.0);
  const int frames = int(seconds * rate);
  out->left_right.resize(std::size_t(frames) * 2);
  double phase = 0;
  std::uint32_t noise = 0x9E3779B9u;
  float held = 0;
  for (int i = 0; i < frames; ++i) {
    const double t = double(i) / frames;
    const double pitch = std::clamp(m.from * std::pow(std::max(1.0, m.to) / std::max(1.0, m.from), t), 1.0, 16000.0);
    const double before = phase;
    phase = std::fmod(phase + pitch / rate, 1.0);
    double v = 0;
    switch (Tone::Wave(m.wave)) {
    case Tone::Wave::Square: v = phase < 0.5 ? 0.6 : -0.6; break;
    case Tone::Wave::Sine: v = std::sin(phase * 2 * pi); break;
    case Tone::Wave::Triangle: v = 4 * std::abs(phase - 0.5) - 1; break;
    case Tone::Wave::Saw: v = (2 * phase - 1) * 0.6; break;
    case Tone::Wave::Noise:
      if (phase < before) { // a new step of noise once each turn, so pitch still means something
        noise ^= noise << 13, noise ^= noise >> 17, noise ^= noise << 5;
        held = float(noise) / float(~0u) * 1.6f - 0.8f;
      }
      v = held;
      break;
    }
    // In over two thousandths of a second and out over the whole length, so it never clicks.
    const double loud = std::min(1.0, i / (rate * 0.002)) * (1 - t) * (1 - t);
    out->left_right[std::size_t(i) * 2] = out->left_right[std::size_t(i) * 2 + 1] = float(v * loud * 0.35);
  }
  return out;
}

void Sounder::on(const msg::PlaySound& m, loom::Mail& mail) {
  if (std::string why = play(m); !why.empty()) mail.send_to_role(role::conductor, msg::Note{std::move(why), true});
}

std::string Sounder::play(const msg::PlaySound& m) {
  const std::pair<const char*, double> numbers[] = {{"seconds", m.seconds}, {"pitch", m.pitch}, {"volume", m.volume},
                                                    {"side", m.side}, {"from", m.from}, {"to", m.to}};
  for (const auto& [name, number] : numbers) {
    if (std::isfinite(number)) continue;
    const std::string what = m.file.empty() ? std::string("A tone") : "The sound " + m.file;
    return std::format("{} was not played: its {} is {}.", what, name, number);
  }
  Voice v;
  std::string why;
  v.samples = m.file.empty() ? synthesize(m) : load(m.file, why);
  if (!v.samples || !open()) return why;
  v.speed = std::clamp(m.pitch, 0.05, 20.0);
  v.loops = m.loops;
  v.channel = m.channel;
  const double side = std::clamp(m.side, -1.0, 1.0), volume = std::clamp(m.volume, 0.0, 4.0);
  v.left = float(volume * std::min(1.0, 1 - side));
  v.right = float(volume * std::min(1.0, 1 + side));
  SDL_LockAudioStream(_stream);
  if (!v.channel.empty()) std::erase_if(_voices, [&](const Voice& o) { return o.channel == v.channel; });
  if (_voices.size() >= most_voices) _voices.erase(_voices.begin());
  _voices.push_back(std::move(v));
  SDL_UnlockAudioStream(_stream);
  return {};
}

void Sounder::on(const msg::StopSound& m, loom::Mail&) {
  if (!_stream) return;
  SDL_LockAudioStream(_stream);
  std::erase_if(_voices, [&](const Voice& v) { return m.channel.empty() || v.channel == m.channel; });
  SDL_UnlockAudioStream(_stream);
}

} // namespace zen
