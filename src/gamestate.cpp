#include "gamestate.h"
#include <raymath.h>
#include <utility>

Race::Race(std::filesystem::path recordDirectory) : directory(std::move(recordDirectory)) {}

void Race::Select(const Track& selected)
{
    track = &selected;
    BackToMenu();
    records = LoadRecords(directory, track->Id());
}

void Race::BackToMenu()
{
    phase = Phase::Menu;
    car = previous = track->StartingCar();
    elapsed = 0;
    lap = {};
}

void Race::Start()
{
    BackToMenu();
    phase = Phase::Countdown;
    countdown = 3;
    newRecord = saved = false;
}

void Race::Step(const CarSpec& spec, const DriverInput& input, double dt)
{
    previous = car;
    if (phase == Phase::Countdown) {
        countdown -= dt;
        if (countdown <= 1e-8) phase = Phase::Racing;
        return;
    }
    if (phase != Phase::Racing) return;

    const auto road = track->Sample(car.position);
    auto surface = road.surface;
    surface.grade *= Vector3DotProduct(road.road.tangent, Forward(car.heading));
    StepCar(car, spec, input, float(dt), surface);
    const auto after = track->Sample(car.position);
    car.position.y = after.road.center.y;
    car.gradePitch = 0;
    if (after.onRoad) {
        const float grade = after.road.tangent.y * Vector3DotProduct(after.road.tangent, Forward(car.heading));
        car.gradePitch = - std::asin(Clamp(grade, -1, 1));
    }
    elapsed += dt;
    if (!lap.Update(*track, previous.position, car.position)) return;

    phase = Phase::Finished;
    auto& best = session[track->Id()];
    if (best == 0 || elapsed < best) best = elapsed;
    newRecord = records.empty() || elapsed < records.front();
    saved = SaveLap(directory, track->Id(), elapsed);
    if (saved) records = LoadRecords(directory, track->Id());
}

double Race::SessionBest() const
{
    const auto best = session.find(track->Id());
    return best == session.end() ? 0 : best->second;
}

void Race::Pause()
{
    if (phase == Phase::Countdown || phase == Phase::Racing) {
        resumePhase = phase;
        phase = Phase::Paused;
        previous = car;
    }
}

void Race::Resume()
{
    if (phase == Phase::Paused) phase = resumePhase;
}
