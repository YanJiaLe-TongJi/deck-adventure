#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <mmsystem.h>

#include <array>
#include <atomic>
#include <mutex>
#include <thread>

#include "mixer.h"

#ifdef _MSC_VER
#pragma comment(lib, "winmm.lib")
#endif

namespace duel {
// Arena owns this instance. All WinMM calls and synthesis happen on a
// worker. The game thread only posts small messages, even on a device error.
class Sfx {
 public:
  Sfx() = default;
  Sfx(const Sfx&) = delete;
  Sfx& operator=(const Sfx&) = delete;
  ~Sfx() {
    if (thread_.joinable()) {
      stop_ = true;
      SetEvent(wake_);
      thread_.join();
    }
    if (wake_) CloseHandle(wake_);
  }

  void Warmup() {
    if (muted_ || started_) return;
    started_ = true;
    wake_ = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!wake_) return;
    try {
      thread_ = std::thread([this] {
        Play();
        stop_ = true;
      });
    } catch (...) {
      // The game remains playable with no device or no spare threads.
      CloseHandle(wake_);
      wake_ = nullptr;
    }
  }

  void Fire(Sound kind, float pan, float gain, unsigned variant) {
    if (muted_ || stop_ || !(gain > 0)) return;
    Warmup();
    if (!wake_) return;
    {
      std::lock_guard<std::mutex> lock(mutex_);
      if (count_ == pending_.size()) return;
      pending_[count_++] = {kind, pan, gain, variant};
    }
    SetEvent(wake_);
  }

  void Reset() {
    if (!wake_) return;
    {
      std::lock_guard<std::mutex> lock(mutex_);
      count_ = 0;
      reset_ = true;
    }
    SetEvent(wake_);
  }

  void SetMuted(bool mute) {
    muted_ = mute;
    if (mute) Reset();
  }

 private:
  using Queue = std::array<audio::Cue, 64>;
  static constexpr int kFrames = 240;
  struct Buffer {
    WAVEHDR header{};
    int16_t pcm[kFrames * 2];
  };

  // The shared Windows mixer can batch completion events for 30 ms.
  // Reserve 40 ms while playing. In silence submit nothing, so the
  // next wind-up starts without waiting for a queue of empty buffers.
  struct Output {
    HWAVEOUT device = nullptr;
    std::array<Buffer, 8> ring{};
    size_t ready = 0;

    bool Open(HANDLE wake) {
      WAVEFORMATEX fmt{WAVE_FORMAT_PCM, 2, audio::kRate, 4 * audio::kRate, 4, 16, 0};
      if (waveOutOpen(&device, WAVE_MAPPER, &fmt, reinterpret_cast<DWORD_PTR>(wake),
                      0, CALLBACK_EVENT) != MMSYSERR_NOERROR) return false;
      for (auto& buf : ring) {
        auto& h = buf.header;
        h.lpData = reinterpret_cast<LPSTR>(buf.pcm);
        h.dwBufferLength = sizeof(buf.pcm);
        if (waveOutPrepareHeader(device, &h, sizeof(h)) != MMSYSERR_NOERROR) return false;
        ++ready;
      }
      return true;
    }
    ~Output() {
      if (!device) return;
      waveOutReset(device);
      for (size_t i = 0; i < ready; ++i)
        waveOutUnprepareHeader(device, &ring[i].header, sizeof(WAVEHDR));
      waveOutClose(device);
    }
  };

  void Play() noexcept {
    try {
      audio::Mixer mixer;
      Output output;
      if (stop_ || !output.Open(wake_)) return;
      size_t cursor = 0;
      while (!stop_) {
        if (WaitForSingleObject(wake_, INFINITE) != WAIT_OBJECT_0 || stop_) break;
        Queue local;
        size_t n;
        bool reset;
        {
          std::lock_guard<std::mutex> lock(mutex_);
          n = count_;
          std::copy_n(pending_.begin(), n, local.begin());
          count_ = 0;
          reset = reset_;
          reset_ = false;
        }
        if (reset) {
          waveOutReset(output.device);
          cursor = 0;
          mixer.Reset();
        }
        for (size_t i = 0; i < n; ++i) mixer.Fire(local[i]);
        while (mixer.Busy() && !stop_) {
          auto& buf = output.ring[cursor];
          if (buf.header.dwFlags & WHDR_INQUEUE) break;
          mixer.Render(buf.pcm, kFrames);
          if (waveOutWrite(output.device, &buf.header, sizeof(WAVEHDR)) != MMSYSERR_NOERROR)
            return;
          cursor = (cursor + 1) % output.ring.size();
        }
      }
    } catch (...) {
      // An allocation failure during sound-bank generation is non-fatal.
    }
  }

  bool started_ = false, muted_ = false;
  std::atomic<bool> stop_{false};
  HANDLE wake_ = nullptr;
  std::thread thread_;
  std::mutex mutex_;
  Queue pending_;
  size_t count_ = 0;
  bool reset_ = false;
};
}  // namespace duel
