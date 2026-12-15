#include "camera.h"
#include <raymath.h>
#include <cmath>

void RaceCamera::Cycle()
{
    view = static_cast<View>((static_cast<int>(view) + 1) % 3);
    Reset();
}

Camera3D RaceCamera::Update(const CarState& car, float dt)
{
    const Vector3 forward = Forward(car.heading);
    if (view != View::Chase) {
        const bool cockpit = view == View::Cockpit;
        Vector3 seat = Vector3Add(car.position, Vector3Scale(forward, cockpit ? 0.26f : 1.24f));
        if (cockpit) seat = Vector3Subtract(seat, Vector3Scale(Right(car.heading), 0.34f));
        seat.y += cockpit ? 1.14f : 0.90f;
        Vector3 look = Vector3Add(seat, Vector3Scale(forward, 10.0f));
        look.y -= 0.30f + 10 * (car.pitch + car.gradePitch);
        Vector3 up = Vector3Add({0, 1, 0}, Vector3Scale(Right(car.heading), car.roll));
        return {seat, look, up, cockpit ? 69.0f : 63.0f, CAMERA_PERSPECTIVE};
    }
    Vector3 desiredEye = Vector3Subtract(car.position, Vector3Scale(forward, 7.0f + car.speed * 0.025f));
    desiredEye.y += 3.05f;
    Vector3 desiredTarget = Vector3Add(car.position, Vector3Scale(forward, 5.0f));
    desiredTarget.y += 0.95f;
    eye = initialized ? Vector3Lerp(eye, desiredEye, 1.0f - std::exp(-9.0f * dt)) : desiredEye;
    target = initialized ? Vector3Lerp(target, desiredTarget, 1.0f - std::exp(-13.0f * dt)) : desiredTarget;
    initialized = true;
    return {eye, target, {0, 1, 0}, 59 + 8 * Clamp(car.speed / 65, 0, 1), CAMERA_PERSPECTIVE};
}
