#pragma once
#include "physics.h"
#include <filesystem>
#include <map>
#include <string>
#include <vector>

struct TrackPoint {
    Vector3 center, tangent, right;
    float width, distance;
    bool grass;
};

struct RoadSample {
    TrackPoint road;
    float lateral;
    bool onRoad;
    Surface surface;
};

class Track {
public:
    static Track Load(const std::filesystem::path& path);
    RoadSample Sample(Vector3 position) const;
    TrackPoint AtDistance(float distance) const;
    CarState StartingCar() const;
    void Draw(Vector3 observer) const;
    bool CrossedGate(std::size_t gate, Vector3 before, Vector3 after) const;

    const std::string& Name() const { return name; }
    const std::string& Id() const { return id; }
    const std::vector<TrackPoint>& Points() const { return points; }
    float Length() const { return length; }
    std::size_t GateCount() const { return gates.size(); }
    const TrackPoint& Gate(std::size_t index) const { return points[gates[index % gates.size()]]; }

private:
    struct Triangle { Vector3 a, b, c; Color color; };
    std::vector<TrackPoint> points;
    std::vector<std::size_t> gates;
    struct Prop { Vector3 base; float size; bool tree; };
    std::vector<Triangle> triangles;
    struct Sign { Vector3 base, facing; int metres; int direction; };
    std::vector<Prop> props;
    std::vector<Sign> signs;
    std::map<std::pair<int, int>, std::vector<std::size_t>> grid;
    std::string name, id;
    float length{}, grassGrip{}, grassResistance{}, ground{};
};

std::vector<Track> LoadTracks(const std::filesystem::path& directory);

class LapProgress {
public:
    bool Update(const Track& track, Vector3 before, Vector3 after);
    std::size_t Passed() const { return passed; }

private:
    std::size_t passed{};
};
