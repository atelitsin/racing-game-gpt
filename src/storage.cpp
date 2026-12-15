#include "storage.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <random>

namespace {
constexpr std::size_t capacity = 5;

std::filesystem::path RecordFile(const std::filesystem::path& directory, const std::string& track)
{
    auto file = std::filesystem::path(track);
    file += ".times";
    return directory / file;
}
}

std::filesystem::path RecordDirectory()
{
#ifdef _WIN32
    if (const auto* appData = _wgetenv(L"APPDATA"); appData && *appData)
        return std::filesystem::path(appData) / "Alpine Racing";
    if (const auto* profile = _wgetenv(L"USERPROFILE"); profile && *profile)
        return std::filesystem::path(profile) / ".alpine-racing";
#else
    if (const auto* home = std::getenv("HOME"); home && *home)
        return std::filesystem::path(home) / ".alpine-racing";
#endif
    return {};
}

Records LoadRecords(const std::filesystem::path& directory, const std::string& track)
{
    if (directory.empty()) return {};
    std::ifstream file(RecordFile(directory, track));
    file.imbue(std::locale::classic());
    Records result;
    for (double seconds; file >> seconds;) {
        if (std::isfinite(seconds) && seconds > 0) result.push_back(seconds);
    }
    std::sort(result.begin(), result.end());
    if (result.size() > capacity) result.resize(capacity);
    return result;
}

bool SaveLap(const std::filesystem::path& directory, const std::string& track, double seconds)
{
    if (directory.empty() || !std::isfinite(seconds) || seconds <= 0) return false;
    std::error_code error;
    std::filesystem::create_directories(directory, error);
    if (error) return false;
    Records records = LoadRecords(directory, track);
    records.insert(std::upper_bound(records.begin(), records.end(), seconds), seconds);
    if (records.size() > capacity) records.resize(capacity);

    const auto file = RecordFile(directory, track);
    auto temporary = file;
    const auto timestamp = std::chrono::steady_clock::now().time_since_epoch().count();
    temporary += ".";
    temporary += std::to_string(timestamp);
    temporary += ".";
    temporary += std::to_string(std::random_device{}());
    temporary += ".tmp";
    {
        std::ofstream out(temporary);
        out.imbue(std::locale::classic());
        out << std::setprecision(std::numeric_limits<double>::max_digits10);
        for (const auto record : records) out << record << '\n';
        out.close();
        if (!out) error = std::make_error_code(std::errc::io_error);
    }
    if (!error) std::filesystem::rename(temporary, file, error);
    if (!error) return true;
    std::error_code cleanup;
    std::filesystem::remove(temporary, cleanup);
    return false;
}
