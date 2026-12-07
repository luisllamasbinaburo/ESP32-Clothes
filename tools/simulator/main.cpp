// Copyright (c) 2026 Luis Llamas. SPDX-License-Identifier: AGPL-3.0-or-later
// Executes the actual Arduino sketch with scripted or keyboard IMU/button input.
#include "Arduino.h"
#include "M5Unified.h"
#include "../../Clothes/Clothes.ino"
#include "GifWriter.h"
#include <chrono>
#include <filesystem>
#include <map>
#include <stdexcept>
#include <string>
#ifdef _WIN32
#include <windows.h>
#endif

namespace {
constexpr float Pi = 3.14159265359f;
constexpr uint32_t Transparent = 0xFF00FF;
constexpr int Zoom = 2;
float angle = 0;

struct Frame {
    int w, h;
    std::vector<uint32_t> pixels;
    Frame(int width, int height) : w(width), h(height), pixels(size_t(w) * h, Transparent) {}
    void Pixel(int x, int y, uint32_t c) {
        if (x >= 0 && y >= 0 && x < w && y < h) pixels[size_t(y) * w + x] = c;
    }
    void RoundRect(int x, int y, int width, int height, int r, uint32_t c) {
        for (int j = 0; j < height; ++j) for (int i = 0; i < width; ++i) {
            const int dx = i < r ? r - i : i >= width - r ? i - (width - r - 1) : 0;
            const int dy = j < r ? r - j : j >= height - r ? j - (height - r - 1) : 0;
            if (dx * dx + dy * dy <= r * r) Pixel(x + i, y + j, c);
        }
    }
};

uint32_t Rgb(uint16_t c) {
    return (((c >> 11) * 255 / 31) << 16) | ((((c >> 5) & 63) * 255 / 63) << 8) | ((c & 31) * 255 / 31);
}

Frame Device() {
    const int sw = M5.Display.width() * Zoom, sh = M5.Display.height() * Zoom;
    Frame f(sw + 68, sh + 126);
    f.RoundRect(f.w - 14, 110, 14, 50, 5, M5.BtnB.isPressed() ? 0x596674 : 0x24303D);
    f.RoundRect(0, 0, f.w - 6, f.h, 32, 0xFF6A13);
    f.RoundRect(22, 22, sw + 18, sh + 18, 8, 0x111111);
    f.RoundRect((f.w - 6) / 2 - 33, sh + 65, 66, 34, 11, M5.BtnA.isPressed() ? 0x596674 : 0x24303D);
    for (int y = 0; y < sh; ++y) for (int x = 0; x < sw; ++x)
        f.Pixel(31 + x, 31 + y, Rgb(M5.Display.readPixel(x / Zoom, y / Zoom)));
    return f;
}

void Input() {
    M5.Imu.ax = -std::sin(angle * Pi / 180);
    M5.Imu.ay = std::cos(angle * Pi / 180);
    M5.Imu.az = 0;
}

void Tick(uint32_t ms = 20) {
    SimAdvance(ms);
    Input();
    loop();
    // Buttons are momentary events unless the interactive driver sets them again.
    M5.BtnA.pending = M5.BtnB.pending = false;
}

void Restart() {
    M5.BtnA = {}; M5.BtnB = {};
    angle = 0;
    accelX = 0; accelY = 1;
    g_simMillis = 0;
    Input();
    setup();
    if (!ready) throw std::runtime_error("Canvas allocation failed");
}

// Small fixed palette: the exact RGB565 colors used by the real sketch, plus the case colors.
std::vector<uint32_t> Palette() {
    std::vector<uint32_t> result = {Transparent, 0xFF6A13, 0x111111, 0x24303D, 0x596674};
    for (auto color : {0x0A111B, 0x131E2B, 0x40C2CD, 0xE1EEF1, 0x1A7991, 0x104B6E, 0xFFAA48}) {
        const uint16_t c = SimGfx::color565((color >> 16) & 255, (color >> 8) & 255, color & 255);
        result.push_back(Rgb(c));
    }
    for (int light = 0; light < 2; ++light) for (int shade = 0; shade < 8; ++shade) {
        const float brightness = 0.38f + shade * 0.085f;
        const auto color = SimGfx::color565(static_cast<uint8_t>((light ? 36 : 22) * brightness),
            static_cast<uint8_t>((light ? 166 : 105) * brightness),
            static_cast<uint8_t>((light ? 186 : 145) * brightness));
        result.push_back(Rgb(color));
    }
    return result;
}

class Recorder {
public:
    explicit Recorder(const std::string& path) {
        const auto palette = Palette();
        for (size_t i = 0; i < palette.size(); ++i) _index[palette[i]] = static_cast<uint8_t>(i);
        const Frame f = Device();
        if (!_gif.Open(path.c_str(), f.w, f.h, 1, palette, 0)) throw std::runtime_error("Cannot write " + path);
    }
    void Add() {
        const Frame f = Device();
        std::vector<uint8_t> indices(f.pixels.size());
        for (size_t i = 0; i < indices.size(); ++i) {
            const auto color = _index.find(f.pixels[i]);
            if (color == _index.end()) throw std::runtime_error("Unexpected framebuffer color");
            indices[i] = color->second;
        }
        _gif.AddFrame(indices, 4); // 25 fps, in real simulation time.
        ++_frames;
    }
    void Close() { _gif.Close(); std::printf("Recorded %d frames\n", _frames); }
private:
    GifWriter _gif;
    std::map<uint32_t, uint8_t> _index;
    int _frames = 0;
};

// Short looping clip of one attachment mode. The cloth settles for two sway periods first,
// then exactly one period is recorded, so the loop restarts without a visible jump.
void ModeClip(const std::filesystem::path& out, const char* name, int mode) {
    constexpr int Frames = 100;  // 4 s at 25 fps.
    Restart();
    for (int n = 0; n < mode; ++n) { M5.BtnB.pending = true; Tick(); Tick(); }
    const float amplitude = mode == 2 ? 40.0f : 30.0f;
    auto step = [&](int frame) {
        angle = amplitude * std::sin(2 * Pi * frame / Frames);
        Tick(); Tick();
    };
    for (int frame = 0; frame < 2 * Frames; ++frame) step(frame);
    Recorder recorder((out / name).string());
    for (int frame = 0; frame < Frames; ++frame) { step(frame); recorder.Add(); }
    recorder.Close();
}

// The fabric hangs, drops onto the floor and stays there briefly before the loop restarts.
void ReleaseClip(const std::filesystem::path& out) {
    Restart();
    for (int n = 0; n < 75; ++n) Tick();
    Recorder recorder((out / "released.gif").string());
    for (int frame = 0; frame < 100; ++frame) {
        if (frame == 20) M5.BtnA.pending = true;
        Tick(); Tick();
        recorder.Add();
    }
    recorder.Close();
}

void Export(const std::filesystem::path& out) {
    std::filesystem::create_directories(out);
    Restart();
    Recorder recorder((out / "demo.gif").string());
    // Two pins: swing, release, reset. Then demonstrate each remaining attachment.
    for (int frame = 0; frame < 300; ++frame) {
        const float seconds = frame * 0.04f;
        angle = 35 * std::sin(seconds * 1.8f);
        if (frame == 80 || frame == 115) M5.BtnA.pending = true;
        if (frame == 150 || frame == 225) M5.BtnB.pending = true;
        Tick(); Tick();
        recorder.Add();
    }
    recorder.Close();
    ModeClip(out, "corners.gif", 0);
    ModeClip(out, "edge.gif", 1);
    ModeClip(out, "one-corner.gif", 2);
    ReleaseClip(out);
}

void Require(bool ok, const char* message) {
    if (!ok) throw std::runtime_error(message);
}

void Check() {
    Restart();
    auto pinCount = []() { int n = 0; for (const auto& p : app.Simulation().Particles()) n += p.pinned; return n; };
    Require(pinCount() == 2, "Initial pins");
    M5.BtnA.pending = true; Tick();
    Require(app.Simulation().Released() && pinCount() == 0, "A must release all pins");
    // A held down produces one edge, rather than resetting on every update.
    M5.BtnA.pending = true; Tick();
    Require(app.Simulation().Released(), "A held caused a second event");
    Tick(); M5.BtnA.pending = true; Tick(); Tick();
    Require(!app.Simulation().Released() && pinCount() == 2, "A must rebuild the cloth");
    for (int count : {Config::Columns, 1, 2}) {
        M5.BtnB.pending = true; Tick(); Tick();
        Require(pinCount() == count, "B pin mode cycle");
    }
    // A long rendering stall must be capped to the same physics as a 64 ms update.
    ClothApp reference;
    const auto& a = app.Simulation().Particles();
    const auto& b = reference.Simulation().Particles();
    // Rebuild both at the same instant before comparing their catch-up behavior.
    Require(app.Begin() && reference.Begin(), "Reinitialization");
    const uint32_t now = millis();
    app.Update(now + 10000, 0, 1, false, false);
    reference.Update(now + 64, 0, 1, false, false);
    for (size_t i = 0; i < a.size(); ++i)
        Require(a[i].x == b[i].x && a[i].y == b[i].y && a[i].z == b[i].z, "Unbounded catch-up after stall");
    // Unsigned millisecond rollover must remain a small forward interval.
    g_simMillis = UINT32_MAX - 10;
    Require(app.Begin(), "Rollover initialization");
    app.Update(10, 0, 1, false, false);
    g_simMillis = 0;
    Require(reference.Begin(), "Rollover reference");
    reference.Update(21, 0, 1, false, false);
    for (size_t i = 0; i < a.size(); ++i)
        Require(a[i].x == b[i].x && a[i].y == b[i].y && a[i].z == b[i].z, "Rollover was not a 21 ms step");
    std::puts("Sketch controls, held buttons, pin cycle, stall cap and rollover passed.");
}

#ifdef _WIN32
Frame liveFrame(1, 1);
bool paused = false;
LRESULT CALLBACK WindowProc(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam) {
    switch (message) {
    case WM_KEYDOWN:
        if (!(lParam & (1LL << 30))) {
            if (wParam == 'A') M5.BtnA.pending = true;
            if (wParam == 'B') M5.BtnB.pending = true;
            if (wParam == 'R') Restart();
            if (wParam == VK_SPACE) paused = !paused;
            if (wParam == VK_ESCAPE) DestroyWindow(hwnd);
        }
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        RECT rect; GetClientRect(hwnd, &rect);
        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = liveFrame.w;
        info.bmiHeader.biHeight = -liveFrame.h;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        auto pixels = liveFrame.pixels;
        for (auto& c : pixels) if (c == Transparent) c = 0x0D1117;
        SetStretchBltMode(dc, COLORONCOLOR);
        const double scale = std::min(double(rect.right) / liveFrame.w, double(rect.bottom) / liveFrame.h);
        const int w = static_cast<int>(liveFrame.w * scale), h = static_cast<int>(liveFrame.h * scale);
        FillRect(dc, &rect, static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH)));
        StretchDIBits(dc, (rect.right - w) / 2, (rect.bottom - h) / 2, w, h,
                      0, 0, liveFrame.w, liveFrame.h, pixels.data(), &info, DIB_RGB_COLORS, SRCCOPY);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hwnd, message, wParam, lParam);
}

void Interactive(int autoCloseMs) {
    Restart();
    liveFrame = Device();
    const HINSTANCE instance = GetModuleHandleW(nullptr);
    WNDCLASSW cls{};
    cls.lpfnWndProc = WindowProc;
    cls.hInstance = instance;
    cls.lpszClassName = L"ClothesSimulator";
    cls.hCursor = LoadCursorW(nullptr, MAKEINTRESOURCEW(32512));
    if (!RegisterClassW(&cls)) throw std::runtime_error("Cannot register simulator window");
    HWND hwnd = CreateWindowExW(0, cls.lpszClassName,
        L"ESP32 Clothes | Left/Right: tilt | Up: upright | Down: invert | A: drop/reset | B: pins | Space: pause",
        WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, liveFrame.w + 40, liveFrame.h + 70,
        nullptr, nullptr, instance, nullptr);
    if (!hwnd) throw std::runtime_error("Cannot create simulator window");
    ShowWindow(hwnd, SW_SHOW);
    auto last = std::chrono::steady_clock::now();
    const auto start = last;
    MSG message{};
    bool running = true;
    while (running) {
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            if (message.message == WM_QUIT) running = false;
            TranslateMessage(&message); DispatchMessageW(&message);
        }
        if (!running) break;
        const auto now = std::chrono::steady_clock::now();
        if (autoCloseMs && std::chrono::duration_cast<std::chrono::milliseconds>(now - start).count() >= autoCloseMs) {
            DestroyWindow(hwnd); continue;
        }
        if (std::chrono::duration_cast<std::chrono::milliseconds>(now - last).count() >= 20) {
            last = now;
            if (!paused) {
                if (GetForegroundWindow() == hwnd) {
                    if (GetAsyncKeyState(VK_LEFT) & 0x8000) angle -= 1.8f;
                    if (GetAsyncKeyState(VK_RIGHT) & 0x8000) angle += 1.8f;
                    if (GetAsyncKeyState(VK_UP) & 0x8000) angle = 0;
                    if (GetAsyncKeyState(VK_DOWN) & 0x8000) angle = 180;
                }
                Tick();
                liveFrame = Device();
                InvalidateRect(hwnd, nullptr, FALSE);
            }
        }
        Sleep(1);
    }
}
#endif
} // namespace

int main(int argc, char** argv) {
    try {
        if (argc > 1 && std::string(argv[1]) == "--check") { Check(); return 0; }
        if (argc > 1 && std::string(argv[1]) == "--interactive") {
#ifdef _WIN32
            Interactive(argc > 2 ? std::stoi(argv[2]) : 0);
            return 0;
#else
            throw std::runtime_error("The interactive viewer requires Windows. Image export is portable.");
#endif
        }
        if (argc > 1 && std::string(argv[1]) == "--help") {
            std::puts("clothes_sim [output-directory] | --interactive [auto-close-ms] | --check\n"
                      "Interactive: Left/Right tilt, Up upright, Down invert, A drop/reset, B pins, R restart, Space pause, Esc quit.");
            return 0;
        }
        Export(argc > 1 ? argv[1] : "docs/images");
        return 0;
    } catch (const std::exception& e) { std::fprintf(stderr, "%s\n", e.what()); return 1; }
}
