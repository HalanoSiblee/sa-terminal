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
#include "CAnimBlendStaticAssociation.h"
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
inline constexpr D3DCOLOR kColWhite = D3DCOLOR_RGBA(255, 255, 255, 255);
inline constexpr D3DCOLOR kColGrey = D3DCOLOR_RGBA(150, 150, 150, 255);
inline constexpr D3DCOLOR kColRed = D3DCOLOR_RGBA(255, 0, 0, 255);
inline constexpr D3DCOLOR kColGreen = D3DCOLOR_RGBA(0, 255, 0, 255);
inline constexpr size_t kMaxInput = 96;
inline constexpr size_t kMaxHistoryLines = 8;
inline constexpr size_t kMaxCmdHistory = 64;
extern bool gOpen;
extern std::string gInput;
extern std::deque<std::pair<D3DCOLOR, std::string>> gHistory;
extern std::vector<std::string> gCmdHistory;
extern int gHistoryIndex;
struct Suggestion {
    std::string text;
    std::string hint;
};
struct SuggestResult {
    std::vector<Suggestion> items;
    size_t regionStart = 0;
    bool completable = false;
    int selected = -1;
    unsigned revision = 0;
};
void AddToHistory(std::string line, D3DCOLOR color = kColWhite);
bool ParseInt(std::string_view s, int &out);
bool ParseFloat(std::string_view s, float &out);
bool IsNumber(std::string_view s);
std::string ToUpper(std::string_view s);
std::string ToLower(std::string_view s);
int GetVehicleIdByName(std::string_view name);
int GetWeaponIdByName(std::string_view name);
void SetControlsDisabled(bool disabled);
CVehicle * GetPlayerVehicle();
bool DoesModelExist(const std::string & name);
void OpenTerminal();
void CloseTerminal(bool clearHistory);
extern bool gShowFps;
bool GfxSetBrightness(float v);
bool GfxSetGamma(float v);
bool GfxSetHue(float degrees, float strength);
void GfxReset();
void GfxReapply();
void GfxShutdown();
void InitFont();
void DestroyFont();
void DrawOverlay();
extern float gSaturation;
void SetSaturation(float v);
void DrawPostFx();
void ProcessInput();
void ResetInputState();
void ExecuteCommand();
bool CompleteCommand(std::string & input, bool reverse = false);
bool ScrollSuggestions(std::string & input, int delta);
extern bool gKeepOpen;
const SuggestResult & GetSuggestions(const std::string & input);
extern bool gJobActive;
void ProcessJobs();
extern bool gActionActive;
void ProcessActionWatch();
bool InstallWalkHook();
bool InstallInputHook();
