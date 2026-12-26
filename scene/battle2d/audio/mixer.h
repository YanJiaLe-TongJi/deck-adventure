#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <utility>
#include <vector>

namespace duel {
enum class Sound { Swing, Slash, Heavy, Enemy, Block, Guard, Break, Defeat, Magic,
                   DragonRoar, Inhale, Flame, IceForm, IceRush, IceBreak };

// Identical PCM for the game and the frame-accurate recorder. All lengths
// below are in seconds. No disk access, RNG from the game, or sampled assets.
namespace audio {
constexpr int kRate = 48000;
constexpr int kSounds = int(Sound::IceBreak) + 1;

struct Cue {
  Sound sound;
  float pan, gain;
  unsigned variant;
};

namespace detail {
using Clip = std::vector<float>;
constexpr float tau = 6.28318530718f;

// Render each timbre once, off the game thread. Rings are banks of
// inharmonic modes, thumps use a short falling pitch envelope. Noise goes
// through a swept band-pass to put the blade edge above the body impact.
class VoiceBuilder {
 public:
  VoiceBuilder(float length, unsigned seed)
      : samples_(int(length * kRate)), seed_(seed) {}

  void Tone(float at, float hz, float level, float decay,
            float drop = 0, float attack = .00035f) {
    const float w = tau * hz / kRate;
    const float release = std::exp(-1.f / (kRate * decay));
    const float pitch_decay = std::exp(-1.f / (kRate * .012f));
    const float rise = 1.f / (attack * kRate);
    float phase = 0, env = 0;
    for (int i = int(at * kRate); i < int(samples_.size()) && level > .00005f; ++i) {
      env = std::min(env + rise, 1.f);
      phase += w * (1.f + drop);
      samples_[i] += std::sin(phase) * env * level;
      level *= release;
      drop *= pitch_decay;
    }
  }

  void Air(float at, float from, float to, float level, float attack, float decay,
           float q = 1.f) {
    const float fall = std::exp(-1.f / (kRate * decay));
    const float sweep = std::exp(-1.f / (kRate * (.008f + attack + decay * .5f)));
    const float rise = 1.f / (attack * kRate);
    float y = 0, z = 0, env = 0;
    float b0 = 0, a1 = 0, a2 = 0;
    const int start = int(at * kRate);
    for (int i = start; i < int(samples_.size()) && level > .00005f; ++i) {
      if ((i - start) % 16 == 0) {
        const float w = tau * from / kRate;
        const float alpha = std::sin(w) / (2.f * q);
        b0 = alpha / (1.f + alpha);
        a1 = 2.f * std::cos(w) / (1.f + alpha);
        a2 = (1.f - alpha) / (1.f + alpha);
      }
      from = to + (from - to) * sweep;
      seed_ ^= seed_ << 13;
      seed_ ^= seed_ >> 17;
      seed_ ^= seed_ << 5;
      const float white = float(seed_ >> 8) / 8388608.f - 1.f;
      const float bp = b0 * white + y;
      y = a1 * bp + z;
      z = -b0 * white - a2 * bp;
      samples_[i] += bp * env * level;
      if (env < 1.f) env = std::min(env + rise, 1.f);
      else level *= fall;
    }
  }

  void Steel(float at, float hz, float amp, float decay) {
    Tone(at, hz, amp, decay);
    Tone(at, hz * 1.527f, amp * .65f, decay * .62f);
    Tone(at, hz * 2.733f, amp * .34f, decay * .41f);
    Tone(at, hz * 3.983f, amp * .20f, decay * .22f);
  }

  void Weight(float at, float root, float amp) {
    Tone(at, root, amp, .061f, 2.95f, .003f);
    Tone(at, root * 1.87f, .38f * amp, .033f, 1.7f);
    Air(at, 510, 103, 4.4f * amp, .002f, .046f, .64f);
  }

  Clip Finish(float peak) {
    // A short early reflection, DC filter and rounded transients. Fade
    // tails to zero so even a pitch-shifted last sample cannot pop.
    float last = 0, hp = 0, high = .0001f;
    const int n = int(samples_.size());
    for (int i = 0; i < n; ++i) {
      float x = samples_[i];
      if (i >= 811) x += .107f * samples_[i-811];
      if (i >= 1967) x -= .075f * samples_[i-1967];
      hp = .9968f * hp + x - last;
      last = x;
      samples_[i] = std::tanh(hp * 1.24f) * std::min(1.f, (n - 1 - i) / 768.f);
      high = std::max(high, std::abs(samples_[i]));
    }
    for (float& x : samples_) x *= peak / high;
    return std::move(samples_);
  }

 private:
  Clip samples_;
  unsigned seed_;
};

inline Clip Make(Sound sound) {
  const float lengths[] = {.21f, .32f, .49f, .36f, .48f, .50f, .55f, .71f, .62f,
                           1.42f, .93f, .71f, 1.18f, .79f, .86f};
  static_assert(int(sizeof(lengths) / sizeof(float)) == kSounds);
  VoiceBuilder b(lengths[int(sound)], 0xa8c1035bu + int(sound) * 1031u);
  switch (sound) {
    case Sound::Swing:
      b.Air(0, 1740, 251, 1.65f, .058f, .022f, .74f);
      b.Air(.019f, 5500, 578, .68f, .034f, .028f);
      b.Air(.033f, 1000, 124, 3.7f, .034f, .029f, 1.62f);
      b.Air(.010f, 3350, 510, 1.34f, .036f, .019f, 6.2f);
      b.Air(.015f, 582, 106, 3.44f, .052f, .031f, 2.4f);
      return b.Finish(.72f);
    case Sound::Slash:
      b.Air(0, 9000, 1200, 1.94f, .0005f, .010f, .68f);
      b.Air(.004f, 3400, 395, 1.56f, .003f, .033f, .88f);
      b.Air(.019f, 7200, 510, .92f, .001f, .017f);
      b.Weight(.002f, 94, .64f);
      b.Steel(.001f, 1741, .34f, .062f);
      b.Steel(.009f, 2931, .098f, .068f);
      b.Air(.008f, 9820, 1460, 1.13f, .019f, .040f, 5.2f);
      b.Steel(.010f, 981, .13f, .027f);
      b.Tone(.014f, 616, .18f, .016f, 2.2f);
      return b.Finish(.96f);
    case Sound::Heavy:
      b.Air(0, 5675, 790, 2.37f, .001f, .013f, .54f);
      b.Air(.022f, 3200, 420, 1.59f, .001f, .048f);
      b.Air(.038f, 770, 82, 3.04f, .005f, .074f, .86f);
      b.Weight(.001f, 65, 1.f);
      b.Tone(.026f, 50, .45f, .09f, 1.52f, .006f);
      b.Steel(0, 1103, .35f, .067f);
      b.Steel(.019f, 592, .22f, .037f);
      b.Steel(.007f, 1764, .18f, .099f);
      b.Air(.013f, 9210, 1180, 1.63f, .010f, .050f, 3.8f);
      return b.Finish(.98f);
    case Sound::Enemy:
      b.Weight(.002f, 82, .87f);
      b.Air(0, 4300, 880, 1.76f, .0006f, .013f, .81f);
      b.Air(.008f, 1530, 345, 1.84f, .001f, .029f, .58f);
      b.Air(.025f, 3790, 496, .74f, .001f, .023f);
      b.Steel(.001f, 416, .44f, .025f);
      b.Tone(.021f, 183, .37f, .029f, 1.2f);
      b.Air(.029f, 2030, 198, 2.12f, .006f, .047f, .75f);
      b.Tone(.011f, 211, .21f, .038f, .89f);
      return b.Finish(.94f);
    case Sound::Block:
      b.Weight(.002f, 128, .38f);
      b.Air(0, 6400, 1150, 1.73f, .0005f, .014f, .78f);
      b.Steel(0, 751, .44f, .086f);
      b.Steel(.003f, 1627, .28f, .071f);
      b.Steel(.020f, 2209, .16f, .057f);
      b.Air(.022f, 4820, 890, .56f, .007f, .030f, 2.8f);
      b.Steel(.017f, 1189, .19f, .072f);
      return b.Finish(.85f);
    case Sound::Guard:
      b.Air(0, 421, 1933, 1.f, .031f, .026f);
      b.Steel(.014f, 524, .15f, .042f);
      b.Weight(.057f, 105, .53f);
      b.Air(.055f, 3800, 650, 1.61f, .001f, .019f);
      b.Steel(.056f, 787, .30f, .066f);
      b.Tone(.072f, 1569, .08f, .118f, 0, .014f);
      b.Tone(.084f, 1177, .096f, .098f, 0, .010f);
      return b.Finish(.83f);
    case Sound::Break:
      b.Air(0, 5100, 1420, 1.52f, .001f, .024f);
      b.Weight(.003f, 113, .48f);
      for (int i = 0; i < 12; i++) {
        const float t = .009f + i * (.0052f + i * .00143f);
        const float p = 1.f - .066f * i;
        b.Air(t, 7400, 1370, 1.13f * p, .0004f, .009f);
        b.Steel(t, float(1297 + (i * 1181) % 2137), .23f * p, .023f + .005f * i);
      }
      return b.Finish(.89f);
    case Sound::Defeat:
      b.Weight(0, 79, .60f);
      b.Air(.006f, 2300, 110, 1.7f, .025f, .11f);
      b.Tone(.050f, 54, .46f, .109f, 3.7f, .03f);
      b.Air(.12f, 4150, 341, .67f, .003f, .056f);
      b.Weight(.135f, 66, .68f);
      b.Steel(.139f, 651, .23f, .086f);
      return b.Finish(.90f);
    case Sound::Magic:
      b.Air(0, 390, 2854, .81f, .037f, .072f);
      b.Tone(.026f, 262, .22f, .102f, 0, .011f);
      for (int i = 0; i < 3; ++i) {
        const float t = .023f + i * .041f;
        const float hz = i == 0 ? 784.f : i == 1 ? 1046.f : 1568.f;
        b.Tone(t, hz, .24f, .101f, 0, .005f);
        b.Tone(t, hz * 2.007f, .11f, .069f, 0, .003f);
        b.Tone(t + .03f, hz * .501f, .091f, .124f, 0, .024f);
      }
      return b.Finish(.68f);
    case Sound::DragonRoar:
      b.Weight(.03f, 49, .73f);
      b.Air(.02f, 185, 84, 4.1f, .15f, .30f, .78f);
      b.Air(.08f, 887, 199, 1.75f, .12f, .28f, 1.21f);
      for (int i = 0; i < 16; ++i) {
        float at = .051f + i * .038f + i * i * .00122f;
        float amp = std::sin((i + 1) * .183f);
        b.Air(at, 477 - 9 * i, 113, 2.4f * amp, .011f, .049f, 1.5f);
        b.Tone(at, 84 - 2.1f * i, .39f * amp, .053f, .44f, .004f);
        b.Air(at, 1370, 530, .86f * amp, .012f, .031f, 2.05f);
      }
      return b.Finish(.88f);
    case Sound::Inhale:
      b.Air(0, 138, 1520, 2.7f, .37f, .11f, 1.08f);
      b.Air(.07f, 340, 3400, 1.02f, .32f, .062f, .82f);
      b.Tone(.03f, 83, .57f, .37f, -.38f, .21f);
      b.Tone(.08f, 165, .29f, .29f, -.22f, .23f);
      return b.Finish(.72f);
    case Sound::IceForm:
      b.Air(0, 191, 1630, 2.32f, .37f, .13f, .93f);
      b.Tone(.017f, 76, .51f, .41f, -.35f, .11f);
      for (int i = 0; i < 6; ++i)
        b.Steel(.066f + i * .086f, 588.f + i * 177, .19f, .14f);
      return b.Finish(.72f);
    case Sound::IceRush:
      b.Air(0, 3180, 74, 4.2f, .056f, .19f, .74f);
      b.Weight(.084f, 45, .94f);
      b.Tone(.078f, 64, .5f, .147f, 1.84f, .003f);
      for (int i = 0; i < 9; ++i)
        b.Air(.092f + .029f * i, 4720, 650, .91f, .001f, .029f);
      return b.Finish(.93f);
    case Sound::IceBreak:
      b.Weight(0, 113, .78f);
      b.Air(0, 4410, 1429, 2.77f, .002f, .067f, .89f);
      for (int i = 0; i < 17; ++i) {
        float t = .009f + i * i * .00143f;
        float hz = 1114.f + (i * 1277) % 2213;
        b.Steel(t, hz, .19f / (1.f + i * .137f), .084f);
        b.Air(t, 3873, 675, .7f, .001f, .015f);
      }
      return b.Finish(.88f);
    case Sound::Flame:
      b.Air(0, 220, 97, 4.9f, .053f, .154f, .59f);
      b.Air(.012f, 1290, 283, 2.65f, .023f, .145f, .82f);
      b.Air(.034f, 5440, 840, 1.23f, .041f, .13f, .82f);
      b.Weight(.066f, 51, .81f);
      for (int i = 0; i < 6; ++i)
        b.Air(.066f + i * .037f, 4811, 620, .89f, .0008f, .016f);
      return b.Finish(.9f);
  }
  return {};
}

inline int16_t Output(float x) {
  const float excess = std::max(0.f, std::abs(x) - .68f);
  if (excess > 0) x = std::copysign(.68f + .30f * excess / (.30f + excess), x);
  return int16_t(x * 32767.f);
}
}  // namespace detail

class Mixer {
 public:
  Mixer() {
    for (int i = 0; i < kSounds; ++i) bank_[i] = detail::Make(Sound(i));
  }
  Mixer(const Mixer&) = delete;
  Mixer& operator=(const Mixer&) = delete;
  void Reset() { voices_.fill({}); }
  bool Busy() const {
    for (const auto& v : voices_) if (v.clip) return true;
    return false;
  }
  void Fire(const Cue& cue) {
    const int id = int(cue.sound);
    if (id < 0 || id >= kSounds || !(cue.gain > 0) || !std::isfinite(cue.pan)) return;
    // Only steal a voice on an exceptionally crowded frame. Prefer old tails.
    auto* chosen = &voices_[0];
    for (auto& v : voices_) {
      if (!v.clip) { chosen = &v; break; }
      if (v.pos > chosen->pos) chosen = &v;
    }
    constexpr float pitch[] = {1, .951f, 1.040f, .979f, 1.023f, .926f, 1.069f, .994f};
    const float pan = .40f * std::clamp(cue.pan, -1.f, 1.f);
    const float gain = std::min(cue.gain, 1.2f);
    *chosen = {&bank_[id], 0, pitch[cue.variant % 8],
               gain * std::sqrt(.5f - pan), gain * std::sqrt(.5f + pan)};
  }

  // No allocations or platform calls during mixing. Preserve fractional
  // position across device buffers and across offline video frame boundaries.
  void Render(int16_t* pcm, int frames) {
    for (int i = 0; i < frames; ++i) {
      float l = 0, r = 0;
      for (auto& v : voices_) {
        if (!v.clip) continue;
        const auto& data = *v.clip;
        const int at = int(v.pos);
        const float x = data[at] + (data[at+1] - data[at]) * (v.pos - at);
        l += x * v.left;
        r += x * v.right;
        v.pos += v.step;
        if (v.pos >= float(data.size() - 1)) v.clip = nullptr;
      }
      pcm[2*i] = detail::Output(l);
      pcm[2*i+1] = detail::Output(r);
    }
  }

 private:
  struct Voice {
    const detail::Clip* clip = nullptr;
    float pos = 0, step = 0, left = 0, right = 0;
  };
  std::array<detail::Clip, kSounds> bank_;
  std::array<Voice, 24> voices_{};
};
}  // namespace audio
}  // namespace duel
