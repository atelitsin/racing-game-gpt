#include "camera.h"
#include "physics.h"

#include <algorithm>
#include <string_view>

int main(int argc, char** argv)
{
    const bool smoke = argc == 2 && std::string_view(argv[1]) == "--smoke";
    int frames = smoke ? 180 : -1;
    InitWindow(1280, 720, "Alpine Racing");
    SetTargetFPS(60);
    constexpr double step = 1.0 / 120.0;
    double accumulator = 0;
    CarState car, previous;
    RaceCamera camera;
    while (!WindowShouldClose() && frames != 0) {
        const float dt = std::min(GetFrameTime(), 0.1f);
        accumulator += dt;
        const DriverInput input = smoke ? DriverInput{frames > 60 ? 1.f : 0.f,
                                                       frames <= 60 ? 1.f : 0.f, 0.4f}
                                        : ReadInput();
        while (accumulator >= step) {
            previous = car;
            StepCar(car, input, step);
            accumulator -= step;
        }
        const CarState shown = Interpolate(previous, car, float(accumulator / step));
        BeginDrawing();
        ClearBackground({154, 195, 220, 255});
        BeginMode3D(camera.Update(shown, dt));
        DrawPlane({0, -0.02f, 0}, {1000, 1000}, {91, 126, 74, 255});
        DrawGrid(100, 4);
        DrawCar(shown);
        EndMode3D();
        DrawText(TextFormat("%03d km/h", int(shown.speed * 3.6f)), 32, 32, 30, RAYWHITE);
        DrawFPS(32, 70);
        EndDrawing();
        if (frames > 0) --frames;
    }
    CloseWindow();
    return smoke && (car.position.z < 1.f || car.heading < 0.1f || car.speed > 5.f);
}
