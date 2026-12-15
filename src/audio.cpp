#include "audio.h"
#include <algorithm>

RaceAudio::RaceAudio(const std::filesystem::path& directory, bool enabled)
{
    if (!enabled) return;
    InitAudioDevice();
    ready = IsAudioDeviceReady();
    if (!ready) return;
    engine = LoadMusicStream((directory / "engine.wav").string().c_str());
    skid = LoadMusicStream((directory / "skid.wav").string().c_str());
    finish = LoadSound((directory / "finish.wav").string().c_str());
    engine.looping = skid.looping = true;
    if (IsSoundValid(finish)) SetSoundVolume(finish, 0.40f);
}

RaceAudio::~RaceAudio()
{
    if (!ready) return;
    if (IsSoundValid(finish)) UnloadSound(finish);
    if (IsMusicValid(skid)) UnloadMusicStream(skid);
    if (IsMusicValid(engine)) UnloadMusicStream(engine);
    CloseAudioDevice();
}

void RaceAudio::Update(Phase phase, const CarState& car)
{
    if (!ready) return;
    const bool active = phase == Phase::Countdown || phase == Phase::Racing;
    if (active && !streaming) {
        if (IsMusicValid(engine)) PlayMusicStream(engine);
        if (IsMusicValid(skid)) PlayMusicStream(skid);
    } else if (!active && streaming) {
        if (IsMusicValid(engine)) StopMusicStream(engine);
        if (IsMusicValid(skid)) StopMusicStream(skid);
    }
    streaming = active;
    if (active && IsMusicValid(engine)) {
        const float rpm = std::clamp(car.rpm / 2000, 0.45f, 3.5f);
        SetMusicPitch(engine, rpm);
        SetMusicVolume(engine, 0.13f + rpm * 0.028f);
        UpdateMusicStream(engine);
    }
    if (active && IsMusicValid(skid)) {
        SetMusicVolume(skid, 0.21f * car.skid);
        UpdateMusicStream(skid);
    }
    if (phase == Phase::Finished && previous != phase && IsSoundValid(finish)) PlaySound(finish);
    previous = phase;
}
