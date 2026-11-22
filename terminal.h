#pragma once

#include "plugin.h"
#include "CHud.h"
#include "CSprite2d.h"
#include "CPad.h"
#include "CStreaming.h"
#include "CDirectory.h"
#include "CPed.h"
#include "CPlayerPed.h"
#include "CVehicle.h"
#include "CWorld.h"
#include "CModelInfo.h"
#include "CVehicleModelInfo.h"
#include "CCarCtrl.h"
#include "CTimer.h"
#include "CClock.h"
#include "CAnimManager.h"
#include "CWeaponInfo.h"
#include "CCheat.h"
#include "CWanted.h"
#include "CGame.h"
#include "CWeather.h"
#include "CPlayerInfo.h"
#include "CPools.h"
#include "CStats.h"
#include "CKeyGen.h"
#include "CCutsceneMgr.h"
#include "CClothes.h"
#include "CMenuManager.h"
#include "enums/eModelInfoType.h"
#include "enums/eWeaponType.h"
#include "extensions/KeyCheck.h"

// NOTE: extensions/ScriptCommands.h is only included by commands.cpp (walkstyle needs it).
// Keep it out of this header, it is huge.

#include <string>
#include <string_view>
#include <vector>
#include <deque>
#include <algorithm>
#include <charconv>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <ctime>
#include <cstdlib>

#include <windows.h>
#include <d3dx9.h>

using namespace plugin;

// --- Colours ---
inline constexpr D3DCOLOR kColWhite = D3DCOLOR_RGBA(255, 255, 255, 255);
inline constexpr D3DCOLOR kColGrey  = D3DCOLOR_RGBA(150, 150, 150, 255);
inline constexpr D3DCOLOR kColRed   = D3DCOLOR_RGBA(255, 0, 0, 255);
inline constexpr D3DCOLOR kColGreen = D3DCOLOR_RGBA(0, 255, 0, 255);

// --- Limits ---
inline constexpr size_t kMaxInput = 96;
inline constexpr size_t kMaxHistoryLines = 8;
inline constexpr size_t kMaxCmdHistory = 64;

// --- Global State ---
extern bool gOpen;
extern std::string gInput;
extern std::deque<std::pair<D3DCOLOR, std::string>> gHistory;
extern std::vector<std::string> gCmdHistory;
extern int gHistoryIndex;

// --- Popup / completion data (filled by commands.cpp, drawn by draw.cpp) ---
struct Suggestion {
    std::string text;   // what gets inserted when completing
    std::string hint;   // grey text shown next to it (id, usage...)
};

struct SuggestResult {
    std::vector<Suggestion> items;
    size_t regionStart = 0;     // where in the input `text` is inserted
    bool completable = false;   // false = items is just a usage line
    int selected = -1;          // item highlighted while Tab-cycling, -1 = none
    unsigned revision = 0;      // bumps whenever the item list is rebuilt (lets draw.cpp cache its layout)
};

// --- utils.cpp ---
void AddToHistory(std::string line, D3DCOLOR color = kColWhite);
bool ParseInt(std::string_view s, int& out);      // no exceptions, whole string must be a number
bool ParseFloat(std::string_view s, float& out);  // rejects inf/nan
bool IsNumber(std::string_view s);
std::string ToUpper(std::string_view s);
std::string ToLower(std::string_view s);
int GetVehicleIdByName(std::string_view name);
int GetWeaponIdByName(std::string_view name);
void SetControlsDisabled(bool disabled);
CVehicle* GetPlayerVehicle();
bool DoesModelExist(const std::string& name);     // special model (dff AND txd) present in player.img?
void OpenTerminal();
void CloseTerminal(bool clearHistory);

// --- screen colour (utils.cpp). One-shot gamma-ramp upload, zero per-frame cost. ---
extern bool gShowFps;
bool GfxSetBrightness(float v);               // 0.1 .. 2.0   (1 = default)
bool GfxSetGamma(float v);                    // 0.4 .. 2.5   (1 = default)
bool GfxSetHue(float degrees, float strength);// strength 0..1, 0 = off
void GfxReset();
void GfxReapply();                            // call after a D3D device reset
void GfxShutdown();                           // restore the original ramp

// --- draw.cpp ---
void InitFont();
void DestroyFont();
void DrawOverlay();
extern float gSaturation;   // 1 = off. While != 1 a small post-process pass runs each frame.
void SetSaturation(float v);
void DrawPostFx();

// --- input.cpp ---
void ProcessInput();
void ResetInputState();

// --- commands.cpp ---
void ExecuteCommand();
bool CompleteCommand(std::string& input, bool reverse = false);   // reverse = Shift+Tab
const SuggestResult& GetSuggestions(const std::string& input);
extern bool gJobActive;     // a model is streaming in the background (see ProcessJobs)
void ProcessJobs();         // call once per frame, only when gJobActive
extern bool gActionActive;  // an `action` animation is playing
void ProcessActionWatch();  // call once per frame, only when gActionActive
bool InstallWalkHook();     // call once at init (1.0 US exe only); makes `walkstyle` stick
