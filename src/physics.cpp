#include "physics.h"
#include <raymath.h>
#include <algorithm>
#include <cmath>

void StepCar(CarState& car, const DriverInput& input, float dt)
{
    const float acceleration = 7.5f * input.throttle - 12.0f * input.brake - 0.16f * car.speed;
    car.speed = std::max(0.0f, car.speed + acceleration * dt);
    car.steering = Lerp(car.steering, input.steering, 1.0f - std::exp(-8.0f * dt));
    const float angle = car.steering * 0.5f / (1.0f + 0.045f * car.speed);
    car.heading += std::tan(angle) * car.speed * dt / 2.46f;
    car.position = Vector3Add(car.position, Vector3Scale(Forward(car.heading), car.speed * dt));
}
