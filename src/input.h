#pragma once

struct DriverInput {
    float throttle{};
    float brake{};
    float steering{};
};

DriverInput ReadInput();
