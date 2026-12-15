#pragma once
#include "car.h"

class RaceCamera {
public:
    Camera3D Update(const CarState& car, float dt);

private:
    Vector3 eye{};
    Vector3 target{};
    bool initialized{};
};
