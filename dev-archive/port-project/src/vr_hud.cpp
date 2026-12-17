// vr_hud.cpp -- Condemned 2 VR: the HUD on a flat panel stuck to the view, as big as The Darkness's (2026-12-17, C2-009).
//
// Tefa, 2026-12-17: "hud needs to be on the flat screen stuck to my face and made as big as you did with the darkness".
// Head-stuck ON HIS WORD (the standing rule makes head-stuck things room screens unless he says otherwise; here he did).
//
// The game's half of SDK patch 18 (The Darkness's `sdk-patches/18-hud-draws-ask-the-game.patch`, same SDK copy): every
// draw asks dk_draw_ndc whether to change its NDC scale and offset. The Darkness's rule, taken over: every draw after the
// frame's LAST post-processing draw (one marker shader pair), up to the swap, is the HUD (the SDK's own screen-space
// copies, VTE 0x300, excepted). Condemned 2's marker pair is its own: found with the probe below (hudd.probe = 1, then
// hudd.dump: the kind that is THE last draw of nearly every frame), then set through hud.post ("VSHASH PSHASH", hex) or
// C2_HUD_POST.
//
// The panel: centred on straight ahead (the view is off-centre: the headset's tangents left / right / up / down, from
// dk_xr_eye_fov), 16:9, half-width hud.w as a tangent (0.55 = The Darkness's, about 58 degrees wide), at hud.pitch
// degrees (0 = eye level). No anchor, no hop: fixed to the view.
//
// Bridge: hudd.probe / hudd.dump / hudd.test / hudd.row / hudd.set (as The Darkness's), hud.on, hud.w, hud.pitch,
// hud.post, hud.draws. Off with C2_HUD_PANEL=0.  [compile-verified at most until it has run]

#include "generated/default/condemned2recomp_pch.h"

#include <rex/logging/macros.h>

extern "C" {
#include "bridge/bridge.h"
}

#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>

extern "C" int dk_xr_eye_fov(float t[4]);   // vr_head_pose.cpp

namespace {

// ---- the settings table ------------------------------------------------------------------------------------------
constexpr int kRows = 2048;
constexpr int kTail = 16;
constexpr float kTestScale = 0.5f;
constexpr uint32_t kDepthTestOn = 0x2u;       // RB_DEPTHCONTROL bit 1: z_enable
constexpr uint32_t kScreenSpaceVte = 0x300u;  // the SDK's own copies and clears: never the HUD, not counted in the tail
constexpr float kHudAspect = 16.0f / 9.0f;
constexpr float kDegToRad = 0.01745329252f;
constexpr float kDefaultHalfW = 0.55f;        // The Darkness's hud.w (about 29 degrees each way)

struct Row {
  uint64_t vs, ps;
  uint32_t vte, depth, color;
  uint64_t count;
  uint64_t tail;   // frames in which this kind was among the last kTail draws
  uint64_t last;   // frames in which it was THE last draw (not counting the SDK's screen-space copies)
};

std::mutex g_mu;
Row g_rows[kRows];
uint32_t g_rows_n = 0;
int g_ring[kTail];
int g_ring_n = 0;
uint64_t g_frames = 0;
char g_set[256] = "";
int32_t g_probe = 0, g_test = 0, g_row = -1;
uint32_t g_tested = 0;

int32_t g_panel = [] { const char* e = std::getenv("C2_HUD_PANEL"); return e ? std::atoi(e) : 1; }();
float g_half_w = kDefaultHalfW;
float g_pitch_deg = 0.0f;
char g_post[64] = "";            // hud.post: "VSHASH PSHASH" (hex), the frame's last post-processing draw
uint64_t g_post_vs = 0, g_post_ps = 0;
char g_post_parsed[64] = "";
char g_stop[64] = "";            // hud.stop: "VSHASH PSHASH", the draw that starts the NEXT tile's composite: the HUD ends
uint64_t g_stop_vs = 0, g_stop_ps = 0;
char g_stop_parsed[64] = "";
float g_tile_s[2] = {1.0f, 1.0f}, g_tile_o[2] = {0.0f, 0.0f};   // the marker's own NDC map = this tile's screen map
bool g_after_post = false;
uint32_t g_hud_draws = 0, g_post_seen = 0;
// hudd.seq N: record the ordered draws of the next N frames (swap to swap), logged as runs "row xcount" ([HUDSEQ]).
constexpr int kSeqMax = 4096;
int32_t g_seq_frames = 0;    // frames still to record (set by hudd.seq)
bool g_seq_on = false;       // recording the current frame
int g_seq[kSeqMax];
int g_seq_n = 0;
uint32_t g_seq_vte[kSeqMax];

void ParsePair(const char* text, char* parsed, uint64_t* vs_out, uint64_t* ps_out, const char* what) {
  if (std::strcmp(text, parsed) == 0) return;
  std::memcpy(parsed, text, 64);
  unsigned long long vs = 0, ps = 0;
  if (std::sscanf(text, "%llx %llx", &vs, &ps) == 2) { *vs_out = vs; *ps_out = ps; } else { *vs_out = *ps_out = 0; }
  REXGPU_INFO("[C2HUD] {}: vs {:016X} ps {:016X}", what, *vs_out, *ps_out);
}

void ParsePost() {   // with g_mu held; cheap, once a swap
  ParsePair(g_stop, g_stop_parsed, &g_stop_vs, &g_stop_ps, "the HUD ends at (the next tile's composite)");
  if (std::strcmp(g_post, g_post_parsed) == 0) return;
  std::memcpy(g_post_parsed, g_post, sizeof(g_post));
  unsigned long long vs = 0, ps = 0;
  if (std::sscanf(g_post, "%llx %llx", &vs, &ps) == 2) {
    g_post_vs = vs;
    g_post_ps = ps;
  } else {
    g_post_vs = g_post_ps = 0;
  }
  REXGPU_INFO("[C2HUD] marker draw (the frame's last post-processing draw): vs {:016X} ps {:016X}", g_post_vs,
              g_post_ps);
}

int FindOrAdd(uint64_t vs, uint64_t ps, uint32_t vte, uint32_t depth, uint32_t color) {   // with g_mu held
  for (uint32_t i = 0; i < g_rows_n; ++i) {
    const Row& r = g_rows[i];
    if (r.vs == vs && r.ps == ps && r.vte == vte && r.depth == depth && r.color == color) return static_cast<int>(i);
  }
  if (g_rows_n >= static_cast<uint32_t>(kRows)) return -1;
  g_rows[g_rows_n] = Row{vs, ps, vte, depth, color, 0, 0, 0};
  return static_cast<int>(g_rows_n++);
}

void Dump(int, const char**, bridge_reply*, void*) {
  std::lock_guard<std::mutex> lock(g_mu);
  REXGPU_INFO("[HUDDRAW] {} distinct draw kinds, {} frames (vertex / pixel shader, VTE_CNTL, DEPTHCONTROL, COLOR_INFO)",
              g_rows_n, g_frames);
  for (uint32_t i = 0; i < g_rows_n; ++i) {
    const Row& r = g_rows[i];
    if (r.tail == 0 && r.last == 0) continue;   // only the kinds that ever end a frame: the rest is the world
    REXGPU_INFO("[HUDDRAW] row {}: vs {:016X} ps {:016X} vte {:08X} depth {:08X} ({}) color {:08X} x{} tail {} last {}",
                i, r.vs, r.ps, r.vte, r.depth, (r.depth & kDepthTestOn) ? "z test" : "no z test", r.color, r.count,
                r.tail, r.last);
  }
}

void LogSeq() {   // with g_mu held
  std::string line;
  line.reserve(4096);
  int i = 0, part = 0;
  while (i < g_seq_n) {
    int j = i;
    while (j < g_seq_n && g_seq[j] == g_seq[i]) ++j;
    char b[48];
    std::snprintf(b, sizeof(b), "%d%s x%d, ", g_seq[i], g_seq_vte[i] == kScreenSpaceVte ? "s" : "", j - i);
    line += b;
    if (line.size() > 900) { REXGPU_INFO("[HUDSEQ] {} draws, part {}: {}", g_seq_n, part++, line); line.clear(); }
    i = j;
  }
  REXGPU_INFO("[HUDSEQ] {} draws, part {} (end): {}", g_seq_n, part, line);
}

void Seq(int argc, const char** argv, bridge_reply*, void*) {
  std::lock_guard<std::mutex> lock(g_mu);
  g_seq_frames = argc > 1 ? std::atoi(argv[1]) : 1;
  g_probe = 1;
}

bool InSet(int row) {   // hudd.set: "12,40,41"
  const char* p = g_set;
  while (*p) {
    char* e = nullptr;
    const long v = std::strtol(p, &e, 10);
    if (e == p) { ++p; continue; }
    if (v == row) return true;
    p = e;
  }
  return false;
}

void RegisterVars() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  // Condemned 2's own pair, found 2026-12-17 on the pretend headset (Rock Bottom, the pause menu): every frame ends with
  // the final composite (stop pair, then the marker), then the UI (Scaleform: the HUD and the menus). The frame is drawn
  // in TWO tiles (Xbox 360 predicated tiling): composite + UI come once per tile.
  std::snprintf(g_post, sizeof(g_post), "%s", "7EE491A34FEB0A4C 00B1C13BD8B24C88");
  std::snprintf(g_stop, sizeof(g_stop), "%s", "8F001CD1AB0C27DB D8C025A70AB454DA");
  if (const char* e = std::getenv("C2_HUD_POST")) std::snprintf(g_post, sizeof(g_post), "%s", e);
  if (const char* e = std::getenv("C2_HUD_STOP")) std::snprintf(g_stop, sizeof(g_stop), "%s", e);
  if (const char* e = std::getenv("C2_HUD_W")) g_half_w = static_cast<float>(std::atof(e));
  bridge_var("hudd.probe", BRIDGE_I32, &g_probe, 1, "1 = count the draw kinds and which end a frame (hudd.dump logs them)");
  bridge_var("hudd.test", BRIDGE_I32, &g_test, 1, "test: 1 = halve the draws of row hudd.row; 4 = the rows in hudd.set; 0 = off");
  bridge_var("hudd.row", BRIDGE_I32, &g_row, 1, "test 1: the table row (from hudd.dump)");
  bridge_var_str("hudd.set", g_set, sizeof(g_set), 1, "test 4: the rows to halve, comma separated");
  bridge_var("hudd.rows", BRIDGE_U32, &g_rows_n, 0, "distinct draw kinds met");
  bridge_var("hudd.tested", BRIDGE_U32, &g_tested, 0, "draws the test halved");
  bridge_cmd("hudd.seq", Seq, nullptr, 0, "hudd.seq N: log the ordered draws (table rows) of the next N frames ([HUDSEQ]; s = screen-space)");
  bridge_cmd("hudd.dump", Dump, nullptr, 0, "log the draw kinds that ever end a frame ([HUDDRAW] lines)");
  bridge_var("hud.on", BRIDGE_I32, &g_panel, 1, "1 = the HUD is a centred panel stuck to the view (C2_HUD_PANEL)");
  bridge_var("hud.w", BRIDGE_F32, &g_half_w, 1, "the panel's half-width as a tangent (0.55 = about 29 degrees each way)");
  bridge_var("hud.pitch", BRIDGE_F32, &g_pitch_deg, 1, "where the panel sits up / down, degrees (0 = eye level, - = below)");
  bridge_var_str("hud.post", g_post, sizeof(g_post), 1, "the marker draw, \"VSHASH PSHASH\" hex: what follows it is the HUD");
  bridge_var_str("hud.stop", g_stop, sizeof(g_stop), 1, "the draw that ends the HUD (the next tile's composite), \"VSHASH PSHASH\" hex");
  bridge_var("hud.draws", BRIDGE_U32, &g_hud_draws, 0, "HUD draws moved into the panel");
  bridge_var("hud.post_seen", BRIDGE_U32, &g_post_seen, 0, "frames in which the marker draw was met");
}

}  // namespace

namespace c2hud {
// The swap closes a frame (vr_eye_sync.cpp's dk_sbs_swap_eye, asked by the SDK on the same GPU thread as the draws).
void OnSwap() {
  RegisterVars();
  std::lock_guard<std::mutex> lock(g_mu);
  ParsePost();
  if (g_after_post) ++g_post_seen;
  g_after_post = false;
  if (g_seq_on) { LogSeq(); g_seq_on = false; }
  if (g_seq_frames > 0) { --g_seq_frames; g_seq_on = true; g_seq_n = 0; }
  if (g_probe != 1 || g_ring_n == 0) return;
  ++g_frames;
  static bool seen[kRows];
  std::memset(seen, 0, sizeof(seen));
  const int n = g_ring_n < kTail ? g_ring_n : kTail;
  for (int k = 0; k < n; ++k) {
    const int r = g_ring[(g_ring_n - 1 - k) % kTail];
    if (r < 0 || seen[r]) continue;
    seen[r] = true;
    ++g_rows[r].tail;
    if (k == 0) ++g_rows[r].last;
  }
  g_ring_n = 0;
}
}  // namespace c2hud

// SDK patch 18 asks this for every draw, on the GPU thread, before the draw's system constants are written.
extern "C" __declspec(dllexport) int dk_draw_ndc(uint64_t vs, uint64_t ps, uint32_t vte, uint32_t depth, uint32_t color,
                                                float* ndc_scale, float* ndc_offset) {
  RegisterVars();
  int moved = 0;
  bool hud = false, is_post = false;
  {
    std::lock_guard<std::mutex> lock(g_mu);
    is_post = g_post_vs != 0 && vs == g_post_vs && ps == g_post_ps;
    if (g_stop_vs != 0 && vs == g_stop_vs && ps == g_stop_ps) g_after_post = false;   // the next tile's composite
    hud = g_panel == 1 && g_after_post && !is_post && vte != kScreenSpaceVte;
    if (is_post) {   // after the check, so the marker itself is never taken for the HUD
      g_after_post = true;
      // The marker is a full-screen quad: its NDC map is how this tile shows the whole screen (tile x = screen x * S1 + O1).
      for (int i = 0; i < 2; ++i) { g_tile_s[i] = ndc_scale[i]; g_tile_o[i] = ndc_offset[i]; }
    }
  }
  float t[4];
  if (hud && g_half_w > 0.0f && dk_xr_eye_fov(t)) {
    // Straight ahead in the off-centre view, and the panel's size in NDC (left, right, up, down tangents).
    const float hw = g_half_w, hh = g_half_w / kHudAspect;
    const float up_t = std::tan(g_pitch_deg * kDegToRad);
    const float s[2] = {2.0f * hw / (t[0] + t[1]), 2.0f * hh / (t[2] + t[3])};
    const float o[2] = {(t[0] - t[1]) / (t[0] + t[1]), (2.0f * up_t + t[3] - t[2]) / (t[2] + t[3])};
    // In screen terms X = (x_tile - O1) / S1; the panel X' = X s + o; back: x_tile' = X' S1 + O1.
    for (int i = 0; i < 2; ++i) {
      const float s1 = g_tile_s[i] != 0.0f ? g_tile_s[i] : 1.0f, o1 = g_tile_o[i];
      ndc_scale[i] *= s[i];
      ndc_offset[i] = (ndc_offset[i] - o1) * s[i] + o[i] * s1 + o1;
    }
    ++g_hud_draws;
    moved = 1;
  }
  if (g_probe != 1 && g_test == 0) return moved;
  int row = -1;
  {
    std::lock_guard<std::mutex> lock(g_mu);
    row = FindOrAdd(vs, ps, vte, depth, color);
    if (row >= 0 && g_probe == 1) {
      ++g_rows[row].count;
      if (vte != kScreenSpaceVte) g_ring[(g_ring_n++) % kTail] = row;
      if (g_seq_on && g_seq_n < kSeqMax) { g_seq_vte[g_seq_n] = vte; g_seq[g_seq_n++] = row; }
    }
  }
  const bool test = row >= 0 && ((g_test == 1 && row == g_row) || (g_test == 4 && InSet(row)));
  if (!test) return moved;
  for (int i = 0; i < 2; ++i) {
    ndc_scale[i] *= kTestScale;
    ndc_offset[i] *= kTestScale;
  }
  ++g_tested;
  return 1;
}
