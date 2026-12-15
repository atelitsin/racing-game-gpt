#pragma once
#include <filesystem>
#include <string>
#include <vector>

using Records = std::vector<double>;
std::filesystem::path RecordDirectory();
Records LoadRecords(const std::filesystem::path& directory, const std::string& track);
bool SaveLap(const std::filesystem::path& directory, const std::string& track, double seconds);
