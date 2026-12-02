// GpuVM viewer: keeps the PC's NVIDIA GPU at full clocks while a machine streams.
//
// The machine's GPU is a partition of the PC's. NVIDIA's driver picks its clocks from what the PC's own programs ask
// for, and the machine's drawing, capture and encoding don't count: with only the viewer's light work it drops to
// P5 (~210 MHz) after a while, the machine's frames take ~15 ms more on the GPU, the capture falls to ~60 fps and
// Windows hands over half-drawn frames (black wedges). The driver's low-latency boost (NvAPI_D3D_SetSleepMode) asks
// for full clocks for as long as this process holds the device; nothing is saved in the driver's settings.

#pragma once

namespace GpuVM {

// On: a small D3D11 device on the PC's NVIDIA GPU with the boost requested. Off: released. No-op without NVIDIA.
void keepGpuClocksUp(bool on);

}
