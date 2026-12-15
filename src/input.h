#pragma once

struct DriverInput {
    float throttle{};
    float brake{};
    float steering{};
    bool handbrake{};
    int shift{};
    bool toggleTransmission{};
};

DriverInput ReadInput();
