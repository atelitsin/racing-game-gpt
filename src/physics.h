#pragma once
#include "car.h"
#include "input.h"

struct Surface {
    float grip{1};
    float resistance{};
    float grade{};
};

void StepCar(CarState& car, const CarSpec& spec, const DriverInput& input, float dt,
             Surface surface = {});
