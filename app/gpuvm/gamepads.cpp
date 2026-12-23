#include "gamepads.h"
#include "bridge.h"

#include "SDL_compat.h"

namespace GpuVM {

namespace {

SDL_Joystick* s_Pads[kMaxAppGamepads];

struct Button {
    quint16 xinput;
    SDL_GameControllerButton sdl;
};

constexpr Button k_Buttons[] = {
    { 0x0001, SDL_CONTROLLER_BUTTON_DPAD_UP },
    { 0x0002, SDL_CONTROLLER_BUTTON_DPAD_DOWN },
    { 0x0004, SDL_CONTROLLER_BUTTON_DPAD_LEFT },
    { 0x0008, SDL_CONTROLLER_BUTTON_DPAD_RIGHT },
    { 0x0010, SDL_CONTROLLER_BUTTON_START },
    { 0x0020, SDL_CONTROLLER_BUTTON_BACK },
    { 0x0040, SDL_CONTROLLER_BUTTON_LEFTSTICK },
    { 0x0080, SDL_CONTROLLER_BUTTON_RIGHTSTICK },
    { 0x0100, SDL_CONTROLLER_BUTTON_LEFTSHOULDER },
    { 0x0200, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER },
    { 0x1000, SDL_CONTROLLER_BUTTON_A },
    { 0x2000, SDL_CONTROLLER_BUTTON_B },
    { 0x4000, SDL_CONTROLLER_BUTTON_X },
    { 0x8000, SDL_CONTROLLER_BUTTON_Y },
};

bool readInt(const QJsonObject& message, const char* key, int min, int max, int& out)
{
    QJsonValue value = message.value(QLatin1String(key));
    if (!value.isDouble()) {
        return false;
    }
    double number = value.toDouble();
    if (!(number >= min && number <= max) || number != (double)(int)number) {
        return false;
    }
    out = (int)number;
    return true;
}

void sendRumble(int slot, quint16 low, quint16 high)
{
    QJsonObject fields;
    fields["slot"] = slot;
    fields["low"] = low;
    fields["high"] = high;
    Bridge::instance().send("rumble", fields);
}

// Only so SDL says the gamepad can rumble; see rumbleGamepad.
int SDLCALL canRumble(void*, Uint16, Uint16)
{
    return 0;
}

SDL_Joystick* attach(int slot)
{
    // Every button up to the D-pad: a virtual gamepad numbers its buttons in SDL's order, skipping none.
    constexpr int buttons = SDL_CONTROLLER_BUTTON_DPAD_RIGHT + 1;

    SDL_VirtualJoystickDesc desc;
    SDL_zero(desc);
    desc.version = SDL_VIRTUAL_JOYSTICK_DESC_VERSION;
    desc.type = SDL_JOYSTICK_TYPE_GAMECONTROLLER;
    desc.naxes = SDL_CONTROLLER_AXIS_MAX;
    desc.nbuttons = buttons;
    desc.vendor_id = 0x045e;
    desc.product_id = 0x028e;
    desc.button_mask = (1u << buttons) - 1;
    desc.axis_mask = (1u << SDL_CONTROLLER_AXIS_MAX) - 1;
    desc.name = "Xbox 360 Controller";
    desc.Rumble = canRumble;

    int index = SDL_JoystickAttachVirtualEx(&desc);
    SDL_Joystick* pad = index >= 0 ? SDL_JoystickOpen(index) : nullptr;
    if (pad == nullptr) {
        SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "GpuVM: can't add gamepad %d: %s", slot, SDL_GetError());
        if (index >= 0) {
            SDL_JoystickDetachVirtual(index);
        }
        return nullptr;
    }
    SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION, "GpuVM: gamepad %d from the app", slot);
    return pad;
}

void detach(int slot)
{
    SDL_Joystick* pad = s_Pads[slot];
    if (pad == nullptr) {
        return;
    }
    s_Pads[slot] = nullptr;
    // Its motors too: the end of a rumble that comes later finds no gamepad, and the app would go on with it when the
    // gamepad comes back.
    sendRumble(slot, 0, 0);
    SDL_JoystickID id = SDL_JoystickInstanceID(pad);
    SDL_JoystickClose(pad);
    // Device indexes move as gamepads come and go: found again by its id.
    for (int i = 0; i < SDL_NumJoysticks(); i++) {
        if (SDL_JoystickGetDeviceInstanceID(i) == id) {
            SDL_JoystickDetachVirtual(i);
            break;
        }
    }
    SDL_LogInfo(SDL_LOG_CATEGORY_APPLICATION, "GpuVM: gamepad %d gone from the app", slot);
}

int SDLCALL dropOfSlot(void* slot, SDL_Event* event)
{
    if (event->type != SDL_USEREVENT || event->user.code != SDL_CODE_GPUVM_COMMAND) {
        return 1;
    }
    QJsonObject* command = (QJsonObject*)event->user.data1;
    if (command->value("type") != QLatin1String("gamepad") || command->value("slot").toInt(-1) != *(const int*)slot) {
        return 1;
    }
    delete command;
    return 0;
}

Sint16 trigger(quint8 value)
{
    return (Sint16)(value * 257 - 32768);
}

}

bool parseGamepad(const QJsonObject& message, AppGamepad& pad)
{
    int slot, buttons, lt, rt, lx, ly, rx, ry;
    if (!message.value("on").isBool() || !readInt(message, "slot", 0, kMaxAppGamepads - 1, slot)) {
        return false;
    }
    pad = AppGamepad();
    pad.slot = slot;
    pad.on = message.value("on").toBool();
    if (!pad.on) {
        return true;
    }
    if (!readInt(message, "buttons", 0, 0xffff, buttons) ||
            !readInt(message, "lt", 0, 255, lt) || !readInt(message, "rt", 0, 255, rt) ||
            !readInt(message, "lx", -32768, 32767, lx) || !readInt(message, "ly", -32768, 32767, ly) ||
            !readInt(message, "rx", -32768, 32767, rx) || !readInt(message, "ry", -32768, 32767, ry)) {
        return false;
    }
    pad.buttons = (quint16)buttons;
    pad.lt = (quint8)lt;
    pad.rt = (quint8)rt;
    pad.lx = (qint16)lx;
    pad.ly = (qint16)ly;
    pad.rx = (qint16)rx;
    pad.ry = (qint16)ry;
    return true;
}

void dropQueuedGamepad(int slot)
{
    SDL_FilterEvents(dropOfSlot, &slot);
}

void applyGamepad(const AppGamepad& pad)
{
    if (!pad.on) {
        detach(pad.slot);
        SDL_JoystickUpdate();
        return;
    }
    SDL_Joystick*& joystick = s_Pads[pad.slot];
    if (joystick == nullptr && (joystick = attach(pad.slot)) == nullptr) {
        return;
    }
    SDL_LockJoysticks();
    for (const Button& button : k_Buttons) {
        SDL_JoystickSetVirtualButton(joystick, button.sdl, (pad.buttons & button.xinput) ? SDL_PRESSED : SDL_RELEASED);
    }
    SDL_JoystickSetVirtualAxis(joystick, SDL_CONTROLLER_AXIS_LEFTX, pad.lx);
    // SDL's Y axes point down. ~y is -1 - y, which has a value for -32768 too.
    SDL_JoystickSetVirtualAxis(joystick, SDL_CONTROLLER_AXIS_LEFTY, (Sint16)~pad.ly);
    SDL_JoystickSetVirtualAxis(joystick, SDL_CONTROLLER_AXIS_RIGHTX, pad.rx);
    SDL_JoystickSetVirtualAxis(joystick, SDL_CONTROLLER_AXIS_RIGHTY, (Sint16)~pad.ry);
    SDL_JoystickSetVirtualAxis(joystick, SDL_CONTROLLER_AXIS_TRIGGERLEFT, trigger(pad.lt));
    SDL_JoystickSetVirtualAxis(joystick, SDL_CONTROLLER_AXIS_TRIGGERRIGHT, trigger(pad.rt));
    SDL_UnlockJoysticks();
    SDL_JoystickUpdate();
}

bool rumbleGamepad(SDL_GameController* controller, quint16 low, quint16 high)
{
    SDL_JoystickID id = SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(controller));
    for (int slot = 0; slot < kMaxAppGamepads; slot++) {
        if (s_Pads[slot] != nullptr && SDL_JoystickInstanceID(s_Pads[slot]) == id) {
            sendRumble(slot, low, high);
            return true;
        }
    }
    return false;
}

void releaseGamepads()
{
    for (int slot = 0; slot < kMaxAppGamepads; slot++) {
        detach(slot);
    }
}

}
