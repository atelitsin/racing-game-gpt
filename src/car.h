#pragma once
#include <raylib.h>
#include <filesystem>
#include <vector>

struct TorquePoint { float rpm, torque; };

struct CarSpec {
    float mass, wheelbase, rearWeight, trackWidth, cgHeight, yawInertia, wheelRadius;
    float mu, frontStiffness, rearStiffness, loadSensitivity, rearRollShare;
    float brakeForce, frontBrakeShare, handbrakeForce, absReserve;
    float drag, rolling, downforce, engineBrake;
    float finalDrive, idle, clutchRpm, redline, upshift, downshift, shiftTime;
    float steeringAngle, steeringSensitivity, steeringResponse;
    bool abs;
    std::vector<float> gears;
    std::vector<TorquePoint> torque;
};

struct CarState {
    Vector3 position{};
    float heading{};
    float speed{};
    float lateralSpeed{};
    float yawRate{};
    float steering{};
    float throttle{}, brake{}, handbrake{};
    float ax{}, ay{};
    float pitch{}, roll{}, gradePitch{};
    float rpm{}, shiftRemaining{}, skid{};
    int gear{};
    bool manual{}, braking{};
};

CarSpec LoadCar(const std::filesystem::path& path);
Vector3 Forward(float heading);
Vector3 Right(float heading);
CarState Interpolate(const CarState& before, const CarState& after, float alpha);
class CarVisual {
public:
    CarVisual();
    ~CarVisual();
    CarVisual(const CarVisual&) = delete;
    CarVisual& operator=(const CarVisual&) = delete;
    void Draw(const CarState& car, const CarSpec& spec) const;

private:
    Model cube, cylinder;
    Shader light;
};
