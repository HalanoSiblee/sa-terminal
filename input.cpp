#include "terminal.h"
namespace {
    constexpr ULONGLONG kRepeatDelayMs = 400;
    constexpr ULONGLONG kRepeatRateMs = 40;
    int g_heldVk = 0;
    char g_heldCh = 0;
    ULONGLONG g_nextRepeat = 0;
    int g_navVk = 0;
    ULONGLONG g_navNext = 0;
    constexpr int kNavKeys[] = {
        VK_UP, VK_DOWN, VK_TAB, VK_PRIOR, VK_NEXT
    };
    struct TypeKey {
        int vk;
        char ch;
    };
    constexpr TypeKey kExtraKeys[] = {
        {
            VK_SPACE, ' '
        }, {
            VK_OEM_PERIOD, '.'
        }, {
            VK_OEM_COMMA, ','
        }, {
            VK_OEM_MINUS, '-'
        }, {
            VK_OEM_PLUS, '+'
        },
        {
            VK_DECIMAL, '.'
        }, {
            VK_SUBTRACT, '-'
        }, {
            VK_ADD, '+'
        },
    };
    bool GameHasFocus() {
        DWORD pid = 0;
        GetWindowThreadProcessId(GetForegroundWindow(), &pid);
        return pid == GetCurrentProcessId();
    }
    void Type(int vk, char ch) {
        if (vk == VK_BACK) {
            if (GetAsyncKeyState(VK_CONTROL) & 0x8000)gInput.clear();
            else if (!gInput.empty())gInput.pop_back();
        } else if (gInput.size() < kMaxInput)gInput.push_back(ch);
    }
    void NavStep(int vk) {
        switch (vk) {
            case VK_UP:
                if (gHistoryIndex < (int)gCmdHistory.size() - 1) {
                    ++gHistoryIndex;
                    gInput = gCmdHistory[gCmdHistory.size() - 1 - gHistoryIndex];
                }
                break;
            case VK_DOWN:
                if (gHistoryIndex > 0) {
                    --gHistoryIndex;
                    gInput = gCmdHistory[gCmdHistory.size() - 1 - gHistoryIndex];
                } else if (gHistoryIndex == 0) {
                    gHistoryIndex = -1;
                    gInput.clear();
                }
                break;
            case VK_TAB:
                CompleteCommand(gInput, (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0);
                break;
            case VK_PRIOR:
                ScrollSuggestions(gInput, -5);
                break;
            case VK_NEXT:
                ScrollSuggestions(gInput, 5);
                break;
        }
    }
    bool TryKey(int vk, char ch) {
        if (!KeyCheck::CheckJustDown(vk))return false;
        Type(vk, ch);
        g_heldVk = vk;
        g_heldCh = ch;
        g_nextRepeat = GetTickCount64() + kRepeatDelayMs;
        return true;
    }
}

void ResetInputState() {
    g_heldVk = 0;
    g_heldCh = 0;
    g_navVk = 0;
}

void ProcessInput() {
    if (!gOpen)return;
    if (g_navVk) {
        if (!(GetAsyncKeyState(g_navVk) & 0x8000) || !GameHasFocus()) {
            g_navVk = 0;
        } else {
            const ULONGLONG now = GetTickCount64();
            if (now >= g_navNext) {
                NavStep(g_navVk);
                g_navNext = now + kRepeatRateMs;
                return;
            }
        }
    }
    for (int vk : kNavKeys) {
        if (KeyCheck::CheckJustDown(vk)) {
            NavStep(vk);
            g_navVk = vk;
            g_navNext = GetTickCount64() + kRepeatDelayMs;
            return;
        }
    }
    if (g_heldVk) {
        if (!(GetAsyncKeyState(g_heldVk) & 0x8000) || !GameHasFocus()) {
            g_heldVk = 0;
        } else {
            const ULONGLONG now = GetTickCount64();
            if (now >= g_nextRepeat) {
                Type(g_heldVk, g_heldCh);
                g_nextRepeat = now + kRepeatRateMs;
            }
        }
    }
    if (KeyCheck::CheckJustDown(VK_RETURN)) {
        const bool keepOpen = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
        gKeepOpen = false;
        ExecuteCommand();
        if (!keepOpen && !gKeepOpen)CloseTerminal(false);
        return;
    }
    if (KeyCheck::CheckJustDown(VK_ESCAPE)) {
        CloseTerminal(false);
        return;
    }
    if (TryKey(VK_BACK, 0))return;
    for (int c = 'A'; c <= 'Z'; ++c)if (TryKey(c, (char)std::tolower(c)))return;
    for (int c = '0'; c <= '9'; ++c)if (TryKey(c, (char)c))return;
    for (int n = 0; n <= 9; ++n)if (TryKey(VK_NUMPAD0 + n, (char)('0' + n)))return;
    for (const auto &k : kExtraKeys)if (TryKey(k.vk, k.ch))return;
}
