#include "keyboardhook.h"

#include <QtGlobal>

#ifdef Q_OS_WIN32
#define WIN32_LEAN_AND_MEAN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <detours.h>

namespace {

using SetHookFunc = HHOOK (WINAPI *)(int, HOOKPROC, HINSTANCE, DWORD);

SetHookFunc s_RealSetHook = SetWindowsHookExW;
HOOKPROC s_SdlProc = nullptr;
bool s_Pressed[256];

// SDL's grab hook swallows Ctrl, Alt, Win, Tab and Escape, presses and releases. Windows doesn't always run the hook
// of this sandboxed process for a press (presses injected from a higher integrity level pass it by) but does for the
// release, so the hook swallowed releases of keys Windows saw pressed, and they stayed held for every program (a held
// Alt turns the next Escape into Alt+Esc). A release whose press the hook didn't get goes on to Windows.
LRESULT CALLBACK guardedProc(int code, WPARAM wParam, LPARAM lParam)
{
    if (code == HC_ACTION) {
        const KBDLLHOOKSTRUCT* key = reinterpret_cast<const KBDLLHOOKSTRUCT*>(lParam);
        const DWORD vk = key->vkCode & 0xFF;
        if (!(key->flags & LLKHF_UP)) {
            s_Pressed[vk] = true;
        }
        else if (s_Pressed[vk]) {
            s_Pressed[vk] = false;
        }
        else {
            return CallNextHookEx(nullptr, code, wParam, lParam);
        }
    }
    return s_SdlProc(code, wParam, lParam);
}

HHOOK WINAPI guardedSetHook(int id, HOOKPROC proc, HINSTANCE module, DWORD thread)
{
    if (id != WH_KEYBOARD_LL || !proc) {
        return s_RealSetHook(id, proc, module, thread);
    }
    s_SdlProc = proc;
    ZeroMemory(s_Pressed, sizeof(s_Pressed));
    HMODULE self = nullptr;
    GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT | GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS,
                       reinterpret_cast<LPCWSTR>(&guardedProc), &self);
    return s_RealSetHook(id, guardedProc, self, thread);
}

}

void GpuVM::guardKeyboardGrab()
{
    static bool done = false;
    if (done) {
        return;
    }
    done = true;
    DetourTransactionBegin();
    DetourUpdateThread(GetCurrentThread());
    DetourAttach(&reinterpret_cast<PVOID&>(s_RealSetHook), reinterpret_cast<PVOID>(guardedSetHook));
    DetourTransactionCommit();
}

#else

void GpuVM::guardKeyboardGrab() {}

#endif
