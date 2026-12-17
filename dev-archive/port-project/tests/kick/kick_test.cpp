// tests/kick: the gesture kick's pure part (vr_kick_logic.h), C2-010. Build: clang++ -std=c++20 kick_test.cpp
#include <cstdio>
#include "../../src/vr_kick_logic.h"
static int fails = 0, n = 0;
static void check(bool ok, const char* what) { ++n; if (!ok) { ++fails; std::printf("FAIL %s\n", what); } }
// both hands fall `drop_m` over `ms` (one sample every 11 ms), right hand starting `lag_ms` later; returns kicks
static uint32_t Swing(float drop_l, float drop_r, int ms, int lag_ms, bool right_ok = true) {
  c2kick::Settings s; c2kick::Detector d;
  for (int t = 0; t <= 2000; t += 11) {
    auto y = [&](float drop, int start) { if (t < 500 + start) return 1.4f; if (t > 500 + start + ms) return 1.4f - drop; return 1.4f - drop * (t - 500 - start) / ms; };
    d.Step(y(drop_l, 0), true, y(drop_r, lag_ms), right_ok, t, s);
  }
  return d.kicks();
}
int main() {
  check(Swing(0.5f, 0.5f, 150, 0) == 1, "both hands 0.5 m down in 0.15 s (3.3 m/s) together = one kick");
  check(Swing(0.5f, 0.0f, 150, 0) == 0, "one hand alone never kicks");
  check(Swing(0.0f, 0.5f, 150, 0) == 0, "the other hand alone never kicks");
  check(Swing(0.2f, 0.2f, 400, 0) == 0, "a slow lowering (0.5 m/s) is not a kick");
  check(Swing(0.5f, 0.5f, 150, 400) == 0, "the hands 0.4 s apart are not together");
  check(Swing(0.5f, 0.5f, 150, 60) == 1, "60 ms apart still counts");
  check(Swing(0.5f, 0.5f, 150, 0, false) == 0, "a hand without tracking never counts");
  { c2kick::Settings s; c2kick::Detector d; bool down = false; int held = 0;
    for (int t = 0; t <= 1000; t += 11) { const float y = t < 500 ? 1.4f : t > 650 ? 0.9f : 1.4f - 0.5f * (t - 500) / 150.0f;
      down = d.Step(y, true, y, true, t, s); held += down ? 1 : 0; }
    check(d.kicks() == 1 && held >= 9 && held <= 12, "one swing = one press about 120 ms long"); }
  std::printf("%d of %d\n", n - fails, n);
  return fails ? 1 : 0;
}
