# GpuVM Viewer

GpuVM's viewer is a fork of [Moonlight PC](https://github.com/moonlight-stream/moonlight-qt) (GPL-3.0). It only
streams: the GpuVM app starts it, shows the progress, errors and the side panel, and talks to it over a private pipe.
Everything Moonlight does well (decoding, input, audio) stays as upstream wrote it.

## What changes from upstream

GpuVM's own code lives in `app/gpuvm/`; upstream files only call it, a few lines each:

| File | Change |
|---|---|
| `app/gpuvm/bridge.*` | The private pipe to the GpuVM app (client side, token from the environment, fixed message list). |
| `app/gpuvm/gamepads.*` | Gamepads the GpuVM app reads and hands over (`gamepad`), each an SDL virtual gamepad here, so upstream's code handles it like any other; its rumble goes back (`rumble`). When the person leaves the picture (`away`), what a gamepad had waiting is dropped, so a stalled viewer can't press it later. In an AppContainer none of SDL's drivers gets a gamepad from Windows, so there they stay off. |
| `app/gpuvm/viewport.*` | The picture's area: the side panel takes the right part of the window and the picture slides aside. |
| `app/gpuvm/sessionhooks.*` | Stages, errors, window, first picture and stats sent to the app. The app's `show` and `reveal` with `"activate": false` (sent while the person types in another program) show the window without taking the keyboard or coming to the front by itself (the app places it), and `focus` with it does nothing. |
| `app/gpuvm/gpuclock.*` | While streaming, the PC's NVIDIA GPU stays at full clocks (the driver's low-latency boost on a small D3D11 device, `NvAPI_D3D_SetSleepMode`; nothing saved in the driver's settings): the driver doesn't count a machine's work in a GPU partition, so it dropped to ~210 MHz and the machine's capture fell to ~60 fps with half-drawn frames (GpuVM lab 089). |
| `app/gpuvm/capture.*`, `mp4writer.*`, `recordfile.*`, `aacencoder.*`, `audiotrack.*` | Screenshots (also of a 4:4:4 picture, in full colour), recordings and the last seconds, written as MP4 by our own writer (sound as AAC). An H.264 4:2:0 stream goes in as it comes; a 4:4:4 or HEVC/AV1 one is turned into H.264 4:2:0 so every Windows player opens it: at 60 fps while recording, or at the stream's rate after it stops (the packets wait in a file next to the recording), as `capture-setup`'s `recordFps` says. |
| `app/gpuvm/transcoder.*` | Re-encoding with Windows' H.264 encoder on the CPU (the GPU's encoder makes the machines' pictures): light recordings of an agent's work (`record` with `light`, one frame every 1/30 s, 10-35x smaller, GpuVM lab 061) and the person's recordings of a 4:4:4 or HEVC/AV1 stream. 8-bit 4:2:0 and 4:4:4 input (4:4:4's chroma averaged per 2x2 block). |
| `app/main.cpp`, `app/path.*` | Own settings, saved hosts, logs and caches, all in the folder GpuVM names in `GPUVM_VIEWER_DATA` (inside the viewer's AppContainer folder, where GpuVM runs it); bridge start and stop; hidden Qt window. |
| `app/backend/identitymanager.*`, `app/cli/pair.cpp` | When GpuVM runs it, the client identity is never read from or written to the settings: a stream gets the machine's identity through an inherited pipe (`--gpuvm-identity-in <handle>`), and `pair` makes a new one in memory and hands it back the same way once paired (`--gpuvm-identity-out <handle>`). |
| `app/backend/nvhttp.cpp`, `app/backend/nvcomputer.cpp` | Requests carry no credentials and an authentication challenge gets a throwaway name, never the Windows logon; the `LocalIP` and `ExternalIP` a host reports are ignored, only the address GpuVM gave is used. |
| `app/streaming/session.*` | Bridge hooks, commands from the app, window title. GpuVM asks for 4:4:4 on every PC: where the GPU can't decode a 4:4:4 format it is dropped for 4:2:0, never decoded on the CPU. With two screens, the click that brings the other window to the front reaches the machine (`SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH`). |
| `app/streaming/input/*` | Ctrl+Alt+Shift+G opens the panel; mouse and touch follow the picture's area. With the mouse held for games, Ctrl+Alt+Shift+C frees it like Ctrl+Alt+Shift+Z (there is no cursor to show). In full screen the pointer stays on the picture with any number of monitors: the sandboxed viewer can't clip the pointer (ClipCursor), so it reports the area to GpuVM (`pointer-fence`), which clips it while the window is in front. A machine's second screen (`--gpuvm-screens 2`, `--gpuvm-second-screen`): no clip so the pointer moves between the two windows, and the second window leaves the gamepads to the main one. |
| `app/gpuvm/keyboardhook.*`, `app/main.cpp` | SDL's keyboard grab hook is wrapped (Detours on `SetWindowsHookExW`, before SDL starts): Windows doesn't always run the sandboxed viewer's hook for a press but does for the release, and SDL swallowed releases of Ctrl, Alt, Win, Tab and Escape whose press it never got, so Windows kept them held for every program. A release whose press the hook didn't get goes on to Windows. |
| `app/streaming/video/*` | First picture presented and stats; the picture's area in every Windows renderer, redrawn while it moves; graphite around the picture. |
| `app/gpuvm/hoststore.*`, `app/backend/computermanager.*` | The saved hosts are shared by every viewer running in the same folder (GpuVM gives each machine its own): each save happens under a lock file, merged with what is on disk (hosts other viewers added stay, hosts they removed stay removed, only the fields this viewer changed are its own). A deleted machine's saved host goes with its folder, which GpuVM removes. |
| `app/backend/computerseeker.cpp`, `app/cli/pair.cpp` | With `--gpuvm-host-id`, `pair` and `stream` take the host that answers at the address with that Sunshine id (asked every time), never another saved host that once had the address; `pair` of a host already paired succeeds. |
| `app/gui/main.qml`, `app/gui/StreamSegue.qml` | Hidden window and no dialogs when GpuVM drives the viewer; no Moonlight update check. |

When GpuVM runs it, the viewer's exit code is 0 after a normal end (or a quit the app asked for) and 1 after an
error; its last message is `ended` with `reason` `closed` or `error`.
| `app/moonlight.ico`, `app/res/moonlight.svg` | GpuVM's icon. |

## Build (Windows)

Requirements: Visual Studio 2022 Build Tools (MSVC), Qt 6.12.0 for MSVC 2022 x64 in `C:\Qt`, 7-Zip on the PATH.

```powershell
git submodule update --init --recursive
powershell .\setup-deps.ps1
gpuvm\build.cmd Release
```

The result is `build\deploy-x64-release`; GpuVM ships it as `viewer\GpuVMViewer.exe`. `gpuvm\publish.ps1` copies it into
GpuVM's repo (`..\gpu-vm\viewer`, with a `VERSION` file: upstream tag and this fork's commit).

## Following upstream

The fork is a small patch set on top of an upstream tag, kept on the `gpuvm` branch:

```powershell
git fetch upstream --tags
git rebase --onto vX.Y.Z v6.2.0 gpuvm
```

After every new upstream version: build, run GpuVM's latency and smoothness labs (020, 021) and the bridge smoke test
(lab 039) before shipping it.

## License

GPL-3.0, like Moonlight. The source of every viewer build GpuVM ships is published. GpuVM itself (MIT) is a separate
program that only talks to the viewer over a pipe.
