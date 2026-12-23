// GpuVM viewer: gamepads the GpuVM app reads and hands over.
//
// The viewer runs in an AppContainer, where Windows gives it no gamepad through any of SDL's drivers. The app, outside
// it, reads them and sends "gamepad" commands; each one becomes an SDL virtual gamepad here, so everything upstream
// does with a gamepad stays as it is. Its rumble goes back to the app as "rumble".

#pragma once

#include <QJsonObject>

#include "SDL_compat.h"

namespace GpuVM {

constexpr int kMaxAppGamepads = 4;

struct AppGamepad {
    int slot = 0;
    bool on = false;
    quint16 buttons = 0;  // XINPUT_GAMEPAD_*
    quint8 lt = 0, rt = 0;
    qint16 lx = 0, ly = 0, rx = 0, ry = 0;  // XInput's axes: up and right are positive
};

// False when anything is missing, of another type or out of range.
bool parseGamepad(const QJsonObject& message, AppGamepad& pad);

// Reader thread: the person left the picture ("away"), so what this gamepad did before and the session hasn't taken yet
// is dropped. A stalled main thread (the decoder being rebuilt) would play it afterwards, with nobody looking.
void dropQueuedGamepad(int slot);

// Main thread, with SDL's joystick subsystem running.
void applyGamepad(const AppGamepad& pad);
void releaseGamepads();

// Tells the app a gamepad's motors; false if the gamepad isn't the app's. Not through SDL: sdl2-compat takes a virtual
// gamepad's rumble for failed, so SDL forgets it and never passes on its end, and the motors stayed on.
bool rumbleGamepad(SDL_GameController* controller, quint16 low, quint16 high);

}
