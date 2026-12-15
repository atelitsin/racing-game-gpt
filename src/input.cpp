#include "input.h"
#include <raylib.h>
#include <algorithm>
#include <cmath>

DriverInput ReadInput()
{
    const bool left = IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT);
    const bool right = IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT);
    DriverInput input{float(IsKeyDown(KEY_W) || IsKeyDown(KEY_UP)),
                      float(IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN)),
                      float(right) - float(left)};
    input.keyboardSteering = input.keyboardThrottle = input.keyboardBrake = true;
    input.handbrake = IsKeyDown(KEY_SPACE);
    input.shift = int(IsKeyPressed(KEY_ONE)) - int(IsKeyPressed(KEY_TWO));
    input.toggleTransmission = IsKeyPressed(KEY_M);
    if (IsGamepadAvailable(0)) {
        const float stick = GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_X);
        if (input.steering == 0 && std::abs(stick) > 0.13f) {
            input.keyboardSteering = false;
            input.steering = std::copysign((std::abs(stick) - 0.13f) / 0.87f, stick);
        }
        const auto trigger = [](int axis) {
            return std::clamp((GetGamepadAxisMovement(0, axis) + 1.0f) * 0.5f, 0.0f, 1.0f);
        };
        const float padThrottle = trigger(GAMEPAD_AXIS_RIGHT_TRIGGER);
        const float padBrake = trigger(GAMEPAD_AXIS_LEFT_TRIGGER);
        if (padThrottle > std::max(input.throttle, 0.02f)) {
            input.throttle = padThrottle;
            input.keyboardThrottle = false;
        }
        if (padBrake > std::max(input.brake, 0.02f)) {
            input.brake = padBrake;
            input.keyboardBrake = false;
        }
        input.handbrake |= IsGamepadButtonDown(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN);
        input.shift += int(IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_LEFT))
                     - int(IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_UP));
    }
    return input;
}
