#include "car.h"
#include <raymath.h>
#include <rlgl.h>
#include <cmath>
#include <initializer_list>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <unordered_map>

CarSpec LoadCar(const std::filesystem::path& path)
{
    std::ifstream file(path);
    if (!file) throw std::runtime_error("Cannot open car: " + path.string());
    std::unordered_map<std::string, std::string> values;
    for (std::string line; std::getline(file, line);) {
        line = line.substr(0, line.find('#'));
        std::istringstream row(line);
        std::string key;
        if (!(row >> key)) continue;
        char equals;
        if (!(row >> equals) || equals != '=' || !values.emplace(key, row.str().substr(
                static_cast<std::size_t>(row.tellg()))).second) {
            throw std::runtime_error("Invalid car field: " + key);
        }
    }
    const auto list = [&](const char* key) {
        if (!values.contains(key)) throw std::runtime_error(std::string("Missing car field: ") + key);
        std::istringstream row(values.at(key));
        std::vector<float> result;
        for (float value; row >> value;) {
            if (!std::isfinite(value) || value < 0) throw std::runtime_error(key);
            result.push_back(value);
        }
        if (!row.eof() || result.empty()) throw std::runtime_error(std::string("Invalid car value: ") + key);
        return result;
    };
    const auto scalar = [&](const char* key) {
        const auto result = list(key);
        if (result.size() != 1) throw std::runtime_error(key);
        return result.front();
    };
    CarSpec spec{
        scalar("mass"), scalar("wheelbase"), scalar("rear_weight"), scalar("track_width"),
        scalar("cg_height"), scalar("yaw_inertia"), scalar("wheel_radius"), scalar("mu"),
        scalar("front_stiffness"), scalar("rear_stiffness"), scalar("load_sensitivity"),
        scalar("rear_roll_share"), scalar("brake_force"), scalar("front_brake_share"),
        scalar("handbrake_force"), scalar("abs_reserve"), scalar("drag"), scalar("rolling"),
        scalar("downforce"), scalar("engine_brake"), scalar("final_drive"), scalar("idle"),
        scalar("clutch_rpm"), scalar("redline"), scalar("upshift"), scalar("downshift"),
        scalar("shift_time"), scalar("steering_angle"), scalar("steering_sensitivity"),
        scalar("steering_response"), scalar("abs") != 0, list("gears"), {}
    };
    const auto curve = list("torque_curve");
    if (curve.size() < 4 || curve.size() % 2 != 0 || spec.gears.size() < 5 ||
        spec.gears.size() > 6 || spec.mass == 0 || spec.wheelbase == 0 || spec.yawInertia == 0 ||
        spec.wheelRadius == 0 || spec.trackWidth == 0 || spec.mu == 0 ||
        spec.rearWeight <= 0.1f || spec.rearWeight >= 0.9f || spec.frontBrakeShare > 1 ||
        spec.rearRollShare > 1 || spec.absReserve > 1 || spec.redline <= spec.idle ||
        spec.clutchRpm < spec.idle || spec.upshift >= spec.redline || spec.downshift <= spec.idle ||
        spec.upshift <= spec.downshift || spec.finalDrive == 0) {
        throw std::runtime_error("Inconsistent car parameters: " + path.string());
    }
    for (std::size_t i = 0; i < curve.size(); i += 2) {
        if (i > 0 && curve[i] <= curve[i - 2]) throw std::runtime_error("Torque RPM must increase");
        spec.torque.push_back({curve[i], curve[i + 1]});
    }
    for (std::size_t i = 0; i < spec.gears.size(); ++i) {
        if (spec.gears[i] <= 0 || (i > 0 && spec.gears[i] >= spec.gears[i - 1])) {
            throw std::runtime_error("Gear ratios must be positive and decrease");
        }
    }
    return spec;
}

Vector3 Forward(float heading) { return {-std::sin(heading), 0, std::cos(heading)}; }
Vector3 Right(float heading) { return {-std::cos(heading), 0, -std::sin(heading)}; }

CarState Interpolate(const CarState& before, const CarState& after, float alpha)
{
    CarState result = after;
    result.position = Vector3Lerp(before.position, after.position, alpha);
    result.heading = Lerp(before.heading, after.heading, alpha);
    result.speed = Lerp(before.speed, after.speed, alpha);
    result.pitch = Lerp(before.pitch, after.pitch, alpha);
    result.gradePitch = Lerp(before.gradePitch, after.gradePitch, alpha);
    result.roll = Lerp(before.roll, after.roll, alpha);
    result.steering = Lerp(before.steering, after.steering, alpha);
    return result;
}

void DrawCar(const CarState& car, const CarSpec& spec)
{
    rlPushMatrix();
    rlTranslatef(car.position.x, car.position.y, car.position.z);
    rlRotatef(-car.heading * RAD2DEG, 0, 1, 0);
    rlTranslatef(0, spec.cgHeight, 0);
    rlRotatef((car.pitch + car.gradePitch) * RAD2DEG, 1, 0, 0);
    rlRotatef(car.roll * RAD2DEG, 0, 0, 1);
    rlTranslatef(0, -spec.cgHeight, 0);
    DrawCube({0, 0.53f, 0}, 1.8f, 0.52f, 4.1f, GRAY);
    DrawCube({0, 0.91f, -0.22f}, 1.52f, 0.47f, 1.85f, DARKGRAY);
    rlPopMatrix();

    rlPushMatrix();
    rlTranslatef(car.position.x, car.position.y, car.position.z);
    rlRotatef(-car.heading * RAD2DEG, 0, 1, 0);
    const float halfTrack = spec.trackWidth / 2;
    const float front = spec.wheelbase * spec.rearWeight;
    const float rear = spec.wheelbase - front;
    for (float x : {-halfTrack, halfTrack}) {
        for (float z : {-rear, front}) {
            rlPushMatrix();
            rlTranslatef(x, spec.wheelRadius, z);
            if (z > 0) rlRotatef(-car.steering * RAD2DEG, 0, 1, 0);
            DrawCylinderEx({-0.14f, 0, 0}, {0.14f, 0, 0},
                           spec.wheelRadius, spec.wheelRadius, 12, {28, 29, 34, 255});
            rlPopMatrix();
        }
    }
    rlPopMatrix();
}
