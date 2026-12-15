#pragma once
#include <raylib.h>

struct CarState {
    Vector3 position{};
    float heading{};
    float speed{};
    float steering{};
};

Vector3 Forward(float heading);
Vector3 Right(float heading);
CarState Interpolate(const CarState& before, const CarState& after, float alpha);
void DrawCar(const CarState& car);
