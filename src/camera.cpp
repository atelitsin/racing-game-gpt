#include "camera.h"
#include <raymath.h>
#include <cmath>

Camera3D RaceCamera::Update(const CarState& car, float dt)
{
    const Vector3 forward = Forward(car.heading);
    Vector3 desiredEye = Vector3Subtract(car.position, Vector3Scale(forward, 7.2f));
    desiredEye.y += 3.2f;
    Vector3 desiredTarget = Vector3Add(car.position, Vector3Scale(forward, 5.0f));
    desiredTarget.y += 0.9f;
    eye = initialized ? Vector3Lerp(eye, desiredEye, 1.0f - std::exp(-9.0f * dt)) : desiredEye;
    target = initialized ? Vector3Lerp(target, desiredTarget, 1.0f - std::exp(-13.0f * dt)) : desiredTarget;
    initialized = true;
    return {eye, target, {0, 1, 0}, 60, CAMERA_PERSPECTIVE};
}
