#include "hud.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <cstdio>
#include <string>

namespace {
constexpr Color panel{14, 23, 30, 230};
constexpr Color paper{240, 240, 222, 255};
constexpr Color soft{172, 190, 184, 255};
constexpr Color accent{233, 244, 117, 255};

std::string LapTime(double seconds)
{
    if (seconds <= 0) return "--:--.---";
    const auto ms = std::llround(seconds * 1000);
    char text[48];
    std::snprintf(text, sizeof(text), "%02lld:%02lld.%03lld",
                  ms / 60000, ms / 1000 % 60, ms % 1000);
    return text;
}

void Label(const char* text, int x, int y, int size, Color color = paper)
{
    DrawText(text, x, y, size, color);
}

void Center(const char* text, int x, int y, int size, Color color = paper)
{
    Label(text, x - MeasureText(text, size) / 2, y, size, color);
}

void Option(const char* text, int x, int y, int width, bool active)
{
    DrawRectangle(x, y, width, 43, active ? accent : Color{35, 44, 49, 255});
    Label(text, x + 14, y + 11, 22, active ? panel : paper);
}

void Minimap(const Track& track, const CarState& car, const TrackPoint* missed, int x, int y)
{
    constexpr int width = 224, height = 184, pad = 17;
    float minX = std::numeric_limits<float>::max(), minZ = minX;
    float maxX = -minX, maxZ = -minX;
    const auto& points = track.Points();
    for (const auto& p : points) {
        minX = std::min(minX, p.center.x);
        maxX = std::max(maxX, p.center.x);
        minZ = std::min(minZ, p.center.z);
        maxZ = std::max(maxZ, p.center.z);
    }
    const float scale = std::min((width - 2 * pad) / std::max(1.0f, maxX - minX),
                                 (height - 2 * pad) / std::max(1.0f, maxZ - minZ));
    const auto map = [&](Vector3 p) -> Vector2 {
        return {x + width / 2.0f + (p.x - (minX + maxX) / 2) * scale,
                y + height / 2.0f - (p.z - (minZ + maxZ) / 2) * scale};
    };
    DrawRectangle(x, y, width, height, panel);
    for (std::size_t i = 0; i < points.size(); ++i)
        DrawLineEx(map(points[i].center), map(points[(i + 1) % points.size()].center), 2.35f, soft);
    DrawCircleV(map(points.front().center), 3.3f, paper);
    if (missed) DrawCircleLinesV(map(missed->center), 6.0f, ORANGE);
    Vector2 marker = map(car.position);
    marker.x = std::clamp(marker.x, x + 5.0f, x + width - 5.0f);
    marker.y = std::clamp(marker.y, y + 5.0f, y + height - 5.0f);
    DrawCircleV(marker, 5.3f, panel);
    DrawCircleV(marker, 3.8f, accent);
}

void Controls(int w, int h)
{
    DrawRectangle(0, 0, w, h, {8, 15, 20, 200});
    constexpr int width = 686, height = 385;
    const int x = (w - width) / 2, y = (h - height) / 2;
    DrawRectangle(x, y, width, height, panel);
    DrawRectangle(x, y, width, 4, accent);
    Label("CONTROLS", x + 24, y + 22, 38);
    Label("KEYBOARD", x + 224, y + 87, 16, accent);
    Label("GAMEPAD", x + 464, y + 87, 16, accent);
    const char* const rows[][3] = {
        {"Steer", "A / D or arrows", "Left stick"},
        {"Accelerate / brake", "W / S or arrows", "Right / left trigger"},
        {"Handbrake", "Space", "A"},
        {"Shift up / down", "1 / 2", "X / Y"},
        {"Camera", "C", "B"},
        {"Pause / resume", "P", "Start"},
        {"Restart attempt", "R", "Pause > Restart"}
    };
    int line = y + 120;
    for (const auto& row : rows) {
        Label(row[0], x + 24, line, 16);
        Label(row[1], x + 224, line, 16, soft);
        Label(row[2], x + 464, line, 16, soft);
        line += 27;
    }
    Label("M   AUTO / MANUAL", x + 24, y + 318, 15, soft);
    Label("ENTER / ESC / B   BACK", x + 24, y + 349, 17, accent);
}

void Interior(View view)
{
    const int w = GetScreenWidth(), h = GetScreenHeight();
    if (view != View::Cockpit) return;
    const Color charcoal{21, 28, 33, 255};
    DrawTriangle({0, 0}, {0, float(h)}, {94, 0}, charcoal);
    DrawTriangle({float(w), 0}, {float(w - 94), 0}, {float(w), float(h)}, charcoal);
    DrawRectangle(0, h - 108, w, 108, charcoal);
    DrawRing({w * 0.42f, h - 33.0f}, 66, 79, 0, 360, 28, {38, 48, 54, 255});
    DrawRectangle(int(w * 0.42f) - 74, h - 36, 148, 13, {38, 48, 54, 255});
}
}

void DrawHud(const Race& race, const CarState& car, const CarSpec& spec, View view, int selection,
             bool canSelectTrack, bool controlsOpen)
{
    const int w = GetScreenWidth(), h = GetScreenHeight();
    const auto phase = race.State();
    const auto& road = race.Road();
    const auto best = race.Best().empty() ? 0.0 : race.Best().front();
    if (phase == Phase::Menu) {
        DrawRectangleGradientH(0, 0, 860, h, Color{9, 17, 24, 255}, Color{9, 17, 24, 0});
        DrawRectangle(40, 48, 68, 6, accent);
        Label("ALPINE", 37, 71, 76);
        Label("RACING", 37, 146, 76);
        Label(road.Name().c_str(), 42, 250, 29);
        Label(TextFormat("%.2f KM   /   TIME TRIAL", road.Length() / 1000), 43, 288, 18, soft);
        if (canSelectTrack) Label("LEFT / RIGHT   CHANGE CIRCUIT", 43, 318, 15, accent);
        Option("Start", 42, 355, 310, selection == 0);
        Option("Controls", 42, 406, 310, selection == 1);
        Option("Quit", 42, 457, 310, selection == 2);
        Label("WASD / ARROWS   DRIVE", 43, h - 76, 17, soft);
        Label("SPACE   HANDBRAKE      C   CAMERA", 43, h - 48, 17, soft);

        DrawRectangle(w - 275, 48, 235, 57 + 28 * std::max<int>(1, int(race.Best().size())), panel);
        Label("TRACK RECORDS", w - 257, 65, 19, accent);
        if (race.Best().empty()) Label(LapTime(0).c_str(), w - 256, 101, 19, soft);
        for (std::size_t i = 0; i < race.Best().size(); ++i)
            Label(TextFormat("%02d   %s", int(i + 1), LapTime(race.Best()[i]).c_str()),
                  w - 256, 101 + int(i) * 28, 19);
        if (controlsOpen) Controls(w, h);
        return;
    }

    const auto roadSample = road.Sample(car.position);
    const auto& nextGate = road.Gate(race.GatesPassed());
    const float skipped = std::fmod(roadSample.road.distance - nextGate.distance + road.Length(), road.Length());
    const bool missed = phase == Phase::Racing && skipped > 18 && skipped < road.Length() / 2;
    Interior(view);
    Minimap(road, car, missed ? &nextGate : nullptr, w - 256, 29);
    DrawRectangle(32, 29, 274, 145, panel);
    Label("LAP 01 / 01", 47, 42, 17, accent);
    Label(LapTime(race.Time()).c_str(), 46, 63, 37);
    Label(TextFormat("BEST   %s", LapTime(best).c_str()), 48, 110, 17, soft);
    const auto& splits = race.Splits();
    const int completed = int(splits[0] > 0) + int(splits[1] > 0) + int(splits[2] > 0);
    if (completed > 0 && completed < 3 && race.Time() - splits[completed - 1] < 4) {
        const auto sector = static_cast<std::size_t>(completed - 1);
        Label(TextFormat("S%d   %s", completed, LapTime(race.SectorTime(sector)).c_str()), 48, 140, 16, accent);
        if (race.HasSplitReference()) {
            const double delta = race.SplitDelta(sector);
            Label(TextFormat("%+.3f", delta), 219, 140, 16, delta > 0 ? ORANGE : accent);
        }
    } else {
        Label(TextFormat("SECTOR %d / 3", std::min(completed + 1, 3)), 48, 140, 16, soft);
    }

    const int ix = w - 281, iy = h - 143;
    DrawRectangle(ix, iy, 249, 112, panel);
    Label(TextFormat("%03d", int(std::lround(car.speed * 3.6f))), ix + 14, iy + 7, 51);
    Label("KM/H", ix + 112, iy + 31, 15, soft);
    Label(TextFormat("%s%d", car.manual ? "M" : "A", car.gear + 1), ix + 181, iy + 18, 30, accent);
    Label(TextFormat("%04d RPM", int(car.rpm > 0 ? car.rpm : spec.idle)), ix + 16, iy + 62, 16, soft);
    DrawRectangle(ix + 16, iy + 89, 217, 8, {60, 74, 73, 255});
    DrawRectangle(ix + 16, iy + 89, int(217 * std::clamp(car.rpm / spec.redline, 0.f, 1.f)), 8,
                  car.rpm > spec.upshift ? RED : accent);

    const int progress = int(std::min(race.GatesPassed(), road.GateCount()) * 100 / road.GateCount());
    DrawRectangle(32, h - 77, 272, 46, panel);
    Label(TextFormat("%03d%%  /  %s", progress,
                     roadSample.onRoad && !roadSample.road.grass ? "ASPHALT" : "GRASS"),
          46, h - 61, 17, roadSample.onRoad ? soft : accent);

    if (missed) {
        DrawRectangle(w / 2 - 139, 29, 278, 42, panel);
        Center("MISSED GATE   /   R RESTART", w / 2, 43, 16, accent);
    }
    if (phase == Phase::Countdown || (phase == Phase::Racing && race.Time() < 0.8)) {
        const char* text = phase == Phase::Countdown ? TextFormat("%d", int(std::ceil(race.Countdown()))) : "GO";
        Center(text, w / 2 + 3, h / 3 + 3, 104, panel);
        Center(text, w / 2, h / 3, 104, accent);
    }
    if (phase == Phase::Paused || phase == Phase::Finished) {
        DrawRectangle(0, 0, w, h, {8, 15, 20, 167});
        const int height = phase == Phase::Paused ? 348 : 391;
        const int x = w / 2 - 221, y = (h - height) / 2;
        DrawRectangle(x, y, 442, height, panel);
        DrawRectangle(x, y, 442, 4, accent);
        if (phase == Phase::Paused) {
            Label("PAUSED", x + 22, y + 30, 45);
            Option("Resume", x + 22, y + 114, 398, selection == 0);
            Option("Restart", x + 22, y + 166, 398, selection == 1);
            Option("Controls", x + 22, y + 218, 398, selection == 2);
            Option("Main menu", x + 22, y + 270, 398, selection == 3);
        } else {
            Label(race.NewRecord() ? "NEW TRACK RECORD" : "LAP COMPLETE", x + 22, y + 22, 23, accent);
            Label(LapTime(race.Time()).c_str(), x + 22, y + 57, 57);
            Label(TextFormat("SESSION BEST    %s", LapTime(race.SessionBest()).c_str()), x + 23, y + 128, 19, soft);
            Label(TextFormat("TRACK BEST       %s", LapTime(best).c_str()), x + 23, y + 156, 19, soft);
            for (std::size_t i = 0; i < splits.size(); ++i) {
                Label(TextFormat("S%d  %s", int(i + 1), LapTime(race.SectorTime(i)).c_str()),
                      x + 23 + int(i) * 131, y + 192, 15, accent);
            }
            if (!race.Saved()) Label("RECORD FILE UNAVAILABLE", x + 23, y + 220, 15, soft);
            Option("Restart", x + 22, y + 249, 398, selection == 0);
            Option("Main menu", x + 22, y + 301, 398, selection == 1);
        }
    }
    if (controlsOpen) Controls(w, h);
}
