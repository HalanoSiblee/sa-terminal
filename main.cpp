#include "terminal.h"
static void InitPatches() {
    const auto ver = plugin::GetGameVersion();
    if (ver != GAME_10US_COMPACT && ver != GAME_10US_HOODLUM)return;
    patch::SetUChar(0x0047EDB9, 15);
    patch::SetUInt(0x0047EDD2, 15);
    InstallWalkHook();
    InstallInputHook();
}

static bool GameIsForeground() {
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    return pid == GetCurrentProcessId();
}

class SaTerminal {
    public:
    SaTerminal() {
        Events::initRwEvent.Add(InitFont);
        Events::shutdownRwEvent.Add(DestroyFont);
        Events::shutdownRwEvent.Add(GfxShutdown);
        Events::d3dLostEvent.Add(DestroyFont);
        Events::d3dResetEvent.Add(InitFont);
        Events::d3dResetEvent.Add(GfxReapply);
        Events::initRwEvent.Add(InitPatches);
        Events::gameProcessEvent.Add([] {
            if (gJobActive)ProcessJobs(); if (gActionActive)ProcessActionWatch(); if (!gOpen) {
                static bool prev = false; const bool down = (GetAsyncKeyState(VK_OEM_3) & 0x8000) != 0; const bool just = down && !prev; prev = down; if (just && GameIsForeground() && !FrontEndMenuManager.m_bMenuActive && FindPlayerPed(0)) {
                    OpenTerminal(); KeyCheck::Update();
                }
                return;
            }
            KeyCheck::Update(); if (KeyCheck::CheckJustDown(VK_OEM_3)) {
                CloseTerminal(true); return;
            }
            if (FrontEndMenuManager.m_bMenuActive || !FindPlayerPed(0)) {
                CloseTerminal(false); return;
            }
            ProcessInput();
        });
        Events::drawingEvent.Add([] {
            if (gSaturation != 1.0f)DrawPostFx(); if (gOpen || gShowFps)DrawOverlay();
        });
    }
}

SaTerminalInstance;
