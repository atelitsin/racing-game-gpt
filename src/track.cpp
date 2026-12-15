#include "track.h"
#include <raymath.h>
#include <rlgl.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <limits>
#include <iterator>
#include <sstream>
#include <stdexcept>

namespace {
constexpr float cellSize = 32;
constexpr float searchPadding = 24;
constexpr float gateSpacing = 11;

struct Corner { float entry, exit; int direction; };

struct Control {
    Vector3 center{};
    float width{};
    bool grass{};
};

Vector3 Spline(Vector3 a, Vector3 b, Vector3 c, Vector3 d, float t)
{
    const Vector3 first = Vector3Lerp(b, c, t);
    const Vector3 correctionB = Vector3Subtract(Vector3Scale(b, 2), Vector3Add(a, c));
    const Vector3 correctionC = Vector3Subtract(Vector3Scale(c, 2), Vector3Add(b, d));
    return Vector3Add(first, Vector3Scale(Vector3Lerp(correctionB, correctionC, t), t * (1 - t) / 2));
}

int Cell(float coordinate) { return int(std::floor(coordinate / cellSize)); }

Vector3 Offset(const TrackPoint& point, float side, float elevation = 0)
{
    Vector3 result = Vector3Add(point.center, Vector3Scale(point.right, side));
    result.y += elevation;
    return result;
}
void DrawDigit(int digit, float x)
{
    constexpr std::array<unsigned, 10> masks{63, 6, 91, 79, 102, 109, 125, 7, 127, 111};
    constexpr Vector2 segments[]{{0, 0.30f}, {-0.17f, 0.15f}, {-0.17f, -0.15f}, {0, -0.30f},
                                 {0.17f, -0.15f}, {0.17f, 0.15f}, {0, 0}};
    for (std::size_t i = 0; i < std::size(segments); ++i) {
        if ((masks[digit] & (1u << i)) == 0) continue;
        const auto offset = segments[i];
        const bool horizontal = offset.x == 0;
        DrawCube({x + offset.x, 1.63f + offset.y, -0.088f},
                 horizontal ? 0.29f : 0.07f, horizontal ? 0.07f : 0.25f, 0.015f, RAYWHITE);
    }
}

void DrawBrakingBoard(int metres)
{
    DrawCube({0, 0.73f, 0}, 0.10f, 1.46f, 0.12f, LIGHTGRAY);
    DrawCube({0, 1.64f, 0}, 1.91f, 1.04f, 0.15f, RAYWHITE);
    DrawCube({0, 1.64f, -0.08f}, 1.78f, 0.91f, 0.012f, {27, 38, 48, 255});
    DrawCube({0, 1.64f, 0.08f}, 1.93f, 1.06f, 0.017f, {82, 91, 94, 255});
    const std::string number = std::to_string(metres);
    for (std::size_t i = 0; i < number.size(); ++i)
        DrawDigit(number[i] - '0', (float(number.size() - 1) * 0.5f - float(i)) * 0.51f);
}

void DrawChevron(int direction)
{
    DrawCube({0, 0.65f, 0}, 0.11f, 1.30f, 0.14f, LIGHTGRAY);
    DrawCube({0, 1.48f, 0}, 2.25f, 1.12f, 0.15f, {249, 203, 67, 255});
    DrawCube({0, 1.48f, 0.08f}, 2.27f, 1.14f, 0.017f, {82, 91, 94, 255});
    constexpr Color ink{36, 34, 30, 255};
    for (float x : {-0.48f, 0.48f}) {
        for (float y : {-1.0f, 1.0f}) {
            rlPushMatrix();
            rlTranslatef(x, 1.48f + y * 0.20f, -0.087f);
            rlRotatef(-y * direction * 40, 0, 0, 1);
            DrawCube({}, 0.23f, 0.58f, 0.013f, ink);
            rlPopMatrix();
        }
    }
}

}

Track Track::Load(const std::filesystem::path& path)
{
    std::ifstream file(path);
    if (!file) throw std::runtime_error("Cannot open track: " + path.string());
    Track track;
    track.id = path.stem().string();
    track.name = track.id;
    track.grassGrip = 0.43f;
    track.grassResistance = 0.11f;
    float width = 10;
    std::size_t start = 0;
    enum class Section { Header, Points, Corners };
    auto section = Section::Header;
    std::vector<Control> control;
    std::vector<Corner> corners;
    for (std::string line; std::getline(file, line);) {
        line = line.substr(0, line.find('#'));
        std::istringstream row(line);
        row >> std::ws;
        if (row.eof()) continue;
        const auto first = line.find_first_not_of(" \t\r");
        const auto last = line.find_last_not_of(" \t\r");
        const auto heading = line.substr(first, last - first + 1);
        if (heading == "[points]") { section = Section::Points; continue; }
        if (heading == "[corners]") { section = Section::Corners; continue; }
        if (section == Section::Corners) {
            Corner corner{};
            char direction{};
            std::string extra;
            if (!(row >> corner.entry >> corner.exit >> direction) || (row >> extra) ||
                !(corner.entry >= 0 && corner.exit - corner.entry >= 18) ||
                (direction != 'L' && direction != 'R')) {
                throw std::runtime_error("Invalid corner marker: " + line);
            }
            corner.direction = direction == 'R' ? 1 : -1;
            corners.push_back(corner);
            continue;
        }
        if (section == Section::Header) {
            const auto equals = line.find('=');
            if (equals == std::string::npos) throw std::runtime_error("Expected key=value in " + path.string());
            std::istringstream keyRow(line.substr(0, equals));
            std::istringstream value(line.substr(equals + 1));
            std::string key;
            keyRow >> key;
            if (key == "name") {
                std::getline(value >> std::ws, track.name);
                if (track.name.empty()) throw std::runtime_error("Empty track name");
                continue;
            }
            if (key == "width") value >> width;
            else if (key == "start") value >> start;
            else if (key == "grass_grip") value >> track.grassGrip;
            else if (key == "grass_resistance") value >> track.grassResistance;
            else throw std::runtime_error("Unknown track field: " + key);
            if (value.fail()) throw std::runtime_error("Invalid track field: " + key);
            value >> std::ws;
            if (!value.eof()) throw std::runtime_error("Extra track data: " + key);
            continue;
        }
        Control point{};
        point.width = width;
        if (!(row >> point.center.x >> point.center.z)) throw std::runtime_error("Track point needs x z");
        std::string token;
        int number = 0;
        while (row >> token) {
            if (token == "grass") { point.grass = true; break; }
            if (token == "asphalt") break;
            std::size_t parsed{};
            const float scalar = std::stof(token, &parsed);
            if (parsed != token.size() || number == 2) throw std::runtime_error("Invalid track point: " + line);
            if (number++ == 0) point.center.y = scalar;
            else point.width = scalar;
        }
        if (row >> token) throw std::runtime_error("Extra track point data: " + line);
        if (!std::isfinite(point.center.x) || !std::isfinite(point.center.y) || !std::isfinite(point.center.z) ||
            std::abs(point.center.x) > 20000 || std::abs(point.center.z) > 20000 ||
            std::abs(point.center.y) > 1000 || !(point.width >= 4 && point.width <= 40)) {
            throw std::runtime_error("Track point outside supported range");
        }
        control.push_back(point);
    }
    if (control.size() < 4 || start >= control.size() || !(track.grassGrip > 0 && track.grassGrip <= 1) ||
        !(track.grassResistance >= 0 && track.grassResistance <= 1)) {
        throw std::runtime_error("Invalid track configuration: " + path.string());
    }
    std::rotate(control.begin(), control.begin() + start, control.end());
    const std::size_t count = control.size();
    for (std::size_t i = 0; i < count; ++i) {
        const auto& a = control[(i + count - 1) % count];
        const auto& b = control[i];
        const auto& c = control[(i + 1) % count];
        const auto& d = control[(i + 2) % count];
        const float span = Vector2Distance({b.center.x, b.center.z}, {c.center.x, c.center.z});
        if (span < 2) throw std::runtime_error("Track control points too close");
        const int subdivisions = int(std::ceil(span / 3.5f));
        for (int j = 0; j < subdivisions; ++j) {
            const float t = float(j) / subdivisions;
            const Vector3 p = Spline(a.center, b.center, c.center, d.center, t);
            const Vector3 q = Spline(a.center, b.center, c.center, d.center, t + 0.001f);
            const Vector3 tangent = Vector3Normalize(Vector3Subtract(q, p));
            const Vector3 right = Vector3Normalize({-tangent.z, 0, tangent.x});
            if (Vector3LengthSqr(right) < 0.9f) throw std::runtime_error("Degenerate track tangent");
            if (!track.points.empty()) track.length += Vector3Distance(track.points.back().center, p);
            track.points.push_back({p, tangent, right, Lerp(b.width, c.width, t), track.length, b.grass});
            track.ground = std::min(track.ground, p.y);
        }
    }
    track.length += Vector3Distance(track.points.back().center, track.points.front().center);
    track.ground -= 0.09f;
    std::sort(corners.begin(), corners.end(), [](const Corner& a, const Corner& b) { return a.entry < b.entry; });
    float previousExit = -1;
    for (const auto& corner : corners) {
        if (corner.exit >= track.length || corner.entry < previousExit)
            throw std::runtime_error("Corner markers overlap or exceed lap length");
        previousExit = corner.exit;
        for (const int marker : {100, 50, 25}) {
            const auto point = track.AtDistance(corner.entry - marker);
            const float edge = point.width / 2 + 1.45f;
            track.signs.push_back({Offset(point, -corner.direction * edge), point.tangent, marker, 0});
        }
        for (float distance = corner.entry + 7; distance <= corner.exit; distance += 14) {
            const auto point = track.AtDistance(distance);
            const auto approach = track.AtDistance(distance - 20);
            const float edge = point.width / 2 + 1.5f;
            const auto base = Offset(point, -corner.direction * edge);
            const auto facing = Vector3Normalize(Vector3Subtract(base, approach.center));
            track.signs.push_back({base, facing, 0, corner.direction});
        }
    }
    const auto quad = [&](Vector3 a, Vector3 b, Vector3 c, Vector3 d, Color color) {
        const Vector3 light = Vector3Normalize({-0.45f, 0.82f, -0.36f});
        const Vector3 normal = Vector3Normalize(Vector3CrossProduct(Vector3Subtract(b, a), Vector3Subtract(c, a)));
        const float intensity = 0.64f + 0.36f * std::max(0.0f, Vector3DotProduct(normal, light));
        const Color lit = ColorBrightness(color, intensity - 1.0f);
        track.triangles.push_back({a, b, c, lit});
        track.triangles.push_back({a, c, d, lit});
    };
    float lastGate = -gateSpacing;
    for (std::size_t i = 0; i < track.points.size(); ++i) {
        const auto& a = track.points[i];
        const auto& b = track.points[(i + 1) % track.points.size()];
        if (a.distance - lastGate >= gateSpacing && track.length - a.distance >= gateSpacing * 0.6f) {
            track.gates.push_back(i);
            lastGate = a.distance;
        }
        const float aw = a.width / 2, bw = b.width / 2;
        const Color road = a.grass ? Color{109, 124, 76, 255} : Color{71, 74, 81, 255};
        quad(Offset(a, -aw), Offset(a, aw), Offset(b, bw), Offset(b, -bw), road);
        const float bend = Vector3Distance(a.tangent, b.tangent) /
                           std::max(0.1f, Vector3Distance(a.center, b.center));
        for (float side : {-1.0f, 1.0f}) {
            const bool marked = std::any_of(corners.begin(), corners.end(), [&](const Corner& corner) {
                return a.distance >= corner.entry && a.distance < corner.exit && side == corner.direction;
            });
            const bool curb = !a.grass && (corners.empty() ? bend > 0.006f : marked);
            const float rim = curb ? 0.83f : 0.22f;
            const Color edge = curb && i % 2 == 0 ? Color{218, 66, 66, 255} : Color{229, 224, 204, 255};
            const float inner = side * aw, outer = side * (aw + rim);
            const float nextInner = side * bw, nextOuter = side * (bw + rim);
            const Vector3 nearA = Offset(a, std::min(inner, outer), 0.018f);
            const Vector3 farA = Offset(a, std::max(inner, outer), 0.018f);
            const Vector3 nearB = Offset(b, std::min(nextInner, nextOuter), 0.018f);
            const Vector3 farB = Offset(b, std::max(nextInner, nextOuter), 0.018f);
            quad(nearA, farA, farB, nearB, edge);
            Vector3 slopeA = Offset(a, side * (aw + 15));
            Vector3 slopeB = Offset(b, side * (bw + 15));
            slopeA.y = slopeB.y = track.ground + 0.01f;
            const Vector3 shoulderA = Offset(a, outer);
            const Vector3 shoulderB = Offset(b, nextOuter);
            if (side > 0) quad(shoulderA, slopeA, slopeB, shoulderB, {103, 134, 83, 255});
            else quad(slopeA, shoulderA, shoulderB, slopeB, {103, 134, 83, 255});
        }
        const float x0 = std::min(a.center.x, b.center.x);
        const float x1 = std::max(a.center.x, b.center.x);
        const float z0 = std::min(a.center.z, b.center.z);
        const float z1 = std::max(a.center.z, b.center.z);
        for (int x = Cell(x0 - searchPadding); x <= Cell(x1 + searchPadding); ++x) {
            for (int z = Cell(z0 - searchPadding); z <= Cell(z1 + searchPadding); ++z)
                track.grid[{x, z}].push_back(i);
        }
    }
    if (track.gates.size() < 3) throw std::runtime_error("Track too short for ordered gates");
    const auto& line = track.points.front();
    constexpr int checks = 14;
    for (int row = 0; row < 2; ++row) {
        for (int i = 0; i < checks; ++i) {
            const Vector3 left = Offset(line, line.width * (float(i) / checks - 0.5f), 0.039f);
            const Vector3 right = Offset(line, line.width * (float(i + 1) / checks - 0.5f), 0.039f);
            const Vector3 forward = Vector3Scale(line.tangent, 0.55f);
            const Vector3 shift = Vector3Scale(forward, row - 1.0f);
            const Vector3 a = Vector3Add(left, shift), b = Vector3Add(right, shift);
            quad(a, b, Vector3Add(b, forward), Vector3Add(a, forward),
                 (row + i) % 2 ? RAYWHITE : Color{28, 31, 38, 255});
        }
    }
    // Place vegetation deterministically outside the road and shoulders.
    std::uint32_t seed = 49871;
    const auto random = [&] {
        seed = 1664525u * seed + 1013904223u;
        return float(seed >> 8) / 16777216.0f;
    };
    float propDistance = -9;
    for (const auto& point : track.points) {
        if (point.distance - propDistance < 9) continue;
        propDistance = point.distance;
        for (const float side : {-1.0f, 1.0f}) {
            if (random() < 0.22f) continue;
            const float distance = point.width / 2 + 5.5f + 36 * random();
            Vector3 base = Offset(point, side * distance);
            const auto road = track.Sample(base);
            if (std::abs(road.lateral) < road.road.width / 2 + 4.5f ||
                std::any_of(track.signs.begin(), track.signs.end(), [&](const Sign& sign) {
                    return Vector3DistanceSqr(base, sign.base) < 121;
                })) continue;
            base.y = road.road.center.y;
            track.props.push_back({base, 3.8f + 9.0f * random(), true});
        }
    }
    const Vector3 origin = control.front().center;
    for (int i = 0; i < 15; ++i) {
        const float angle = i * (2 * PI / 15) + 0.20f * random();
        const float radius = 545 + 95 * random();
        const Vector3 base{origin.x + std::cos(angle) * radius, track.ground,
                           origin.z + std::sin(angle) * radius};
        if (std::abs(track.Sample(base).lateral) > 85)
            track.props.push_back({base, 48 + 78 * random(), false});
    }
    return track;
}

TrackPoint Track::AtDistance(float distance) const
{
    distance = std::fmod(distance, length);
    if (distance < 0) distance += length;
    const auto next = std::upper_bound(points.begin(), points.end(), distance,
                                       [](float d, const TrackPoint& p) { return d < p.distance; });
    const auto& a = *std::prev(next);
    const auto& b = next == points.end() ? points.front() : *next;
    const float end = next == points.end() ? length : b.distance;
    const float t = (distance - a.distance) / std::max(0.001f, end - a.distance);
    return {Vector3Lerp(a.center, b.center, t), Vector3Normalize(Vector3Lerp(a.tangent, b.tangent, t)),
            Vector3Normalize(Vector3Lerp(a.right, b.right, t)), Lerp(a.width, b.width, t), distance, a.grass};
}

RoadSample Track::Sample(Vector3 position) const
{
    float nearest = std::numeric_limits<float>::max();
    TrackPoint road{};
    const auto consider = [&](std::size_t i) {
        const auto& a = points[i];
        const auto& b = points[(i + 1) % points.size()];
        const Vector2 span{b.center.x - a.center.x, b.center.z - a.center.z};
        const Vector2 delta{position.x - a.center.x, position.z - a.center.z};
        const float t = Clamp(Vector2DotProduct(delta, span) / std::max(1e-6f, Vector2LengthSqr(span)), 0, 1);
        const float squared = Vector2LengthSqr(Vector2Subtract(delta, Vector2Scale(span, t)));
        if (squared >= nearest) return;
        nearest = squared;
        road = {Vector3Lerp(a.center, b.center, t), Vector3Normalize(Vector3Lerp(a.tangent, b.tangent, t)),
                Vector3Normalize(Vector3Lerp(a.right, b.right, t)), Lerp(a.width, b.width, t),
                Lerp(a.distance, i + 1 == points.size() ? length : b.distance, t), a.grass};
    };
    const auto cell = grid.find({Cell(position.x), Cell(position.z)});
    if (cell != grid.end()) for (auto i : cell->second) consider(i);
    if (nearest >= searchPadding * searchPadding) {
        for (std::size_t i = 0; i < points.size(); ++i) consider(i);
    }
    const float sideways = Vector3DotProduct(Vector3Subtract(position, road.center), road.right);
    const float offset = std::sqrt(nearest) - road.width / 2;
    const bool onRoad = offset <= 0;
    road.center.y = Lerp(road.center.y, ground + 0.01f, Clamp(offset / 15, 0, 1));
    return {road, sideways, onRoad,
            {onRoad && !road.grass ? 1.0f : grassGrip,
             onRoad && !road.grass ? 0.0f : grassResistance,
             onRoad ? road.tangent.y : 0.0f}};
}

CarState Track::StartingCar() const
{
    CarState car;
    const auto& start = points.front();
    car.heading = std::atan2(-start.tangent.x, start.tangent.z);
    car.position = Vector3Subtract(start.center, Vector3Scale(start.tangent, 4));
    car.position.y = Sample(car.position).road.center.y;
    return car;
}

void Track::Draw(Vector3 observer) const
{
    DrawPlane({observer.x, ground, observer.z}, {3000, 3000}, {99, 130, 80, 255});
    rlBegin(RL_TRIANGLES);
    for (const auto& t : triangles) {
        if (rlCheckRenderBatchLimit(3)) {
            rlEnd();
            rlBegin(RL_TRIANGLES);
        }
        rlColor4ub(t.color.r, t.color.g, t.color.b, 255);
        rlVertex3f(t.a.x, t.a.y, t.a.z);
        rlVertex3f(t.b.x, t.b.y, t.b.z);
        rlVertex3f(t.c.x, t.c.y, t.c.z);
    }
    rlEnd();

    for (const auto& prop : props) {
        const float distance = Vector3DistanceSqr(prop.base, observer);
        if (!prop.tree) {
            DrawCylinder(prop.base, 0, prop.size * 1.35f, prop.size, 5, {112, 145, 145, 255});
        } else if (distance < 220 * 220) {
            const float h = prop.size;
            DrawCylinder(prop.base, h * 0.036f, h * 0.053f, h * 0.4f, 5, {109, 88, 59, 255});
            DrawCylinder({prop.base.x, prop.base.y + h * 0.23f, prop.base.z},
                         0, h * 0.26f, h * 0.68f, 6, {53, 96, 80, 255});
            DrawCylinder({prop.base.x, prop.base.y + h * 0.51f, prop.base.z},
                         0, h * 0.20f, h * 0.53f, 6, {72, 117, 89, 255});
        }
    }

    for (const auto& sign : signs) {
        if (Vector3DistanceSqr(sign.base, observer) > 250 * 250) continue;
        rlPushMatrix();
        rlTranslatef(sign.base.x, sign.base.y, sign.base.z);
        rlRotatef(std::atan2(sign.facing.x, sign.facing.z) * RAD2DEG, 0, 1, 0);
        if (sign.metres > 0) {
            rlScalef(1.15f, 1.12f, 1);
            DrawBrakingBoard(sign.metres);
        } else DrawChevron(sign.direction);
        rlPopMatrix();
    }

    const auto& start = points.front();
    const float post = start.width / 2 + 0.86f;
    rlPushMatrix();
    rlTranslatef(start.center.x, start.center.y, start.center.z);
    rlRotatef(std::atan2(start.tangent.x, start.tangent.z) * RAD2DEG, 0, 1, 0);
    constexpr Color steel{57, 72, 78, 255};
    for (const float x : {-post, post}) {
        DrawCube({x, 2.85f, 0}, 0.30f, 5.8f, 0.54f, steel);
        DrawCube({x, 0.35f, 0}, 0.73f, 0.75f, 0.76f, {168, 178, 169, 255});
    }
    DrawCube({0, 5.55f, 0}, 2 * post + 0.2f, 0.82f, 0.71f, steel);
    DrawCube({0, 5.52f, -0.371f}, start.width * 0.48f, 0.20f, 0.026f, {227, 233, 117, 255});
    for (int i = -2; i <= 2; ++i) {
        DrawCube({i * 0.32f, 5.06f, -0.18f}, 0.24f, 0.20f, 0.36f, {53, 58, 60, 255});
        DrawCube({i * 0.32f, 5.06f, -0.37f}, 0.12f, 0.10f, 0.021f, {220, 100, 54, 255});
    }
    rlPopMatrix();
}

bool Track::CrossedGate(std::size_t gate, Vector3 before, Vector3 after) const
{
    const auto& line = Gate(gate);
    const Vector3 tangent = Vector3Normalize({line.tangent.x, 0, line.tangent.z});
    const float a = Vector3DotProduct(Vector3Subtract(before, line.center), tangent);
    const float b = Vector3DotProduct(Vector3Subtract(after, line.center), tangent);
    if (a >= 0 || b < 0) return false;
    const Vector3 crossing = Vector3Subtract(Vector3Lerp(before, after, -a / (b - a)), line.center);
    return std::abs(Vector3DotProduct(crossing, line.right)) <= line.width / 2 && std::abs(crossing.y) < 2.5f;
}

bool LapProgress::Update(const Track& track, Vector3 before, Vector3 after)
{
    if (passed > track.GateCount()) return true;
    if (track.CrossedGate(passed % track.GateCount(), before, after)) ++passed;
    return passed > track.GateCount();
}

std::vector<Track> LoadTracks(const std::filesystem::path& directory)
{
    std::vector<std::filesystem::path> paths;
    for (const auto& entry : std::filesystem::directory_iterator(directory)) {
        if (entry.is_regular_file() && entry.path().extension() == ".track") paths.push_back(entry.path());
    }
    std::sort(paths.begin(), paths.end());
    if (paths.empty()) throw std::runtime_error("No tracks in " + directory.string());
    std::vector<Track> tracks;
    for (const auto& path : paths) tracks.push_back(Track::Load(path));
    return tracks;
}
