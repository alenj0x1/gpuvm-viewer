// GpuVM viewer: what a streaming session tells the GpuVM app. Upstream files only call these functions, so the
// fork's footprint in them stays a few lines each (easier to carry to every new Moonlight version).

#pragma once

#include <SDL.h>

class Session;

namespace GpuVM {

// Right after a session object exists: forwards its stages, errors and end to the app. When the session is done
// the viewer sends "ended" (reason "closed", or "error" after a failure) and exits with 0 or 1.
void attachSession(Session* session);

// The streaming window was created, moved, resized or changed mode (its actual SDL flags are reported).
void reportWindow(SDL_Window* window);

// The first picture was presented (the app swaps its waiting screen for the stream at this moment).
void reportFirstFrame();

// Hides the window from the screen (DWM cloak: it keeps rendering) until the next frame is presented, at most
// 1.5 s. Going full screen rebuilds the renderer, and until its first frame the old picture showed at the old size.
void cloakUntilNextFrame(SDL_Window* window);
// Called once the old renderer is gone: from now on a presented frame lifts the cloak.
void uncloakOnNextFrame();

// The app's "show" and "reveal". With activate false ("activate": false, sent while the person types in another
// program) the window is shown without taking the keyboard and without coming to the front by itself (the app places
// it), and a pending cloak doesn't take the keyboard either when it lifts.
void showWindow(SDL_Window* window, bool activate);

// A frame was presented: reports the first one and lifts a pending cloak.
void framePresented();

// Once a second while streaming: what the panel shows.
void reportStats(double receivedFps, double renderedFps, double networkDropPercent, double decodeMs,
                 double renderMs, double hostLatencyMs, double networkLatencyMs);

// The session ended: "closed" or "error". Sent once.
void reportEnded(const char* reason);

// Take control from an agent (GpuVM's agent.rs): while the app asks for it ("agent-watch"), the person only watches.
// Their input over the picture is not sent to the machine (the agent's cursor and keys are left alone); a deliberate
// one - a click or a tap, or with the window focused a key, the wheel or a controller button - is reported as "input" (nothing
// else: no keys, no positions) and is itself swallowed: it takes control, it doesn't act. Moving the mouse over the
// picture never counts (2026-11-21: crossing the viewer on the way to another window paused the agent), nor do the
// viewer's own shortcuts or a modifier pressed alone; Ctrl+Alt+Shift+A gives the machine back ("agent-resume"). Releases
// (key up, button up) always go through, so nothing stays held down in the machine. Reporting
// turns watching off here at once, so the person's next input reaches the machine whatever the app decides.
void setInputWatch(bool on);
void setHostCursor(bool visible);
bool watchingInput();
void reportInput();

// A key pressed (not a modifier) while the keyboard really holds Ctrl, Alt and Shift: true, and those bits are set in
// the event if SDL's own state had lost them. SDL forgets held keys when its window loses the foreground (another
// window activated as the picture appeared), so the modifiers of a shortcut pressed then never reached its state.
bool syncShortcutModifiers(SDL_KeyboardEvent* key);

}
