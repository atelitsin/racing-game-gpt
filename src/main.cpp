#include "camera.h"
#include "physics.h"

#include <algorithm>
#include <string_view>
#include <filesystem>
#include <iostream>

int main(int argc, char** argv)
try
{
    const bool smoke = argc == 2 && std::string_view(argv[1]) == "--smoke";
    int frames = smoke ? 180 : -1;
    const auto assets = std::filesystem::path(GetApplicationDirectory()) / "assets";
    const CarSpec spec = LoadCar(assets / "cars/serein.car");
    InitWindow(1280, 720, "Alpine Racing");
    SetTargetFPS(60);
    constexpr double step = 1.0 / 120.0;
    double accumulator = 0;
    CarState car, previous;
    RaceCamera camera;
    int pendingShift = 0;
    bool pendingTransmission = false;
    while (!WindowShouldClose() && frames != 0) {
        const float dt = std::min(GetFrameTime(), 0.1f);
        accumulator += dt;
        DriverInput input = smoke ? DriverInput{frames > 60 ? 1.f : 0.f,
                                                       frames <= 60 ? 1.f : 0.f, 0.4f}
                                        : ReadInput();
        pendingShift = std::clamp(pendingShift + input.shift, -1, 1);
        pendingTransmission ^= input.toggleTransmission;
        while (accumulator >= step) {
            input.shift = pendingShift;
            input.toggleTransmission = pendingTransmission;
            previous = car;
            StepCar(car, spec, input, step);
            pendingShift = 0;
            pendingTransmission = false;
            accumulator -= step;
        }
        const CarState shown = Interpolate(previous, car, float(accumulator / step));
        BeginDrawing();
        ClearBackground({154, 195, 220, 255});
        BeginMode3D(camera.Update(shown, dt));
        DrawPlane({0, -0.02f, 0}, {1000, 1000}, {91, 126, 74, 255});
        DrawGrid(100, 4);
        DrawCar(shown, spec);
        EndMode3D();
        DrawText(TextFormat("%03d km/h", int(shown.speed * 3.6f)), 32, 32, 30, RAYWHITE);
        DrawText(TextFormat("%d RPM  /  %d", int(shown.rpm), shown.gear + 1), 32, 70, 24, RAYWHITE);
        DrawFPS(32, 104);
        EndDrawing();
        if (frames > 0) --frames;
    }
    CloseWindow();
    return smoke && (car.position.z < 1.f || car.heading < 0.1f || car.speed > 5.f);
}
catch (const std::exception& error)
{
    std::cerr << error.what() << '\n';
    return 1;
}
