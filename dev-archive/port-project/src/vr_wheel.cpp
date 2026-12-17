// vr_wheel.cpp -- Condemned 2 VR: the weapon wheel (2026-12-17, C2-006). Tefa, 2026-12-17: "if a weapon wheel can be
// implemented"; and for every game (memory "Wheel, dash, one in the chamber"): B held 0.25 s = the weapon wheel, a
// short B keeps its job (B = reload on Condemned 2's Quest map: the pad's X).
//
// 1. OPENING (pad thread, vr_xr_pad.cpp calls NotePad with the raw controller bits): B down starts a clock and is NOT
//    handed on; held kHoldMs = the wheel opens; let go sooner = the pad's reload, given back as a short pulse.
// 2. THE PICTURE: The Darkness's vr_wheel_draw.cpp (CPU, 512 x 512) hung in the room in front of the head by SDK patch
//    19's rex_xr_overlay (vr_wheel_logic.cpp PlaceWheel), redrawn only when the lit slice changes.
// 3. POINTING: the right controller's GRIP pose (its -Z) crossed with the wheel (vr_wheel_logic.cpp SliceAt). The
//    middle lights nothing: letting go there keeps what is in hand.
// 4. PICKING, on letting go: the weapon is queued and given at the next frame end on the game's thread through the
//    game's own command manager (vr_hand_ik.cpp RunGameCommand): RESETINVENTORY, ACQUIREWEAPON, ACQUIREAMMO (C2-004,
//    proven live 2026-12-17: Handgun_38 appeared in the right hand). Condemned 2 carries ONE weapon, so the slot is
//    emptied first, else the game refuses the new one silently.
// 5. THE SLICES: only weapons whose models the current level ships (the reader's table of the 26 level manifests,
//    engine-research/inbox/2026-12-17-reader-acquireweapon-and-current-weapon.md), so a pick never leaves the hands
//    empty because a model is missing (upstream's "asset interference"). The level from the world name
//    (IWorldClientBSP *(0x829281BC), vtable +36), read at frame end.
// Bridge: wheel.*.  [compile-verified at most until it has run]

#include "generated/default/condemned2recomp_pch.h"

#include <windows.h>

#include <rex/logging/macros.h>

extern "C" {
#include "bridge/bridge.h"
}

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

#include "vr_head_pose.h"
#include "vr_wheel_draw.h"
#include "vr_wheel_logic.h"

bool C2RunGameCommand(const char* text, uint32_t* r3_out);   // vr_hand_ik.cpp, frame-end jobs only
bool C2WorldName(char* out, size_t room);                    // vr_hand_ik.cpp, frame-end jobs only

namespace {

// ---- the settings table ------------------------------------------------------------------------------------------
constexpr uint32_t kQuestB = 0x2000;   // the raw bit of the right controller's B (vr_xr_pad.cpp kB)
constexpr int kSide = 512;
constexpr int kReloadPulseReads = 6;   // a short B is handed on for this many pad reads
constexpr int kLogMax = 200;

// Weapons per single-player level: record names (the weapon database's), from the models each level's manifest ships.
// Guns first. Model -> record: revolver_38 Handgun_38, handgun_9mm Handgun_9mm, handgun_44 Handgun_44, pistol_22
// Handgun_22, shotgun_pump Shotgun_Pump, double_barrel Shotgun_Double, combat_shotgun Shotgun_Riot, assault_rifle
// Rifle_Assault, rifle_lever Rifle_Lever, subgun Subgun_Street, crossbow Special_Crossbow.
struct LevelWeapons { const char* level; const char* names[dkwheel::kMaxSlices]; };
const LevelWeapons kLevels[] = {
    {"mission_01", {"Handgun_38", "Shotgun_Pump", "Pipe", "Brick", "Crowbar", "Brace", "Crutch", "Prosthetic_Arm"}},
    {"mission_02", {"Handgun_38", "Handgun_9mm", "Shotgun_Pump", "Shotgun_Riot", "Subgun_Street", "Pipe", "Brick", "Baseball_Bat", "Shovel"}},
    {"mission_03", {"Handgun_44", "Shotgun_Pump", "Shotgun_Double", "Rifle_Assault", "Pipe", "Brick", "Baseball_Bat", "Rebar_Straight", "Prosthetic_Arm"}},
    {"mission_04", {"Handgun_38", "Handgun_9mm", "Subgun_Street", "Pipe", "Brick", "Golf_Club", "Large_Wrench", "Rebar_Straight", "Rip_Hammer", "Saw_Lollypop"}},
    {"mission_05", {"Handgun_22", "Handgun_9mm", "Shotgun_Riot", "Rifle_Assault"}},
    {"mission_06", {"Handgun_9mm", "Shotgun_Pump", "Shotgun_Double", "Subgun_Street", "Special_Crossbow", "Pipe", "Brick", "Crowbar", "BattleAxe", "Broadsword", "Short_Sword", "War_Hammer"}},
    {"mission_07", {"Handgun_44", "Shotgun_Pump", "Shotgun_Riot", "Rifle_Assault", "Rifle_Lever", "Pipe", "Golf_Club", "fire_poker", "Frying_Pan"}},
    {"mission_08", {"Handgun_9mm", "Handgun_22", "Shotgun_Pump", "Rifle_Assault", "Rifle_Lever", "Pipe", "Brick", "Rebar_Bent", "Rebar_Straight", "Cleaver"}},
    {"mission_09", {"Handgun_22", "Shotgun_Pump", "Shotgun_Double", "Rifle_Assault", "Pipe", "Brace", "Baseball_Bat", "Broadsword", "FireAxe", "Shovel"}},
    {"mission_10", {"Handgun_22", "Shotgun_Pump", "Rifle_Assault", "Rifle_Lever", "Special_Crossbow", "Pipe", "Large_Wrench", "Rebar_Straight", "Tire_Iron"}},
    {"mission_11", {"Handgun_9mm", "Shotgun_Pump", "Rifle_Assault", "Pipe", "FireAxe", "Large_Wrench", "Rebar_Straight"}},
};

int32_t g_on = 1;
int32_t g_hold_ms = 250;
dkwheel::Settings g_set;
int32_t g_open_shown = 0, g_lit_shown = -1, g_force_lit = -2;
uint32_t g_opens = 0, g_picks = 0, g_cancels = 0, g_draws = 0, g_refused = 0, g_gives = 0;
char g_text[200] = "not used yet";
char g_level[64] = "";            // wheel.level: the world's mission folder, as last read at frame end

std::mutex g_mu;
bool g_b_was = false, g_open = false;
std::chrono::steady_clock::time_point g_b_since;
int g_reload_reads = 0;
dkwheel::Place g_place;
dkwheel::Look g_look;
std::vector<uint8_t> g_px;
std::string g_want;               // the weapon picked, given at the next frame end
int g_log = 0;

using OverlayFn = int (*)(const uint8_t*, uint32_t, uint32_t, const float*, float, float, int);
OverlayFn Overlay() {
  static const OverlayFn fn = [] {
    HMODULE gpu = GetModuleHandleW(L"rexgpu-xenos.dll");
    OverlayFn f = gpu ? reinterpret_cast<OverlayFn>(reinterpret_cast<void*>(GetProcAddress(gpu, "rex_xr_overlay"))) : nullptr;
    REXLOG_INFO("[WHEEL] the picture in the room {}", f ? "on (rex_xr_overlay, SDK patch 19)" : "NOT in this SDK build: the wheel works unseen");
    return f;
  }();
  return fn;
}

void Log(const std::string& what) {
  if (g_log >= kLogMax) return;
  ++g_log;
  REXLOG_INFO("[WHEEL] {}", what);
}

void Show(bool visible) {   // with g_mu held
  const OverlayFn f = Overlay();
  if (!f) return;
  if (!visible) { f(nullptr, 0, 0, nullptr, 0.0f, 0.0f, 0); return; }
  dkwheel::DrawWheel(g_look, kSide, &g_px);
  ++g_draws;
  const float pose[7] = {g_place.c[0], g_place.c[1], g_place.c[2], g_place.q[0], g_place.q[1], g_place.q[2], g_place.q[3]};
  if (!f(g_px.data(), kSide, kSide, pose, g_set.size_m, g_set.size_m, 1)) ++g_refused;
}

const LevelWeapons* LevelNow() {   // with g_mu held
  for (const LevelWeapons& l : kLevels)
    if (g_level[0] && std::strstr(g_level, l.level)) return &l;
  return nullptr;
}

void BuildLook() {   // with g_mu held
  g_look = dkwheel::Look{};
  const LevelWeapons* l = LevelNow();
  g_look.title = l ? "WEAPONS" : "NO LEVEL READ YET";
  int n = 0;
  static char shown[dkwheel::kMaxSlices][32];   // the record name with spaces, "Handgun 38" for "Handgun_38"
  if (l)
    while (n < dkwheel::kMaxSlices && l->names[n]) {
      std::snprintf(shown[n], sizeof(shown[n]), "%s", l->names[n]);
      for (char* c = shown[n]; *c; ++c) if (*c == '_') *c = ' ';
      g_look.names[n] = shown[n];
      ++n;
    }
  g_look.count = n;
}

}  // namespace

namespace c2wheel {

void RegisterVars() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  if (const char* e = std::getenv("C2_WHEEL")) g_on = e[0] == '1' ? 1 : 0;
  bridge_var("wheel.on", BRIDGE_I32, &g_on, 1, "1 = B held opens the weapon wheel (a short B is still reload)");
  bridge_var("wheel.hold", BRIDGE_I32, &g_hold_ms, 1, "B held this many ms opens the wheel");
  bridge_var("wheel.open", BRIDGE_I32, &g_open_shown, 0, "1 = the wheel is open");
  bridge_var("wheel.lit", BRIDGE_I32, &g_lit_shown, 0, "the slice pointed at (-1 none)");
  bridge_var("wheel.force_lit", BRIDGE_I32, &g_force_lit, 1, "test: -2 off; else light this slice whatever the pointer says");
  bridge_var("wheel.dist", BRIDGE_F32, &g_set.dist_m, 1, "the wheel's distance in front of the eyes (m)");
  bridge_var("wheel.size", BRIDGE_F32, &g_set.size_m, 1, "the wheel's width in the room (m)");
  bridge_var("wheel.dead", BRIDGE_F32, &g_set.dead_frac, 1, "the middle that lights nothing, share of the radius");
  bridge_var("wheel.opens", BRIDGE_U32, &g_opens, 0, "wheels opened");
  bridge_var("wheel.picks", BRIDGE_U32, &g_picks, 0, "wheels let go with a slice lit");
  bridge_var("wheel.cancels", BRIDGE_U32, &g_cancels, 0, "wheels let go with nothing lit");
  bridge_var("wheel.gives", BRIDGE_U32, &g_gives, 0, "weapons given at frame end");
  bridge_var("wheel.draws", BRIDGE_U32, &g_draws, 0, "pictures drawn");
  bridge_var("wheel.refused", BRIDGE_U32, &g_refused, 0, "pictures the SDK refused");
  bridge_var_str("wheel.level", g_level, sizeof(g_level), 0, "the level the slices are for (the world name)");
  bridge_var_str("wheel.text", g_text, sizeof(g_text), 0, "the last wheel event");
}

// Pad thread: the raw controller bits in, the bits to hand on out (B taken by the wheel, given back when short).
std::atomic<uint32_t> g_raw{0};
uint32_t NotePad(uint32_t b) {
  RegisterVars();
  g_raw.store(b, std::memory_order_relaxed);
  std::lock_guard<std::mutex> lock(g_mu);
  if (g_on != 1) { if (g_open) { g_open = false; Show(false); } g_open_shown = 0; return b; }
  const bool bb = (b & kQuestB) != 0u;
  const auto now = std::chrono::steady_clock::now();
  b &= ~kQuestB;
  if (bb && !g_b_was) g_b_since = now;
  const int64_t held = std::chrono::duration_cast<std::chrono::milliseconds>(now - g_b_since).count();
  c2vr::HandSample h;
  const bool have = c2vr::LastHands(&h);
  if (bb && !g_open && held >= g_hold_ms) {   // OPEN
    g_open = true;
    ++g_opens;
    if (have) {
      const float hp[3] = {h.head_p.x, h.head_p.y, h.head_p.z};
      g_place = dkwheel::PlaceWheel(hp, h.head_q, g_set);
    }
    BuildLook();
    g_look.lit = -1;
    Show(true);
    std::snprintf(g_text, sizeof(g_text), "opened, %d slices (%s)", g_look.count, g_level);
    Log(g_text);
  }
  if (g_open && bb) {   // POINT
    int lit = g_look.lit;
    if (g_force_lit != -2) lit = g_force_lit;
    else if (have && (h.flags & 0x20u)) lit = dkwheel::SliceAt(g_place, h.grip[1], g_look.count, g_set);
    if (lit < -1 || lit >= g_look.count) lit = -1;
    if (lit != g_look.lit) { g_look.lit = lit; Show(true); }
  }
  if (!bb && g_b_was) {   // LET GO
    if (g_open) {
      g_open = false;
      Show(false);
      if (g_look.lit >= 0 && g_look.lit < g_look.count && LevelNow() != nullptr) {
        ++g_picks;
        g_want = LevelNow()->names[g_look.lit];   // the record name, not the label
        std::snprintf(g_text, sizeof(g_text), "picked slice %d = %s", g_look.lit, g_want.c_str());
      } else {
        ++g_cancels;
        std::snprintf(g_text, sizeof(g_text), "let go with nothing lit: nothing changes");
      }
      Log(g_text);
    } else {
      g_reload_reads = kReloadPulseReads;   // a short B: the pad's reload as before
    }
  }
  g_b_was = bb;
  if (g_reload_reads > 0) { --g_reload_reads; b |= kQuestB; }
  g_open_shown = g_open ? 1 : 0;
  g_lit_shown = g_open ? g_look.lit : -1;
  return b;
}

// Frame end, the game's thread (vr_hand_ik.cpp C2HandsOnFlip): the level's name, and the weapon picked.
void OnFrame() {
  RegisterVars();
  static int every = 0;
  if (++every >= 90) {   // the world name now and then
    every = 0;
    char w[64];
    if (C2WorldName(w, sizeof(w))) { std::lock_guard<std::mutex> lock(g_mu); std::snprintf(g_level, sizeof(g_level), "%s", w); }
  }
  std::string want;
  { std::lock_guard<std::mutex> lock(g_mu); want.swap(g_want); }
  if (want.empty()) return;
  char a[160];
  bool ok = C2RunGameCommand("msg Player (RESETINVENTORY)", nullptr);
  std::snprintf(a, sizeof(a), "msg Player (ACQUIREWEAPON %s)", want.c_str());
  ok = ok && C2RunGameCommand(a, nullptr);
  std::snprintf(a, sizeof(a), "msg Player (ACQUIREAMMO %s)", want.c_str());
  ok = ok && C2RunGameCommand(a, nullptr);
  if (ok) ++g_gives;
  Log(std::string("gave ") + want + (ok ? "" : " (FAILED: not in a level)"));
}

}  // namespace c2wheel

uint32_t C2RawButtons() { return c2wheel::g_raw.load(std::memory_order_relaxed); }
