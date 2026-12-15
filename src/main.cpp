#include "camera.h"
#include "track.h"
#include <raymath.h>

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
    const auto tracks = LoadTracks(assets / "tracks");
    const Track& track = tracks.front();
    InitWindow(1280, 720, "Alpine Racing");
    SetTargetFPS(60);
    constexpr double step = 1.0 / 120.0;
    double accumulator = 0;
    CarState car = track.StartingCar(), previous = car;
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
            const auto road = track.Sample(car.position);
            auto surface = road.surface;
            surface.grade *= Vector3DotProduct(road.road.tangent, Forward(car.heading));
            StepCar(car, spec, input, step, surface);
            car.position.y = track.Sample(car.position).road.center.y;
            pendingShift = 0;
            pendingTransmission = false;
            accumulator -= step;
        }
        const CarState shown = Interpolate(previous, car, float(accumulator / step));
        BeginDrawing();
        ClearBackground({154, 195, 220, 255});
        BeginMode3D(camera.Update(shown, dt));
        track.Draw();
        DrawCar(shown, spec);
        EndMode3D();
        DrawText(TextFormat("%03d km/h", int(shown.speed * 3.6f)), 32, 32, 30, RAYWHITE);
        DrawText(TextFormat("%d RPM  /  %d", int(shown.rpm), shown.gear + 1), 32, 70, 24, RAYWHITE);
        DrawFPS(32, 104);
        EndDrawing();
        if (frames > 0) --frames;
    }
    CloseWindow();
    if (smoke) {
        LapProgress lap, shortcut;
        Vector3 before = track.StartingCar().position;
        const auto& points = track.Points();
        bool finish = false;
        for (std::size_t i = 1; i <= points.size() + 1; ++i) {
            const Vector3 after = points[i % points.size()].center;
            finish = lap.Update(track, before, after);
            before = after;
        }
        shortcut.Update(track, track.StartingCar().position, points[1].center);
        if (shortcut.Update(track, points.back().center, points[1].center) || !finish) return 1;
        const auto edge = Vector3Add(points[0].center, Vector3Scale(points[0].right, points[0].width));
        if (track.Sample(edge).surface.resistance <= 0 || !track.Sample(points[0].center).onRoad) return 1;
        std::cout << track.Name() << " / " << track.Length() << " m / " << track.GateCount() << " gates\n";
    }
    return 0;
}
catch (const std::exception& error)
{
    std::cerr << error.what() << '\n';
    return 1;
}
