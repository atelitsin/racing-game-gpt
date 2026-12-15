#include <raylib.h>
#include <algorithm>
#include <string_view>

int main(int argc, char** argv)
{
    int frames = argc == 2 && std::string_view(argv[1]) == "--smoke" ? 60 : -1;
    InitWindow(1280, 720, "Alpine Racing");
    SetTargetFPS(60);
    constexpr double step = 1.0 / 120.0;
    double accumulator = 0;
    while (!WindowShouldClose() && frames != 0) {
        accumulator += std::min<double>(GetFrameTime(), 0.1);
        while (accumulator >= step) {
            accumulator -= step;
        }
        BeginDrawing();
        ClearBackground(SKYBLUE);
        DrawText("ALPINE RACING", 48, 48, 32, DARKBLUE);
        EndDrawing();
        if (frames > 0) --frames;
    }
    CloseWindow();
}
