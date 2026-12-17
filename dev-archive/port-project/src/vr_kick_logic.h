// vr_kick_logic.h -- Condemned 2 VR: the kick by a gesture, the pure part (2026-12-17, C2-010). No SDK; tests/kick/.
//
// Tefa, 2026-12-17, asked where the kick goes now that the right stick click runs: "swing both controllers down with
// force at the same time". So: both controllers moving DOWN faster than down_mps, the two within pair_ms of each
// other, = one kick (the pad's right stick click for pulse_ms). Then nothing for cooldown_ms, so one swing is one kick.
// One hand alone never kicks (a one-handed melee swing stays a swing). Speeds come from the controller samples' own
// heights (metres, OpenXR +Y up) and times.
#pragma once
#include <cstdint>

namespace c2kick {

struct Settings {
  float down_mps = 2.0f;      // each hand's downward speed must pass this (metres a second)
  int64_t pair_ms = 120;      // the two hands' fast moments this close together
  int64_t pulse_ms = 120;     // the kick button held this long
  int64_t cooldown_ms = 700;  // no second kick sooner than this after one
  float max_dt_s = 0.1f;      // two samples further apart than this give no speed (a stall, a pause)
};

class Detector {
 public:
  // One NEW controller sample (call only when the sample changed): both hands' heights (valid flags) and its time.
  // Returns true while the kick button is down.
  bool Step(float left_y, bool left_ok, float right_y, bool right_ok, int64_t now_ms, const Settings& s) {
    if (seen_) {
      const float dt = static_cast<float>(now_ms - last_ms_) * 0.001f;
      if (dt > 0.0f && dt <= s.max_dt_s) {
        if (left_ok && last_l_ok_ && (last_l_ - left_y) / dt >= s.down_mps) l_fast_ms_ = now_ms;
        if (right_ok && last_r_ok_ && (last_r_ - right_y) / dt >= s.down_mps) r_fast_ms_ = now_ms;
      }
    }
    seen_ = true;
    last_l_ = left_y; last_r_ = right_y; last_l_ok_ = left_ok; last_r_ok_ = right_ok; last_ms_ = now_ms;
    return Kicking(now_ms, s);
  }
  // Between samples (every pad read): true while the kick button is down; a kick starts when both hands were fast.
  bool Kicking(int64_t now_ms, const Settings& s) {
    const bool both = l_fast_ms_ >= 0 && r_fast_ms_ >= 0 && now_ms - l_fast_ms_ <= s.pair_ms && now_ms - r_fast_ms_ <= s.pair_ms;
    if (both && (kick_ms_ < 0 || now_ms - kick_ms_ >= s.cooldown_ms)) {
      kick_ms_ = now_ms;
      ++kicks_;
      l_fast_ms_ = r_fast_ms_ = -1;
    }
    return kick_ms_ >= 0 && now_ms - kick_ms_ < s.pulse_ms;
  }
  uint32_t kicks() const { return kicks_; }

 private:
  bool seen_ = false, last_l_ok_ = false, last_r_ok_ = false;
  float last_l_ = 0.0f, last_r_ = 0.0f;
  int64_t last_ms_ = 0, l_fast_ms_ = -1, r_fast_ms_ = -1, kick_ms_ = -1;
  uint32_t kicks_ = 0;
};

}  // namespace c2kick
