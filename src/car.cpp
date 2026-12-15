#include "car.h"
#include <raymath.h>
#include <rlgl.h>
#include <cmath>
#include <initializer_list>

Vector3 Forward(float heading) { return {-std::sin(heading), 0, std::cos(heading)}; }
Vector3 Right(float heading) { return {-std::cos(heading), 0, -std::sin(heading)}; }

CarState Interpolate(const CarState& before, const CarState& after, float alpha)
{
    CarState result = after;
    result.position = Vector3Lerp(before.position, after.position, alpha);
    result.heading = Lerp(before.heading, after.heading, alpha);
    return result;
}

void DrawCar(const CarState& car)
{
    rlPushMatrix();
    rlTranslatef(car.position.x, car.position.y, car.position.z);
    rlRotatef(-car.heading * RAD2DEG, 0, 1, 0);
    DrawCube({0, 0.53f, 0}, 1.8f, 0.52f, 4.1f, GRAY);
    DrawCube({0, 0.91f, -0.22f}, 1.52f, 0.47f, 1.85f, DARKGRAY);
    for (float x : {-0.89f, 0.89f}) {
        for (float z : {-1.23f, 1.23f}) {
            DrawCylinderEx({x - 0.14f, 0.33f, z}, {x + 0.14f, 0.33f, z},
                           0.33f, 0.33f, 12, {28, 29, 34, 255});
        }
    }
    rlPopMatrix();
}
