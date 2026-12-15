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
        if (line.find_first_not_of(" \t\r") == std::string::npos) continue;
        const auto equals = line.find('=');
        std::istringstream field(line.substr(0, equals));
        std::string key, extra;
        if (equals == std::string::npos || !(field >> key) || field >> extra ||
            !values.emplace(key, line.substr(equals + 1)).second) {
            throw std::runtime_error("Invalid car field: " + line);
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

CarVisual::CarVisual()
    : cube(LoadModelFromMesh(GenMeshCube(1, 1, 1))),
      cylinder(LoadModelFromMesh(GenMeshCylinder(1, 1, 14))),
      light(LoadShaderFromMemory(
          R"(#version 330
             in vec3 vertexPosition;
             in vec3 vertexNormal;
             uniform mat4 mvp;
             uniform mat4 matNormal;
             out vec3 normal;
             void main() {
                 normal = mat3(matNormal) * vertexNormal;
                 gl_Position = mvp * vec4(vertexPosition, 1.0);
             })",
          R"(#version 330
             in vec3 normal;
             uniform vec4 colDiffuse;
             out vec4 finalColor;
             void main() {
                 vec3 sun = normalize(vec3(-0.45, 0.82, -0.36));
                 float diffuse = max(dot(normalize(normal), sun), 0.0);
                 finalColor = vec4(colDiffuse.rgb * (0.62 + 0.38 * diffuse), colDiffuse.a);
             })"))
{
    cube.materials[0].shader = light;
    cylinder.materials[0].shader = light;
}

CarVisual::~CarVisual()
{
    UnloadModel(cube);
    UnloadModel(cylinder);
    if (IsShaderValid(light)) UnloadShader(light);
}

void CarVisual::Draw(const CarState& car, const CarSpec& spec) const
{
    const Matrix heading = MatrixMultiply(MatrixRotateY(-car.heading),
        MatrixTranslate(car.position.x, car.position.y, car.position.z));
    const Matrix attitude = MatrixMultiply(MatrixRotateX(car.pitch + car.gradePitch), MatrixRotateZ(car.roll));
    const Matrix body = MatrixMultiply(MatrixMultiply(MatrixTranslate(0, -spec.cgHeight, 0), attitude),
                                       MatrixMultiply(MatrixTranslate(0, spec.cgHeight, 0), heading));
    rlPushMatrix();
    rlTranslatef(car.position.x, car.position.y + 0.025f, car.position.z);
    rlRotatef(-car.heading * RAD2DEG, 0, 1, 0);
    rlRotatef(car.gradePitch * RAD2DEG, 1, 0, 0);
    rlScalef(spec.trackWidth * 0.69f, 1, spec.wheelbase * 0.85f);
    DrawCircle3D({}, 1, {1, 0, 0}, -90, {13, 19, 22, 107});
    rlPopMatrix();
    rlDrawRenderBatchActive();

    const auto part = [](const Model& model, Vector3 size, Matrix transform, Color tint) {
        Material material = model.materials[0];
        material.maps[MATERIAL_MAP_DIFFUSE].color = tint;
        DrawMesh(model.meshes[0], material, MatrixMultiply(MatrixScale(size.x, size.y, size.z), transform));
    };
    const auto box = [&](Vector3 center, Vector3 size, Color tint, float tilt = 0.0f) {
        const Matrix placement = MatrixMultiply(MatrixRotateX(tilt), MatrixTranslate(center.x, center.y, center.z));
        part(cube, size, MatrixMultiply(placement, body), tint);
    };
    const float span = spec.trackWidth + 0.30f;
    const float front = spec.wheelbase * spec.rearWeight;
    const float back = front - spec.wheelbase;
    const float length = spec.wheelbase + 1.28f;
    constexpr Color paint{74, 164, 170, 255};
    constexpr Color bumper{44, 99, 114, 255};
    constexpr Color glass{41, 63, 76, 255};
    const float center = (front + back) * 0.5f;
    const float tail = center - length / 2;
    const float nose = center + length / 2;
    box({0, 0.44f, center}, {span, 0.39f, length}, paint);
    box({0, 0.61f, nose - 0.50f}, {span * 0.95f, 0.19f, 0.91f}, paint, 0.10f);
    box({0, 0.63f, tail + 0.54f}, {span * 0.98f, 0.21f, 0.95f}, paint, -0.09f);
    box({0, 0.85f, center - 0.22f}, {span * 0.77f, 0.42f, 1.22f}, glass);
    box({0, 1.08f, center - 0.25f}, {span * 0.79f, 0.10f, 1.19f}, paint);
    box({0, 0.84f, center + 0.45f}, {span * 0.72f, 0.05f, 0.52f}, glass, 0.71f);
    box({0, 0.83f, center - 0.94f}, {span * 0.74f, 0.06f, 0.50f}, glass, -0.74f);
    box({0, 0.31f, tail - 0.02f}, {span * 0.96f, 0.18f, 0.16f}, bumper);
    box({0, 0.43f, tail - 0.105f}, {0.35f, 0.125f, 0.018f}, {232, 223, 180, 255});
    box({0, 0.30f, nose}, {span * 0.92f, 0.14f, 0.13f}, bumper);
    for (float side : {-1.0f, 1.0f}) {
        box({side * span * 0.34f, 0.56f, tail - 0.017f}, {0.36f, 0.14f, 0.07f},
            car.braking ? Color{255, 67, 45, 255} : Color{188, 50, 46, 255});
        box({side * span * 0.36f, 0.59f, nose - 0.10f}, {0.31f, 0.14f, 0.17f}, {242, 231, 173, 255});
        for (float z : {back, front}) {
            const float x = side * spec.trackWidth / 2;
            const Matrix yaw = MatrixRotateY(z == front ? -car.steering : 0);
            const Matrix wheel = MatrixMultiply(MatrixMultiply(yaw, MatrixTranslate(x, spec.wheelRadius, z)), heading);
            const Matrix horizontal = MatrixRotateZ(-PI / 2);
            const Matrix rubber = MatrixMultiply(MatrixMultiply(horizontal, MatrixTranslate(-0.13f, 0, 0)), wheel);
            const Matrix rim = MatrixMultiply(MatrixMultiply(horizontal,
                                                MatrixTranslate(side * 0.135f - 0.015f, 0, 0)), wheel);
            part(cylinder, {spec.wheelRadius, 0.26f, spec.wheelRadius}, rubber, {30, 35, 40, 255});
            part(cylinder, {spec.wheelRadius * 0.60f, 0.03f, spec.wheelRadius * 0.60f}, rim,
                 {181, 190, 188, 255});
        }
    }
}
