#include "view.hpp"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <string>

#include "level.hpp"

namespace {

constexpr int kMinCustomW = 320;
constexpr int kMinCustomH = 180;
constexpr int kMaxCustomW = 7680;
constexpr int kMaxCustomH = 4320;

RenderTexture2D gWorldTarget{};

bool EqualsIgnoreCase(const char* a, const char* b) {
    if (!a || !b) return false;
    while (*a && *b) {
        if (std::tolower(static_cast<unsigned char>(*a)) !=
            std::tolower(static_cast<unsigned char>(*b))) {
            return false;
        }
        ++a;
        ++b;
    }
    return *a == '\0' && *b == '\0';
}

bool ParsePositiveInt(const std::string& s, int maxVal, int& out) {
    if (s.empty()) return false;
    long long val = 0;
    for (unsigned char ch : s) {
        if (!std::isdigit(ch)) return false;
        val = val * 10 + (ch - '0');
        if (val > maxVal) return false;
    }
    out = static_cast<int>(val);
    return true;
}

void EnsureWorldTarget() {
    if (gWorldTarget.id != 0) return;
    gWorldTarget = LoadRenderTexture(kWorldW, kWorldH);
    SetTextureFilter(gWorldTarget.texture, TEXTURE_FILTER_POINT);
}

} // namespace

ViewRect ComputeView(int windowW, int windowH) {
    if (windowW <= 0 || windowH <= 0) {
        return ViewRect{1.0f, Vector2{0.0f, 0.0f}};
    }

    float sx = static_cast<float>(windowW) / static_cast<float>(kWorldW);
    float sy = static_cast<float>(windowH) / static_cast<float>(kWorldH);
    float scale = std::min(sx, sy);

    float drawnW = static_cast<float>(kWorldW) * scale;
    float drawnH = static_cast<float>(kWorldH) * scale;

    ViewRect rect{};
    rect.scale = scale;
    rect.offset = Vector2{
        (static_cast<float>(windowW) - drawnW) * 0.5f,
        (static_cast<float>(windowH) - drawnH) * 0.5f,
    };
    return rect;
}

bool ParseWindowSize(const char* text, int& width, int& height) {
    if (!text || text[0] == '\0') return false;

    if (EqualsIgnoreCase(text, "720p")) {
        width = 1280;
        height = 720;
        return true;
    }
    if (EqualsIgnoreCase(text, "1080p")) {
        width = 1920;
        height = 1080;
        return true;
    }
    if (EqualsIgnoreCase(text, "4k")) {
        width = 3840;
        height = 2160;
        return true;
    }

    std::string raw(text);
    size_t sep = raw.find_first_of("xX");
    if (sep == std::string::npos) return false;
    // Reject extra separators like "1280x720x".
    if (raw.find_first_of("xX", sep + 1) != std::string::npos) return false;

    int w = 0;
    int h = 0;
    if (!ParsePositiveInt(raw.substr(0, sep), kMaxCustomW, w)) return false;
    if (!ParsePositiveInt(raw.substr(sep + 1), kMaxCustomH, h)) return false;

    if (w < kMinCustomW || w > kMaxCustomW || h < kMinCustomH || h > kMaxCustomH) {
        return false;
    }

    width = w;
    height = h;
    return true;
}

float ViewScale() {
    return ComputeView(GetScreenWidth(), GetScreenHeight()).scale;
}

Vector2 WorldMouse() {
    ViewRect rect = ComputeView(GetScreenWidth(), GetScreenHeight());
    Vector2 mouse = GetMousePosition();
    if (rect.scale <= 0.0f) return Vector2{0.0f, 0.0f};
    return Vector2{
        (mouse.x - rect.offset.x) / rect.scale,
        (mouse.y - rect.offset.y) / rect.scale,
    };
}

void ViewBegin() {
    EnsureWorldTarget();
    BeginTextureMode(gWorldTarget);
}

void ViewEnd() {
    EndTextureMode();

    int winW = GetScreenWidth();
    int winH = GetScreenHeight();
    ViewRect rect = ComputeView(winW, winH);

    ClearBackground(BLACK);

    Rectangle src{
        0.0f,
        0.0f,
        static_cast<float>(gWorldTarget.texture.width),
        -static_cast<float>(gWorldTarget.texture.height),
    };
    Rectangle dst{
        rect.offset.x,
        rect.offset.y,
        static_cast<float>(kWorldW) * rect.scale,
        static_cast<float>(kWorldH) * rect.scale,
    };
    DrawTexturePro(gWorldTarget.texture, src, dst, Vector2{0.0f, 0.0f}, 0.0f, WHITE);
}
