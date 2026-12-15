#include "hud.h"
#include "audio.h"
#include <raymath.h>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string_view>

namespace {
constexpr double step = 1.0 / 120.0;

bool PadPressed(int button)
{
    return IsGamepadAvailable(0) && IsGamepadButtonPressed(0, button);
}

struct KeyboardPulses {
    float steering{}, throttle{}, brake{};

    static float Emit(float command, float& pending)
    {
        pending += command;
        if (std::abs(pending) < 1.0f) return 0;
        const float pulse = std::copysign(1.0f, pending);
        pending -= pulse;
        return pulse;
    }
};

float ApproachSpeed(const Track& track, float distance)
{
    // Allow time to brake before a bend using the curvature ahead, not current steering.
    float limit = 31.0f;
    for (float ahead = 0; ahead <= 115; ahead += 5) {
        const auto before = track.AtDistance(distance + ahead - 7);
        const auto after = track.AtDistance(distance + ahead + 7);
        const float curvature = Vector3Distance(before.tangent, after.tangent) / 14;
        const float bendSpeedSquared = 4.5f / std::max(curvature, 0.001f);
        limit = std::min(limit, std::sqrt(bendSpeedSquared + 2 * 4.3f * std::max(0.0f, ahead - 9)));
    }
    return limit;
}

DriverInput FollowTrack(const Race& race, const CarSpec& spec, KeyboardPulses& keys, bool fast)
{
    const auto& car = race.Car();
    const auto& track = race.Road();
    const auto road = track.Sample(car.position);
    const float lookAhead = 7 + (fast ? 0.43f : 0.21f) * car.speed;
    const auto goal = track.AtDistance(road.road.distance + lookAhead).center;
    const auto delta = Vector3Subtract(goal, car.position);
    const float forward = Vector3DotProduct(Forward(car.heading), delta);
    const float right = Vector3DotProduct(Right(car.heading), delta);
    const float angle = std::atan2(2 * spec.wheelbase * right, forward * forward + right * right);
    const float maxSteering = SteeringLimit(spec, car.speed);
    const float pace = fast ? ApproachSpeed(track, road.road.distance) : 15.5f;
    const float throttle = std::clamp((pace - car.speed) * 0.42f, 0.f, 1.f);
    const float brake = std::clamp((car.speed - pace - 0.5f) * 0.32f, 0.f, 1.f);
    DriverInput input{KeyboardPulses::Emit(throttle, keys.throttle), KeyboardPulses::Emit(brake, keys.brake),
                      KeyboardPulses::Emit(std::clamp(angle / maxSteering, -1.0f, 1.0f), keys.steering)};
    input.keyboardBrake = input.keyboardThrottle = input.keyboardSteering = true;
    return input;
}

void CheckSimulation(const Track& track, const CarSpec& spec)
{
    const auto& line = track.Points().front();
    const Vector3 ahead = Vector3Add(line.center, Vector3Scale(line.tangent, 2));
    const auto start = track.StartingCar();
    LapProgress shortcut;
    shortcut.Update(track, ahead, start.position);
    if (shortcut.Passed() != 0) throw std::runtime_error("Reverse crossing counted");
    shortcut.Update(track, start.position, ahead);
    shortcut.Update(track, start.position, ahead);
    if (shortcut.Passed() != 1) throw std::runtime_error("Shortcut counted");

    const auto verge = Vector3Add(line.center, Vector3Scale(line.right, line.width));
    const auto grass = track.Sample(verge);
    if (grass.onRoad || grass.surface.grip >= 1) throw std::runtime_error("Missing grass grip loss");
    CarState asphaltCar{}, grassCar{}, braking{};
    asphaltCar.speed = grassCar.speed = braking.speed = 22;
    for (int i = 0; i < 48; ++i) {
        StepCar(asphaltCar, spec, {}, step);
        StepCar(grassCar, spec, {}, step, grass.surface);
        StepCar(braking, spec, {0, 1, 0}, step);
    }
    if (grassCar.speed >= asphaltCar.speed - 0.1f || braking.speed >= asphaltCar.speed ||
        braking.pitch <= 0.01f) throw std::runtime_error("Expected grass drag and brake dive");

    CarState slow{}, fast{}, circle{};
    slow.speed = circle.speed = 13;
    fast.speed = 45;
    StepCar(slow, spec, {0, 0, 1}, step);
    StepCar(fast, spec, {0, 0, 1}, step);
    if (fast.steering >= slow.steering) throw std::runtime_error("Missing steering speed sensitivity");
    for (int i = 0; i < 3200 && circle.heading < 2 * PI; ++i) {
        const float throttle = std::clamp((14.0f - circle.speed) * 0.45f, 0.0f, 1.0f);
        StepCar(circle, spec, {throttle, 0, 0.42f}, step);
    }
    if (circle.heading < 2 * PI || Vector3Length(circle.position) > 16)
        throw std::runtime_error("Constant-radius handling check failed");
    for (const float speed : {25.0f, 100.0f / 3.0f}) {
        for (const bool brakeInTurn : {false, true}) {
            CarState turning{};
            turning.speed = speed;
            turning.gear = 2;
            float peakSlip = 0;
            for (int tick = 0; tick < 240; ++tick) {
                DriverInput command{};
                command.steering = tick < 180 ? 1.0f : 0.0f;
                command.throttle = !brakeInTurn && tick < 60 ? 0.6f : 0.0f;
                command.brake = brakeInTurn && tick >= 60 ? 0.75f : 0.0f;
                StepCar(turning, spec, command, step);
                peakSlip = std::max(peakSlip, std::abs(std::atan2(turning.lateralSpeed, turning.speed)));
            }
            if (!std::isfinite(turning.heading) || peakSlip > 12 * DEG2RAD)
                throw std::runtime_error("Excessive sideslip during lift-off or braking in a turn");
        }
    }
    for (const float speed : {20.0f, 25.0f}) {
        CarState drifting{};
        drifting.speed = speed;
        drifting.gear = 1;
        float peakSlip = 0;
        for (int tick = 0; tick < 240; ++tick) {
            float slip = std::atan2(drifting.lateralSpeed, drifting.speed);
            DriverInput command{};
            command.keyboardSteering = true;
            command.handbrake = tick >= 20 && tick < 52;
            // A short handbrake pull, then keyboard countersteering with a dead band.
            if (tick < 52) command.steering = 1;
            else if (std::abs(slip) > 4 * DEG2RAD) command.steering = std::copysign(1.0f, slip);
            StepCar(drifting, spec, command, step);
            slip = std::atan2(drifting.lateralSpeed, drifting.speed);
            peakSlip = std::max(peakSlip, std::abs(slip));
        }
        const float finalSlip = std::atan2(drifting.lateralSpeed, drifting.speed);
        if (peakSlip < 7 * DEG2RAD || peakSlip > 25 * DEG2RAD || std::abs(finalSlip) > 3 * DEG2RAD ||
            std::abs(drifting.yawRate) > 10 * DEG2RAD) {
            throw std::runtime_error("Handbrake slide or keyboard recovery outside expected range");
        }
        std::cout << "Drift at " << speed * 3.6f << " km/h: peak " << peakSlip * RAD2DEG
                  << " deg, settled " << std::abs(finalSlip) * RAD2DEG << " deg\n";
    }

    DriverInput key{};
    key.keyboardSteering = true;
    key.steering = 1;
    CarState tap{};
    tap.speed = 22;
    for (int i = 0; i < 6; ++i) StepCar(tap, spec, key, step);
    if (tap.steering > 0.45f * SteeringLimit(spec, tap.speed))
        throw std::runtime_error("Keyboard tap applies too much steering");
    for (int i = 0; i < 24; ++i) StepCar(tap, spec, key, step);
    key.steering = -1;
    for (int i = 0; i < 6; ++i) StepCar(tap, spec, key, step);
    if (tap.steering >= 0) throw std::runtime_error("Keyboard countersteering responds too late");

    std::cout << "Physics checks passed: keyboard, drift recovery, lift-off, braking, grass and lap gates\n";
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
    const std::string_view flag = argc == 2 ? argv[1] : "";
    const bool fastSmoke = flag == "--smoke-fast";
    const bool smoke = flag == "--smoke" || fastSmoke;
    const auto assets = std::filesystem::path(GetApplicationDirectory()) / "assets";
    const CarSpec spec = LoadCar(assets / "cars/serein.car");
    const auto tracks = LoadTracks(assets / "tracks");
    SmokeDirectory smokeDirectory(smoke);
    Race race(smoke ? smokeDirectory.path : RecordDirectory());
    const auto primary = std::find_if(tracks.begin(), tracks.end(),
                                      [](const Track& track) { return track.Id() == "gp_ring"; });
    const auto defaultTrack = primary == tracks.end() ? tracks.begin() : primary;
    race.Select(*defaultTrack);
    if (smoke && primary != tracks.end()) CheckSimulation(*primary, spec);

    InitWindow(1280, 720, "Alpine Racing");
    if (!IsWindowReady()) return 1;
    SetTargetFPS(60);
    SetExitKey(KEY_NULL);
    float peakSpeed = 0;
    int brakeSteps = 0, offRoadSteps = 0;
    {
        const CarVisual visual;
        RaceAudio audio(assets / "audio", !smoke && flag != "--mute");
        RaceCamera camera;
        int selection = 0, selectedTrack = int(defaultTrack - tracks.begin());
        KeyboardPulses keys;
        DriverInput replay;
        int keyboardFrame = 0;
        int pendingShift = 0, smokeFrames = 0;
        bool pendingTransmission = false, quit = false, controlsOpen = false;
        double accumulator = 0;
        while (!quit && !WindowShouldClose()) {
            const float dt = std::min(GetFrameTime(), 0.1f);
            const auto phase = race.State();
            bool resetView = false;
            const bool start = PadPressed(GAMEPAD_BUTTON_MIDDLE_RIGHT);
            const bool confirm = IsKeyPressed(KEY_ENTER) || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_DOWN) ||
                                 ((phase == Phase::Menu || phase == Phase::Finished) && start);
            const bool pause = IsKeyPressed(KEY_P) || start ||
                               (smoke && (smokeFrames == 13 || smokeFrames == 15));
            const bool escape = IsKeyPressed(KEY_ESCAPE);
            const bool help = IsKeyPressed(KEY_F1) || (smoke && (smokeFrames == 1 || smokeFrames == 3));
            const bool wasControlsOpen = controlsOpen;
            const bool canRestart = phase != Phase::Menu;
            const bool restart = canRestart && (IsKeyPressed(KEY_R) || (smoke && smokeFrames == 20));
            if (controlsOpen) {
                if (help || escape || confirm || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)) controlsOpen = false;
            } else if (help) {
                if (phase == Phase::Countdown || phase == Phase::Racing) {
                    race.Pause();
                    selection = 0;
                }
                controlsOpen = true;
            } else if (escape) {
                quit = true;
            } else if (restart) {
                race.Start();
                resetView = true;
                selection = 0;
            } else if (phase == Phase::Menu) {
                const int menuDirection = int(IsKeyPressed(KEY_DOWN) || PadPressed(GAMEPAD_BUTTON_LEFT_FACE_DOWN))
                                        - int(IsKeyPressed(KEY_UP) || PadPressed(GAMEPAD_BUTTON_LEFT_FACE_UP));
                selection = (selection + menuDirection + 3) % 3;
                const int direction = int(IsKeyPressed(KEY_RIGHT) || PadPressed(GAMEPAD_BUTTON_LEFT_FACE_RIGHT))
                                    - int(IsKeyPressed(KEY_LEFT) || PadPressed(GAMEPAD_BUTTON_LEFT_FACE_LEFT));
                if (direction != 0) {
                    selectedTrack = (selectedTrack + direction + int(tracks.size())) % int(tracks.size());
                    race.Select(tracks[selectedTrack]);
                    resetView = true;
                }
                if (confirm || (smoke && smokeFrames == 5)) {
                    if (selection == 0) { race.Start(); resetView = true; }
                    else if (selection == 1) controlsOpen = true;
                    else quit = true;
                }
            } else if (phase == Phase::Paused) {
                const int direction = int(IsKeyPressed(KEY_DOWN) || PadPressed(GAMEPAD_BUTTON_LEFT_FACE_DOWN))
                                    - int(IsKeyPressed(KEY_UP) || PadPressed(GAMEPAD_BUTTON_LEFT_FACE_UP));
                selection = (selection + direction + 4) % 4;
                if (pause || (confirm && selection == 0)) race.Resume();
                else if (confirm && selection == 2) controlsOpen = true;
                else if (confirm) {
                    if (selection == 1) race.Start();
                    else race.BackToMenu();
                    resetView = true;
                    selection = 0;
                }
            } else if (phase == Phase::Finished) {
                if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_DOWN) || PadPressed(GAMEPAD_BUTTON_LEFT_FACE_UP) ||
                    PadPressed(GAMEPAD_BUTTON_LEFT_FACE_DOWN)) selection ^= 1;
                if (confirm) {
                    if (selection == 0) race.Start();
                    else race.BackToMenu();
                    resetView = true;
                    selection = 0;
                }
            } else if (pause || (!smoke && !IsWindowFocused())) {
                race.Pause();
                selection = 0;
            }

            if (smoke && ((smokeFrames == 1 && !controlsOpen) || (smokeFrames == 3 && controlsOpen) ||
                (smokeFrames == 13 && race.State() != Phase::Paused) ||
                (smokeFrames == 20 && (race.State() != Phase::Countdown || race.Time() != 0)))) {
                throw std::runtime_error("Menu, pause or quick restart action failed");
            }

            if (resetView) {
                camera.Reset();
                keys = {};
                replay = {};
                keyboardFrame = brakeSteps = offRoadSteps = 0;
                peakSpeed = 0;
                pendingShift = 0;
                pendingTransmission = false;
                accumulator = 0;
            }
            if (!controlsOpen && !wasControlsOpen &&
                (IsKeyPressed(KEY_C) || PadPressed(GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)))
                camera.Cycle();
            DriverInput input = ReadInput();
            if (race.State() == Phase::Racing) {
                pendingShift = std::clamp(pendingShift + input.shift, -1, 1);
                pendingTransmission ^= input.toggleTransmission;
            }
            accumulator += smoke ? 0.5 : dt;
            while (accumulator >= step) {
                if (smoke && race.State() == Phase::Racing) {
                    if (keyboardFrame++ % 2 == 0) replay = FollowTrack(race, spec, keys, fastSmoke);
                    input = replay;
                    if (fastSmoke) {
                        peakSpeed = std::max(peakSpeed, race.Car().speed);
                        brakeSteps += input.brake > 0;
                        offRoadSteps += !race.Road().Sample(race.Car().position).onRoad;
                    }
                }
                input.shift = pendingShift;
                input.toggleTransmission = pendingTransmission;
                race.Step(spec, input, step);
                pendingShift = 0;
                pendingTransmission = false;
                accumulator -= step;
            }

            audio.Update(race.State(), race.Car());
            const CarState shown = Interpolate(race.Previous(), race.Car(), float(accumulator / step));
            BeginDrawing();
            ClearBackground({113, 166, 192, 255});
            DrawRectangleGradientV(0, 0, GetScreenWidth(), GetScreenHeight(),
                                   {113, 166, 192, 255}, {222, 226, 195, 255});
            BeginMode3D(camera.Update(shown, smoke ? 0.5f : dt));
            race.Road().Draw(shown.position);
            if (camera.Mode() != View::Cockpit) visual.Draw(shown, spec);
            EndMode3D();
            DrawHud(race, shown, spec, camera.Mode(), selection, tracks.size() > 1, controlsOpen);
            EndDrawing();
            if (smoke && (++smokeFrames > 330 || race.State() == Phase::Finished)) break;
        }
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
        double sectors = 0;
        for (std::size_t i = 0; i < race.Splits().size(); ++i) {
            const double seconds = race.SectorTime(i);
            if (seconds <= 0) return 1;
            sectors += seconds;
            std::cout << "S" << i + 1 << ": " << seconds << " s\n";
        }
        if (std::abs(sectors - race.Time()) > 1e-8) return 1;
        if (fastSmoke) {
            std::cout << "Fast keyboard lap: " << peakSpeed * 3.6f << " km/h peak, "
                      << brakeSteps * step << " s braking, " << offRoadSteps * step << " s off road\n";
            if (peakSpeed < 25 || brakeSteps < 40 || offRoadSteps != 0) return 1;
        }
        const double best = race.SessionBest();
        race.Start();
        if (race.State() != Phase::Countdown || race.Time() != 0 || race.GatesPassed() != 0 ||
            race.Best() != loaded || race.SessionBest() != best || !race.HasSplitReference() ||
            race.Splits() != std::array<double, 3>{}) return 1;
        race.Pause();
        const double remaining = race.Countdown();
        race.Step(spec, {}, 0.5);
        if (race.State() != Phase::Paused || race.Countdown() != remaining) return 1;
        race.Resume();
        race.Step(spec, {}, remaining);
        race.Step(spec, {}, step);
        if (race.State() != Phase::Racing || race.Time() != step) return 1;
        race.BackToMenu();
        if (race.State() != Phase::Menu || race.Time() != 0 || race.SessionBest() != best) return 1;
        std::cout << "Restart, pause and return to menu verified\n";
    }
    return 0;
}
catch (const std::exception& error)
{
    std::cerr << error.what() << '\n';
    return 1;
}
