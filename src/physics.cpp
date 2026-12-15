#include "physics.h"
#include <raymath.h>
#include <algorithm>
#include <cmath>

namespace {
constexpr float gravity = 9.81f;

float EngineTorque(const CarSpec& spec, float rpm)
{
    for (std::size_t i = 1; i < spec.torque.size(); ++i) {
        const auto& low = spec.torque[i - 1];
        const auto& high = spec.torque[i];
        if (rpm <= high.rpm) return Lerp(low.torque, high.torque,
                                        Clamp((rpm - low.rpm) / (high.rpm - low.rpm), 0, 1));
    }
    return spec.torque.back().torque;
}

float AxleLimit(float load, float transfer, float reference, float mu, float sensitivity)
{
    const float shift = std::min(std::abs(transfer), load * 0.5f);
    const auto peak = [=](float wheelLoad) {
        return wheelLoad * mu * Clamp(1 - sensitivity * (wheelLoad / reference - 1), 0.45f, 1.35f);
    };
    return peak(load * 0.5f + shift) + peak(load * 0.5f - shift);
}

float LateralForce(float demand, float peak)
{
    if (peak <= 0) return 0;
    const float slip = std::abs(demand) / peak;
    // The tire builds force linearly, rounds off at the peak and loses
    // a limited amount of grip in a sustained slide.
    const float excess = std::max(0.0f, slip - 1.28f);
    const float shoulder = Clamp((1.28f - slip) / 0.68f, 0, 1);
    const float curve = slip < 0.60f ? slip :
        0.94f - 0.34f * shoulder * shoulder - 0.16f * excess * excess / (1 + excess * excess);
    return std::copysign(peak * curve, demand);
}

Vector2 Tire(float longitudinal, float lateral, float peak, float lock)
{
    lateral *= Lerp(1.0f, 0.42f, lock);
    const float magnitude = std::hypot(longitudinal, lateral);
    const float scale = magnitude > peak ? peak / magnitude : 1;
    return {longitudinal * scale, lateral * scale};
}

float Approach(float from, float to, float response, float dt)
{
    return Lerp(from, to, 1 - std::exp(-response * dt));
}
}

float SteeringLimit(const CarSpec& spec, float speed)
{
    const float sensitivity = spec.steeringSensitivity * speed;
    return spec.steeringAngle / (1 + sensitivity + sensitivity * sensitivity);
}

void StepCar(CarState& car, const CarSpec& spec, const DriverInput& input, float dt, Surface surface)
{
    const float u = car.speed;
    const float v = car.lateralSpeed;
    const float frontArm = spec.wheelbase * spec.rearWeight;
    const float rearArm = spec.wheelbase - frontArm;
    const float response = 1 - std::exp(-spec.steeringResponse * dt);
    const float target = input.steering * SteeringLimit(spec, u);
    float steeringRate = spec.steeringResponse;
    if (input.keyboardSteering) {
        const bool reversing = target * car.steering < 0;
        steeringRate *= reversing ? 2.25f : input.steering == 0 ? 1.7f : 0.82f;
    }
    car.steering = Approach(car.steering, target, steeringRate, dt);
    car.throttle = input.keyboardThrottle ? Approach(car.throttle, input.throttle, 10, dt) : input.throttle;
    car.brake = input.keyboardBrake ? Approach(car.brake, input.brake, 18, dt) : input.brake;
    car.handbrake = Approach(car.handbrake, float(input.handbrake), input.handbrake ? 16.0f : 18.0f, dt);

    car.shiftRemaining = std::max(0.0f, car.shiftRemaining - dt);
    if (input.toggleTransmission) car.manual = !car.manual;
    if (input.shift != 0) car.manual = true;
    const auto ratio = [&] { return spec.finalDrive * spec.gears[car.gear]; };
    const float rpmPerRatio = u / spec.wheelRadius * (60 / (2 * PI));
    const float wheelRpm = rpmPerRatio * ratio();
    int shift = input.shift;
    if (!car.manual && car.shiftRemaining == 0) {
        if (wheelRpm >= spec.upshift) shift = 1;
        if (car.gear > 0 && wheelRpm < spec.downshift &&
            rpmPerRatio * spec.gears[car.gear - 1] * spec.finalDrive < spec.upshift * 0.94f) shift = -1;
    }
    const int nextGear = std::clamp(car.gear + shift, 0, int(spec.gears.size()) - 1);
    if (nextGear != car.gear) {
        car.gear = nextGear;
        car.shiftRemaining = spec.shiftTime;
    }
    const float targetRpm = std::max(rpmPerRatio * ratio(), Lerp(spec.idle, spec.clutchRpm, car.throttle));
    car.rpm = Lerp(car.rpm > 0 ? car.rpm : spec.idle, std::min(targetRpm, spec.redline), 1 - std::exp(-16 * dt));
    const float limiter = Clamp((spec.redline - targetRpm) / 240, 0, 1);
    const float clutch = Clamp(0.66f + wheelRpm / (3 * spec.clutchRpm), 0, 1);
    const float torque = EngineTorque(spec, car.rpm) * car.throttle * limiter * clutch
                       - (1 - car.throttle) * spec.engineBrake * Clamp(u / 4, 0, 1);
    const float drive = car.shiftRemaining > 0 ? 0 : torque * ratio() * 0.9f / spec.wheelRadius;

    const float weight = spec.mass * gravity;
    const float load = weight + spec.downforce * u * u;
    const float foreAft = spec.mass * car.ax * spec.cgHeight / spec.wheelbase;
    const float frontLoad = Clamp(load * (1 - spec.rearWeight) - foreAft, load * 0.06f, load * 0.94f);
    const float rearLoad = load - frontLoad;
    const float lateral = spec.mass * car.ay * spec.cgHeight / spec.trackWidth;
    const float mu = spec.mu * surface.grip;
    const float frontPeak = AxleLimit(frontLoad, lateral * (1 - spec.rearRollShare),
                                     weight * (1 - spec.rearWeight) / 2, mu, spec.loadSensitivity);
    const float rearPeak = AxleLimit(rearLoad, lateral * spec.rearRollShare,
                                    weight * spec.rearWeight / 2, mu, spec.loadSensitivity);

    const float brake = car.brake * spec.brakeForce;
    const float frontBrake = brake * spec.frontBrakeShare;
    const float rearBrake = brake - frontBrake;
    const bool antiLock = spec.abs && u > 1.5f;
    const float frontDemand = antiLock ? std::min(frontBrake, frontPeak * spec.absReserve) : frontBrake;
    const float handbrake = car.handbrake * spec.handbrakeForce;
    const float denominator = std::max(u, 3.0f);
    const float frontSlip = car.steering - std::atan2(v + frontArm * car.yawRate, denominator);
    const float rearSlip = -std::atan2(v - rearArm * car.yawRate, denominator);
    const float frontSlipDemand = spec.frontStiffness * frontLoad * frontSlip;
    const float rearSlipDemand = spec.rearStiffness * rearLoad * rearSlip;
    const float frontLateralForce = LateralForce(frontSlipDemand, frontPeak);
    const float rearLateralForce = LateralForce(rearSlipDemand, rearPeak);
    // Reserve room in the rear friction circle for cornering and engine braking.
    const float rearLateral = std::min(std::abs(rearSlipDemand), rearPeak);
    const float rearBrakeLimit = std::sqrt(std::max(0.0f, rearPeak * rearPeak - rearLateral * rearLateral));
    const float rearBrakeRoom = std::max(0.0f, rearBrakeLimit * spec.absReserve + std::min(drive, 0.0f));
    const float rearDemand = antiLock ? std::min(rearBrake, rearBrakeRoom) : rearBrake;
    const Vector2 front = Tire(-frontDemand, frontLateralForce, frontPeak, float(!antiLock && frontBrake > frontPeak));
    const Vector2 rear = Tire(drive - rearDemand - handbrake, rearLateralForce, rearPeak,
                              std::max(car.handbrake, float(!antiLock && rearBrake > rearPeak)));
    const float cs = std::cos(car.steering);
    const float sn = std::sin(car.steering);
    const float frontLateral = front.x * sn + front.y * cs;
    const float resistance = spec.drag * u * u + (spec.rolling + surface.resistance) * weight * Clamp(u, 0, 1);
    const float ax = (front.x * cs - front.y * sn + rear.x - resistance) / spec.mass - gravity * surface.grade;
    const float ay = (frontLateral + rear.y) / spec.mass;
    car.ax = Lerp(car.ax, ax, 0.18f);
    car.ay = Lerp(car.ay, ay, 0.18f);
    const float stable = Clamp((u - 0.7f) / 4.3f, 0, 1);
    car.speed = std::max(0.0f, u + (ax + car.yawRate * v) * dt);
    const float yaw = car.yawRate + (frontArm * frontLateral - rearArm * rear.y) / spec.yawInertia * dt;
    const float slowYaw = car.speed * std::tan(car.steering) / spec.wheelbase;
    car.yawRate = Lerp(slowYaw, yaw, stable);
    car.lateralSpeed = Lerp(slowYaw * rearArm, v + (ay - car.yawRate * u) * dt, stable);
    car.heading += car.yawRate * dt;
    car.position = Vector3Add(car.position, Vector3Scale(
        Vector3Add(Vector3Scale(Forward(car.heading), car.speed),
                   Vector3Scale(Right(car.heading), car.lateralSpeed)), dt));
    car.pitch = Lerp(car.pitch, Clamp(-car.ax * 0.007f, -0.10f, 0.10f), response);
    car.roll = Lerp(car.roll, Clamp(-car.ay * 0.010f, -0.15f, 0.15f), response);
    car.braking = car.brake > 0.05f || car.handbrake > 0.05f;
    const float frontUsage = std::hypot(frontDemand, frontSlipDemand) / std::max(1.0f, frontPeak);
    const float rearUsage = std::hypot(drive - rearDemand - handbrake, rearSlipDemand) / std::max(1.0f, rearPeak);
    const float slide = Clamp((std::max(frontUsage, rearUsage) - 0.76f) / 0.65f, 0, 1);
    car.skid = Approach(car.skid, slide * Clamp((u - 3) / 9, 0, 1), 12, dt);
}
