#include "gamestate.h"
#include <raymath.h>
#include <utility>

Race::Race(std::filesystem::path recordDirectory) : directory(std::move(recordDirectory)) {}

void Race::Select(const Track& selected)
{
    track = &selected;
    std::size_t gate = 1;
    for (std::size_t sector = 0; sector < sectorGates.size(); ++sector) {
        const float target = track->Length() * (float(sector + 1) / 3);
        const auto limit = track->GateCount() - (sectorGates.size() - sector);
        while (gate < limit && track->Gate(gate).distance < target) ++gate;
        sectorGates[sector] = gate++;
    }
    BackToMenu();
    records = LoadRecords(directory, track->Id());
}

void Race::BackToMenu()
{
    phase = Phase::Menu;
    car = previous = track->StartingCar();
    elapsed = 0;
    lap = {};
    splits = {};
    const auto best = session.find(track->Id());
    reference = best == session.end() ? std::array<double, 3>{} : best->second;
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
    const auto previousGate = lap.Passed();
    const bool finished = lap.Update(*track, previous.position, car.position);
    if (!finished) {
        if (lap.Passed() != previousGate) {
            const auto gate = lap.Passed() - 1;
            for (std::size_t sector = 0; sector < sectorGates.size(); ++sector) {
                if (gate == sectorGates[sector]) splits[sector] = elapsed;
            }
        }
        return;
    }

    splits[2] = elapsed;
    phase = Phase::Finished;
    auto& best = session[track->Id()];
    if (best.back() == 0 || elapsed < best.back()) best = splits;
    newRecord = records.empty() || elapsed < records.front();
    saved = SaveLap(directory, track->Id(), elapsed);
    if (saved) records = LoadRecords(directory, track->Id());
}

double Race::SessionBest() const
{
    const auto best = session.find(track->Id());
    return best == session.end() ? 0 : best->second.back();
}

double Race::SectorTime(std::size_t sector) const
{
    if (splits[sector] == 0) return 0;
    return sector == 0 ? splits[0] : splits[sector] - splits[sector - 1];
}

double Race::SplitDelta(std::size_t sector) const
{
    return splits[sector] - reference[sector];
}

bool Race::HasSplitReference() const
{
    return reference.back() > 0;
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
