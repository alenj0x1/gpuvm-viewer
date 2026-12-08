#pragma once

namespace GpuVM {

// Call before SDL starts: SDL's keyboard grab then keeps from Windows only the releases of keys whose press it kept.
void guardKeyboardGrab();

}
