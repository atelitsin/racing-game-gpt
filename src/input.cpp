#include "input.h"
#include <raylib.h>

DriverInput ReadInput()
{
    const bool left = IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT);
    const bool right = IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT);
    return {float(IsKeyDown(KEY_W) || IsKeyDown(KEY_UP)),
            float(IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN)),
            float(right) - float(left)};
}
