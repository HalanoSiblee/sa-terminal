#include "terminal.h"

// Two raw code patches. Only applied on the two exes the SDK targets, and written with
// VirtualProtect (patch::Set*) instead of poking code memory directly.
static void InitPatches() {
    const auto ver = plugin::GetGameVersion();
    if (ver != GAME_10US_COMPACT && ver != GAME_10US_HOODLUM) return;
    patch::SetUChar(0x0047EDB9, 15);
    patch::SetUInt(0x0047EDD2, 15);
    InstallWalkHook();       // lets `walkstyle` survive the game's per-frame anim-group reset
}

// Only checked on a key edge, so it costs nothing per frame.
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
        Events::shutdownRwEvent.Add(GfxShutdown);    // give the display its gamma back on exit
        Events::d3dLostEvent.Add(DestroyFont);
        Events::d3dResetEvent.Add(InitFont);
        Events::d3dResetEvent.Add(GfxReapply);       // the device reset wipes the gamma ramp
        Events::initRwEvent.Add(InitPatches);

        Events::gameProcessEvent.Add([] {
            if (gJobActive) ProcessJobs();           // finish background model loads
            if (gActionActive) ProcessActionWatch(); // stick movement ends an `action`

            if (!gOpen) {
                // ---- terminal closed: the ENTIRE per-frame cost is one key poll ----
                // (no KeyCheck::Update() 256-key scan, no input processing, no drawing)
                static bool prev = false;
                const bool down = (GetAsyncKeyState(VK_OEM_3) & 0x8000) != 0;
                const bool just = down && !prev;
                prev = down;
                if (just && GameIsForeground() && !FrontEndMenuManager.m_bMenuActive && FindPlayerPed(0)) {
                    OpenTerminal();
                    KeyCheck::Update();              // seed its key state so the open key isn't seen twice
                }
                return;
            }

            // ---- terminal open ----
            KeyCheck::Update();
            if (KeyCheck::CheckJustDown(VK_OEM_3)) {
                CloseTerminal(true);
                return;
            }
            if (FrontEndMenuManager.m_bMenuActive || !FindPlayerPed(0)) {
                CloseTerminal(false);                // never leave player controls disabled
                return;
            }
            ProcessInput();
        });

        Events::drawingEvent.Add([] {
            if (gSaturation != 1.0f) DrawPostFx();   // before the overlay so terminal text isn't desaturated
            if (gOpen || gShowFps) DrawOverlay();
        });
    }
} SaTerminalInstance;
