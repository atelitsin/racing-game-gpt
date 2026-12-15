#include "hud.h"
#include <raymath.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {
constexpr double step = 1.0 / 120.0;

bool PadPressed(int button)
{
    return IsGamepadAvailable(0) && IsGamepadButtonPressed(0, button);
}

DriverInput FollowTrack(const Race& race, const CarSpec& spec)
{
    const auto& car = race.Car();
    const auto& track = race.Road();
    const auto road = track.Sample(car.position);
    const auto& points = track.Points();
    const float lookAhead = 7 + 0.21f * car.speed;
    const float targetDistance = std::fmod(road.road.distance + lookAhead, track.Length());
    const auto target = std::lower_bound(points.begin(), points.end(), targetDistance,
                                        [](const TrackPoint& p, float d) { return p.distance < d; });
    const auto goal = target == points.end() ? points.front().center : target->center;
    const auto delta = Vector3Subtract(goal, car.position);
    const float forward = Vector3DotProduct(Forward(car.heading), delta);
    const float right = Vector3DotProduct(Right(car.heading), delta);
    const float angle = std::atan2(2 * spec.wheelbase * right, forward * forward + right * right);
    const float maxSteering = spec.steeringAngle / (1 + spec.steeringSensitivity * car.speed);
    const float throttle = std::clamp((18.0f - car.speed) * 0.42f, 0.f, 1.f);
    const float brake = std::clamp((car.speed - 18.5f) * 0.32f, 0.f, 1.f);
    return {throttle, brake, std::clamp(angle / maxSteering, -1.0f, 1.0f)};
}

struct SmokeDirectory {
    std::filesystem::path path;

    explicit SmokeDirectory(bool enabled)
    {
        if (!enabled) return;
        const auto token = std::chrono::steady_clock::now().time_since_epoch().count();
        path = std::filesystem::temp_directory_path() / ("alpine-smoke-" + std::to_string(token));
        if (!std::filesystem::create_directory(path)) throw std::runtime_error("Cannot create smoke directory");
    }

    ~SmokeDirectory()
    {
        if (path.empty()) return;
        std::error_code error;
        std::filesystem::remove_all(path, error);
    }
};
}

int main(int argc, char** argv)
try {
    const bool smoke = argc == 2 && std::string_view(argv[1]) == "--smoke";
    const auto assets = std::filesystem::path(GetApplicationDirectory()) / "assets";
    const CarSpec spec = LoadCar(assets / "cars/serein.car");
    const auto tracks = LoadTracks(assets / "tracks");
    SmokeDirectory smokeDirectory(smoke);
    Race race(smoke ? smokeDirectory.path : RecordDirectory());
    race.Select(tracks.front());

    InitWindow(1280, 720, "Alpine Racing");
    if (!IsWindowReady()) return 1;
    SetTargetFPS(60);
    RaceCamera camera;
    int selection = 0, selectedTrack = 0;
    int pendingShift = 0, smokeFrames = 0;
    bool pendingTransmission = false, quit = false;
    double accumulator = 0;
    while (!quit && !WindowShouldClose()) {
        const float dt = std::min(GetFrameTime(), 0.1f);
        const auto phase = race.State();
        bool resetView = false;
        const bool start = PadPressed(GAMEPAD_BUTTON_MIDDLE_RIGHT);
        const bool confirm = IsKeyPressed(KEY_ENTER) || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_DOWN) ||
                             ((phase == Phase::Menu || phase == Phase::Finished) && start);
        const bool pause = IsKeyPressed(KEY_P) || start;
        if (phase == Phase::Menu) {
            if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_DOWN) ||
                PadPressed(GAMEPAD_BUTTON_LEFT_FACE_UP) || PadPressed(GAMEPAD_BUTTON_LEFT_FACE_DOWN)) {
                selection ^= 1;
            }
            const int direction = int(IsKeyPressed(KEY_RIGHT) || PadPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT))
                                - int(IsKeyPressed(KEY_LEFT) || PadPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT));
            if (direction != 0) {
                selectedTrack = (selectedTrack + direction + int(tracks.size())) % int(tracks.size());
                race.Select(tracks[selectedTrack]);
                resetView = true;
            }
            if (confirm || (smoke && smokeFrames == 5)) {
                if (selection == 1) quit = true;
                else { race.Start(); resetView = true; }
            }
        } else if (phase == Phase::Paused) {
            const int direction = int(IsKeyPressed(KEY_DOWN) || PadPressed(GAMEPAD_BUTTON_LEFT_FACE_DOWN))
                                - int(IsKeyPressed(KEY_UP) || PadPressed(GAMEPAD_BUTTON_LEFT_FACE_UP));
            selection = (selection + direction + 3) % 3;
            if (pause || (confirm && selection == 0)) race.Resume();
            else if (confirm) {
                if (selection == 1) race.Start();
                else race.BackToMenu();
                resetView = true;
                selection = 0;
            }
        } else if (phase == Phase::Finished) {
            if (confirm) { race.BackToMenu(); resetView = true; }
        } else if (pause) {
            race.Pause();
            selection = 0;
        }

        if (resetView) {
            camera = {};
            pendingShift = 0;
            pendingTransmission = false;
            accumulator = 0;
        }
        if (IsKeyPressed(KEY_C) || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)) camera.Cycle();
        DriverInput input = ReadInput();
        if (race.State() == Phase::Racing) {
            pendingShift = std::clamp(pendingShift + input.shift, -1, 1);
            pendingTransmission ^= input.toggleTransmission;
        }
        accumulator += smoke ? 0.5 : dt;
        while (accumulator >= step) {
            if (smoke) input = FollowTrack(race, spec);
            input.shift = pendingShift;
            input.toggleTransmission = pendingTransmission;
            race.Step(spec, input, step);
            pendingShift = 0;
            pendingTransmission = false;
            accumulator -= step;
        }

        const CarState shown = Interpolate(race.Previous(), race.Car(), float(accumulator / step));
        BeginDrawing();
        ClearBackground({113, 166, 192, 255});
        DrawRectangleGradientV(0, 0, GetScreenWidth(), GetScreenHeight(),
                               {113, 166, 192, 255}, {222, 226, 195, 255});
        BeginMode3D(camera.Update(shown, smoke ? 0.5f : dt));
        race.Road().Draw();
        if (camera.Mode() == View::Chase) DrawCar(shown, spec);
        EndMode3D();
        DrawHud(race, shown, spec, camera.Mode(), selection, tracks.size() > 1);
        EndDrawing();
        if (smoke && (++smokeFrames > 330 || race.State() == Phase::Finished)) break;
    }
    CloseWindow();

    if (smoke) {
        Race reopened(smokeDirectory.path);
        reopened.Select(race.Road());
        const auto& loaded = reopened.Best();
        std::cout << race.Road().Name() << " / " << race.Road().Length() << " m / "
                  << race.GatesPassed() << " of " << race.Road().GateCount() + 1 << " crossings / "
                  << race.Time() << " s\n";
        if (race.State() != Phase::Finished || !race.Saved() || loaded.size() != 1 ||
            loaded.front() != race.Time() || race.SessionBest() != race.Time()) return 1;
        race.BackToMenu();
        if (race.State() != Phase::Menu || race.Time() != 0) return 1;
    }
    return 0;
}
catch (const std::exception& error)
{
    std::cerr << error.what() << '\n';
    return 1;
}
