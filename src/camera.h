#pragma once
#include "car.h"

enum class View { Chase, Cockpit, Hood };

class RaceCamera {
public:
    Camera3D Update(const CarState& car, float dt);
    void Cycle();
    void Reset() { initialized = false; }
    View Mode() const { return view; }

private:
    Vector3 eye{};
    Vector3 target{};
    View view{View::Chase};
    bool initialized{};
};
