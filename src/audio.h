#pragma once
#include "gamestate.h"

class RaceAudio {
public:
    RaceAudio(const std::filesystem::path& directory, bool enabled);
    ~RaceAudio();
    RaceAudio(const RaceAudio&) = delete;
    RaceAudio& operator=(const RaceAudio&) = delete;
    void Update(Phase phase, const CarState& car);

private:
    Music engine{}, skid{};
    Sound finish{};
    bool ready{}, streaming{};
    Phase previous{Phase::Menu};
};
