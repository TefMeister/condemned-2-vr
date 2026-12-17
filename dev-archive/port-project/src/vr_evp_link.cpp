// vr_evp_link.cpp -- Condemned 2 VR: the game's half of Enhanced VR Presence, first step (2026-12-17, C2-003).
//
// Tefa, 2026-12-17: "next up is Condemned 2, can you bring EVP to it". Enhanced VR Presence (repo enhanced-vr-presence)
// talks to a game through small files in one folder; for Condemned 2 that is <folder of condemned2recomp.exe>\evp\
// (the app knows the game by its program, Link.cs GameKind.Condemned2). Taken over from The Darkness's port
// (vr_evp_link.cpp there, 2026-12-06), the closest relative on the same SDK:
//   evp.json        WRITTEN BY THE APP. Read here every kPollMs. Only "fly" is taken in this first step (the fly camera,
//                   vr_head_pose.h SetFly). Older than kStaleMs (the app closed or hung) = fly off.
//   evp_state.json  WRITTEN HERE every kStateEvery polls: the game, the tabs this port answers ("freeze": Hand Freeze is
//                   an OpenXR layer and needs nothing from the game; "game": the MCP Game Bridge lists every value of
//                   ours), fly, and the head and hands IN THE ROOM (OpenXR metres) for the app's fly helpers. While
//                   flying, the head is the one kept for the hands (LastHands), as on The Darkness.
// Not in this step: grip zones, poses, holsters, moves (Condemned 2 has no gun model of ours yet). [compile-verified]

#include "generated/default/condemned2recomp_pch.h"

#include <windows.h>

#include <rex/logging/macros.h>

extern "C" {
#include "bridge/bridge.h"
}

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <string>
#include <thread>

#include "vr_head_pose.h"

namespace {

// ---- the settings table ------------------------------------------------------------------------------------------
constexpr int kPollMs = 50;          // evp.json read this often (the pace The Darkness and Village use)
constexpr int kStateEvery = 5;       // evp_state.json written every 5th poll (a quarter second)
constexpr uint64_t kStaleMs = 2000;  // evp.json older than this = the app is gone: fly off
constexpr size_t kFileMax = 64u * 1024u;

int32_t g_on = 1;                    // evp.on
int32_t g_fly_said = 0;              // evp.fly
char g_text[120] = "not started";    // evp.text

std::wstring DataDir() {
  wchar_t exe[MAX_PATH];
  const DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH);
  std::wstring dir(exe, n);
  dir = dir.substr(0, dir.find_last_of(L"\\/") + 1) + L"evp\\";
  CreateDirectoryW(dir.c_str(), nullptr);   // already there is fine
  return dir;
}

void WriteWhole(const std::wstring& file, const std::string& text) {
  const std::wstring tmp = file + L".game.tmp";
  if (FILE* f = _wfopen(tmp.c_str(), L"wb")) {
    std::fwrite(text.data(), 1, text.size(), f);
    std::fclose(f);
    MoveFileExW(tmp.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING);
  }
}

uint64_t ReadSaid(const std::wstring& file, std::string* out) {   // its age in ms (~0 when missing) and its text
  WIN32_FILE_ATTRIBUTE_DATA fa;
  if (!GetFileAttributesExW(file.c_str(), GetFileExInfoStandard, &fa)) return ~0ull;
  FILETIME now_ft;
  GetSystemTimeAsFileTime(&now_ft);
  const uint64_t now = (uint64_t(now_ft.dwHighDateTime) << 32) | now_ft.dwLowDateTime;
  const uint64_t wrote = (uint64_t(fa.ftLastWriteTime.dwHighDateTime) << 32) | fa.ftLastWriteTime.dwLowDateTime;
  const uint64_t age_ms = now > wrote ? (now - wrote) / 10000ull : 0ull;
  out->clear();
  if (FILE* f = _wfopen(file.c_str(), L"rb")) {
    char buf[4096];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0 && out->size() < kFileMax) out->append(buf, n);
    std::fclose(f);
  }
  return age_ms;
}

bool FindBool(const std::string& s, const char* key, bool* out) {   // "key": true / false in a flat JSON object
  const std::string want = std::string("\"") + key + "\"";
  const size_t at = s.find(want);
  if (at == std::string::npos) return false;
  size_t i = s.find(':', at + want.size());
  if (i == std::string::npos) return false;
  ++i;
  while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\r' || s[i] == '\n')) ++i;
  if (s.compare(i, 4, "true") == 0) { *out = true; return true; }
  if (s.compare(i, 5, "false") == 0) { *out = false; return true; }
  return false;
}

std::string Seven(const char* key, const float p[3], const float q[4]) {
  char s[200];
  std::snprintf(s, sizeof(s), "\"%s\":[%.4f,%.4f,%.4f,%.5f,%.5f,%.5f,%.5f],", key, p[0], p[1], p[2], q[0], q[1], q[2], q[3]);
  return s;
}

void WriteState(const std::wstring& file) {
  char head[240];
  std::snprintf(head, sizeof(head), "{\"game\":\"condemned-2\",\"tabs\":[\"freeze\",\"game\"],\"gun\":0,\"puppet\":false,"
                "\"fly\":%s,\"hands\":true,\"lg\":false,\"step\":0,\"steps\":0,\"mag\":0,\"zone\":\"\",",
                c2vr::FlyNow() ? "true" : "false");
  // THE PLACES, in the ROOM (the simulator's metres, +Y up), as The Darkness gives them: the app maps its world to the
  // room from "cam_w" against "hmd_room"; both the same head = the map is the room. The drawn hands sit where the
  // controllers are (vr_hand_ik.cpp), so the right controller is the weapon's place.
  std::string places;
  c2vr::HandSample h;
  if (c2vr::LastHands(&h)) {
    const float hp[3] = {h.head_p.x, h.head_p.y, h.head_p.z};
    places += Seven("cam_w", hp, h.head_q) + Seven("hmd_room", hp, h.head_q);
    if (h.flags & 0x20u) places += Seven("gun_w", h.grip[1], h.grip[1] + 3) + Seven("rhand_w", h.grip[1], h.grip[1] + 3);
    if (h.flags & 0x02u) places += Seven("lhand_w", h.grip[0], h.grip[0] + 3);
  }
  WriteWhole(file, std::string(head) + places + "\"zones\":[]}\n");
}

void FileThread() {
  const std::wstring dir = DataDir(), said = dir + L"evp.json", state = dir + L"evp_state.json";
  REXLOG_INFO("[EVP] link folder ready (evp beside the exe): evp.json in, evp_state.json out");
  std::string text;
  bool fly_was = false;
  for (uint64_t tick = 0;; ++tick) {
    std::this_thread::sleep_for(std::chrono::milliseconds(kPollMs));
    bool fly = false;
    if (g_on == 1) {
      const uint64_t age = ReadSaid(said, &text);
      bool f = false;
      fly = age <= kStaleMs && FindBool(text, "fly", &f) && f;
      if (tick % kStateEvery == 0) WriteState(state);
      std::snprintf(g_text, sizeof(g_text), "evp.json %s, fly %s",
                    age == ~0ull ? "not there" : age <= kStaleMs ? "fresh" : "old (the app is gone)", fly ? "on" : "off");
    }
    g_fly_said = fly ? 1 : 0;
    c2vr::SetFly(fly);
    if (fly != fly_was) {
      fly_was = fly;
      REXLOG_INFO("[EVP] the app says fly {}", fly ? "ON" : "off");
    }
  }
}

}  // namespace

namespace c2evp {
void Start() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  if (const char* v = std::getenv("C2_EVP")) g_on = v[0] == '1' ? 1 : 0;
  bridge_var("evp.on", BRIDGE_I32, &g_on, 1, "1 = talk to Enhanced VR Presence (evp\\evp.json in, evp_state.json out)");
  bridge_var("evp.fly", BRIDGE_I32, &g_fly_said, 0, "1 = the app says the camera flies");
  bridge_var_str("evp.text", g_text, sizeof(g_text), 0, "the link as last seen");
  std::thread(FileThread).detach();
  REXLOG_INFO("[EVP] link started, evp.on={}", g_on);
}
}  // namespace c2evp
