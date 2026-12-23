// app/gpuvm/gamepads.* against the real SDL, with a stand-in for the bridge: what the app sends is what SDL reports
// back as a gamepad, and its rumble goes to the app. Run by gpuvm\test-gamepads.cmd.

#include "gpuvm/bridge.h"
#include "gpuvm/gamepads.h"
#include "SDL_compat.h"

#include <QJsonDocument>
#include <QList>
#include <cstdio>

static QList<QJsonObject> s_Sent;

GpuVM::Bridge& GpuVM::Bridge::instance()
{
    static Bridge bridge;
    return bridge;
}

void GpuVM::Bridge::send(const QString& type, const QJsonObject& fields)
{
    QJsonObject message = fields;
    message["type"] = type;
    s_Sent.append(message);
}

static int s_Failed = 0;

static void check(bool ok, const char* what)
{
    printf("%s  %s\n", ok ? "ok  " : "FAIL", what);
    s_Failed += ok ? 0 : 1;
}

static bool parses(const char* json)
{
    GpuVM::AppGamepad pad;
    return GpuVM::parseGamepad(QJsonDocument::fromJson(json).object(), pad);
}

static void send(const char* json)
{
    GpuVM::AppGamepad pad;
    if (GpuVM::parseGamepad(QJsonDocument::fromJson(json).object(), pad)) {
        GpuVM::applyGamepad(pad);
    }
    else {
        check(false, json);
    }
}

static void queue(const char* json)
{
    SDL_Event event = {};
    event.type = SDL_USEREVENT;
    event.user.code = GpuVM::SDL_CODE_GPUVM_COMMAND;
    event.user.data1 = new QJsonObject(QJsonDocument::fromJson(json).object());
    SDL_PushEvent(&event);
}

static int count(Uint32 type)
{
    SDL_Event event;
    int found = 0;
    SDL_PumpEvents();
    while (SDL_PeepEvents(&event, 1, SDL_GETEVENT, type, type) > 0) {
        found++;
    }
    return found;
}

#define REST "\"buttons\":0,\"lt\":0,\"rt\":0,\"lx\":0,\"ly\":0,\"rx\":0,\"ry\":0}"

int main(int, char**)
{
    check(parses("{\"slot\":0,\"on\":false}"), "a gone gamepad needs only its slot");
    check(parses("{\"slot\":3,\"on\":true," REST), "a gamepad at rest");
    check(!parses("{\"slot\":4,\"on\":true," REST), "no fifth gamepad");
    check(!parses("{\"slot\":-1,\"on\":false}"), "no negative slot");
    check(!parses("{\"slot\":0,\"on\":1," REST), "on is a boolean");
    check(!parses("{\"slot\":0,\"on\":true}"), "a gamepad without its state");
    check(!parses("{\"slot\":0,\"on\":true,\"buttons\":65536,\"lt\":0,\"rt\":0,\"lx\":0,\"ly\":0,\"rx\":0,\"ry\":0}"), "buttons out of range");
    check(!parses("{\"slot\":0,\"on\":true,\"buttons\":0,\"lt\":0,\"rt\":0,\"lx\":32768,\"ly\":0,\"rx\":0,\"ry\":0}"), "axis out of range");
    check(!parses("{\"slot\":0,\"on\":true,\"buttons\":0,\"lt\":0.5,\"rt\":0,\"lx\":0,\"ly\":0,\"rx\":0,\"ry\":0}"), "trigger not whole");

    GpuVM::Bridge::instance();
    for (const char* driver : { "SDL_XINPUT_ENABLED", "SDL_JOYSTICK_WGI", "SDL_JOYSTICK_HIDAPI", "SDL_JOYSTICK_RAWINPUT",
                                "SDL_DIRECTINPUT_ENABLED", "SDL_JOYSTICK_DIRECTINPUT", "SDL_JOYSTICK_GAMEINPUT" }) {
        SDL_SetHint(driver, "0");
    }
    SDL_SetHint(SDL_HINT_AUTO_UPDATE_JOYSTICKS, "0");
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    check(SDL_InitSubSystem(SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER) == 0, "SDL starts");
    check(SDL_NumJoysticks() == 0, "none of SDL's drivers gives a gamepad");

    send("{\"slot\":0,\"on\":true," REST);
    send("{\"slot\":2,\"on\":true," REST);
    check(count(SDL_CONTROLLERDEVICEADDED) == 2, "two gamepads arrive");
    check(SDL_NumJoysticks() == 2 && SDL_IsGameController(0) && SDL_IsGameController(1), "SDL takes them as gamepads");
    SDL_GameController* first = SDL_GameControllerOpen(0);
    SDL_GameController* second = SDL_GameControllerOpen(1);
    check(SDL_GameControllerGetType(first) == SDL_CONTROLLER_TYPE_VIRTUAL, "of the type the viewer reports as Xbox");
    check(SDL_GameControllerHasRumble(first), "that can rumble");
    check(SDL_GameControllerGetAxis(first, SDL_CONTROLLER_AXIS_TRIGGERLEFT) == 0, "triggers at rest are 0");

    const struct { int xinput; SDL_GameControllerButton sdl; } buttons[] = {
        { 0x0001, SDL_CONTROLLER_BUTTON_DPAD_UP }, { 0x0002, SDL_CONTROLLER_BUTTON_DPAD_DOWN },
        { 0x0004, SDL_CONTROLLER_BUTTON_DPAD_LEFT }, { 0x0008, SDL_CONTROLLER_BUTTON_DPAD_RIGHT },
        { 0x0010, SDL_CONTROLLER_BUTTON_START }, { 0x0020, SDL_CONTROLLER_BUTTON_BACK },
        { 0x0040, SDL_CONTROLLER_BUTTON_LEFTSTICK }, { 0x0080, SDL_CONTROLLER_BUTTON_RIGHTSTICK },
        { 0x0100, SDL_CONTROLLER_BUTTON_LEFTSHOULDER }, { 0x0200, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER },
        { 0x1000, SDL_CONTROLLER_BUTTON_A }, { 0x2000, SDL_CONTROLLER_BUTTON_B },
        { 0x4000, SDL_CONTROLLER_BUTTON_X }, { 0x8000, SDL_CONTROLLER_BUTTON_Y },
    };
    bool each = true;
    for (const auto& button : buttons) {
        GpuVM::AppGamepad pad;
        pad.on = true;
        pad.buttons = (quint16)button.xinput;
        GpuVM::applyGamepad(pad);
        for (int b = 0; b <= SDL_CONTROLLER_BUTTON_DPAD_RIGHT; b++) {
            each = each && (SDL_GameControllerGetButton(first, (SDL_GameControllerButton)b) != 0) == (b == button.sdl);
        }
    }
    check(each, "each button is that button and no other");

    send("{\"slot\":0,\"on\":true,\"buttons\":0,\"lt\":255,\"rt\":128,\"lx\":-32768,\"ly\":32767,\"rx\":32767,\"ry\":-32768}");
    check(SDL_GameControllerGetAxis(first, SDL_CONTROLLER_AXIS_TRIGGERLEFT) == 32767, "a trigger all the way");
    check(qAbs(SDL_GameControllerGetAxis(first, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) - 16447) < 130, "a trigger halfway");
    check(SDL_GameControllerGetAxis(first, SDL_CONTROLLER_AXIS_LEFTX) == -32768, "left stick to the left");
    check(SDL_GameControllerGetAxis(first, SDL_CONTROLLER_AXIS_LEFTY) == -32768, "left stick up");
    check(SDL_GameControllerGetAxis(first, SDL_CONTROLLER_AXIS_RIGHTX) == 32767, "right stick to the right");
    check(SDL_GameControllerGetAxis(first, SDL_CONTROLLER_AXIS_RIGHTY) == 32767, "right stick down");
    check(SDL_GameControllerGetAxis(second, SDL_CONTROLLER_AXIS_LEFTX) == 0, "the other gamepad stays at rest");
    check(count(SDL_CONTROLLERAXISMOTION) >= 6, "and SDL reports the movement");

    check(GpuVM::rumbleGamepad(second, 1000, 65535), "a rumble of the app's gamepad");
    check(s_Sent.size() == 1 && s_Sent[0]["type"] == "rumble" && s_Sent[0]["slot"] == 2 && s_Sent[0]["low"] == 1000 &&
          s_Sent[0]["high"] == 65535, "a rumble goes to the app with its slot");
    GpuVM::rumbleGamepad(second, 0, 0);
    check(s_Sent.size() == 2 && s_Sent[1]["low"] == 0 && s_Sent[1]["high"] == 0, "and so does its end");

    send("{\"slot\":0,\"on\":false}");
    check(count(SDL_CONTROLLERDEVICEREMOVED) == 1 && SDL_NumJoysticks() == 1, "one gamepad goes");
    check(s_Sent.size() == 3 && s_Sent[2]["slot"] == 0 && s_Sent[2]["low"] == 0 && s_Sent[2]["high"] == 0, "with its motors off");
    send("{\"slot\":2,\"on\":true,\"buttons\":4096,\"lt\":0,\"rt\":0,\"lx\":0,\"ly\":0,\"rx\":0,\"ry\":0}");
    check(SDL_GameControllerGetButton(second, SDL_CONTROLLER_BUTTON_A) == 1, "the other one goes on working");
    send("{\"slot\":0,\"on\":true," REST);
    check(count(SDL_CONTROLLERDEVICEADDED) == 1 && SDL_NumJoysticks() == 2, "and it comes back");

    count(SDL_USEREVENT);
    queue("{\"type\":\"gamepad\",\"slot\":0,\"on\":true,\"buttons\":4096}");
    queue("{\"type\":\"gamepad\",\"slot\":2,\"on\":true,\"buttons\":4096}");
    queue("{\"type\":\"place\",\"w\":1,\"h\":1}");
    queue("{\"type\":\"gamepad\",\"slot\":0,\"on\":true,\"buttons\":0}");
    GpuVM::dropQueuedGamepad(0);
    SDL_Event left[4];
    int kept = SDL_PeepEvents(left, 4, SDL_GETEVENT, SDL_USEREVENT, SDL_USEREVENT);
    check(kept == 2 && ((QJsonObject*)left[0].user.data1)->value("slot") == 2 &&
          ((QJsonObject*)left[1].user.data1)->value("type") == "place", "leaving drops what that gamepad had waiting and nothing else");

    SDL_GameControllerClose(first);
    SDL_GameControllerClose(second);
    GpuVM::releaseGamepads();
    check(SDL_NumJoysticks() == 0, "none is left at the end");
    SDL_Quit();
    printf("%d failed\n", s_Failed);
    return s_Failed ? 1 : 0;
}
