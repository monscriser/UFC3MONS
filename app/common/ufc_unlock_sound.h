#pragma once
// The short sound of an unlocked achievement (1.13), made here: three soft notes. Plays on its own thread, so opening
// the audio device never holds a frame.
#include <SDL3/SDL.h>
#include <cmath>
#include <numbers>
#include <thread>
#include <vector>

namespace ufc::achievements {
inline std::vector<float> UnlockSound(int rate) {
  std::vector<float> sound(size_t(rate) * 9 / 10);
  constexpr struct { float start, frequency; } notes[] = {{0.f, 587.33f}, {.09f, 880.f}, {.18f, 1174.66f}};
  for (size_t i = 0; i < sound.size(); ++i) {
    const float now = float(i) / float(rate);
    for (const auto& note : notes) {
      const float t = now - note.start;
      if (t <= 0) continue;
      const float phase = 2 * std::numbers::pi_v<float> * note.frequency * t;
      sound[i] += .09f * std::min(t / .006f, 1.f) * std::exp(-6.5f * t) * (std::sin(phase) + .25f * std::sin(2 * phase));
    }
    sound[i] *= std::min((.9f - now) / .05f, 1.f);
  }
  return sound;
}

inline void PlaySound() {
  std::thread([] {
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) return;
    const SDL_AudioSpec spec{SDL_AUDIO_F32, 1, 48000};
    if (auto* stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr)) {
      const auto sound = UnlockSound(spec.freq);
      SDL_PutAudioStreamData(stream, sound.data(), int(sound.size() * sizeof(float)));
      SDL_FlushAudioStream(stream);
      SDL_ResumeAudioStreamDevice(stream);
      SDL_Delay(1200);
      SDL_DestroyAudioStream(stream);
    }
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
  }).detach();
}
}  // namespace ufc::achievements
