#pragma once
#include "storage.h"
#include "track.h"
#include <array>
#include <map>

enum class Phase { Menu, Countdown, Racing, Paused, Finished };

class Race {
public:
    explicit Race(std::filesystem::path recordDirectory);

    void Select(const Track& track);
    void Start();
    void Step(const CarSpec& spec, const DriverInput& input, double dt);
    void BackToMenu();
    void Pause();
    void Resume();

    const Track& Road() const { return *track; }
    const CarState& Car() const { return car; }
    const CarState& Previous() const { return previous; }
    Phase State() const { return phase; }
    double Time() const { return elapsed; }
    double Countdown() const { return countdown; }
    double SessionBest() const;
    const std::array<double, 3>& Splits() const { return splits; }
    double SectorTime(std::size_t sector) const;
    double SplitDelta(std::size_t sector) const;
    bool HasSplitReference() const;
    const Records& Best() const { return records; }
    std::size_t GatesPassed() const { return lap.Passed(); }
    bool NewRecord() const { return newRecord; }
    bool Saved() const { return saved; }

private:
    const Track* track{};
    std::filesystem::path directory;
    // Cumulative times at the two sector boundaries and the finish line.
    std::array<double, 3> splits{}, reference{};
    std::array<std::size_t, 2> sectorGates{};
    std::map<std::string, std::array<double, 3>> session;
    Records records;
    LapProgress lap;
    CarState car, previous;
    Phase phase{Phase::Menu}, resumePhase{Phase::Racing};
    double elapsed{}, countdown{};
    bool newRecord{}, saved{};
};
