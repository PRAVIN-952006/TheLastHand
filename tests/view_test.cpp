#include "view.hpp"

#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {

void Check(bool passed, const char* name) {
    if (!passed) throw std::runtime_error(name);
    std::cout << "[PASS] " << name << '\n';
}

bool Near(float a, float b, float eps = 0.001f) {
    return std::fabs(a - b) <= eps;
}

void TestComputeView() {
    {
        ViewRect v = ComputeView(960, 540);
        Check(Near(v.scale, 1.0f) && Near(v.offset.x, 0.0f) && Near(v.offset.y, 0.0f),
              "960x540 gives scale 1 and no offset");
    }
    {
        ViewRect v = ComputeView(1920, 1080);
        Check(Near(v.scale, 2.0f) && Near(v.offset.x, 0.0f) && Near(v.offset.y, 0.0f),
              "1920x1080 gives scale 2 and no offset");
    }
    {
        ViewRect v = ComputeView(3840, 2160);
        Check(Near(v.scale, 4.0f) && Near(v.offset.x, 0.0f) && Near(v.offset.y, 0.0f),
              "3840x2160 gives scale 4 and no offset");
    }
    {
        ViewRect v = ComputeView(1280, 720);
        Check(Near(v.scale, 1.333f) && Near(v.offset.x, 0.0f) && Near(v.offset.y, 0.0f),
              "1280x720 gives scale 1.333 and no offset");
    }
    {
        ViewRect v = ComputeView(1280, 800);
        Check(Near(v.scale, 1.333f) && Near(v.offset.x, 0.0f) && Near(v.offset.y, 40.0f),
              "1280x800 gives scale 1.333 and vertical offset 40");
    }
    {
        ViewRect v = ComputeView(1000, 1000);
        Check(Near(v.scale, 1.0417f) && Near(v.offset.x, 0.0f) && Near(v.offset.y, 218.75f),
              "1000x1000 gives scale 1.0417 and vertical offset 218.75");
    }
    {
        // Ultrawide check (pillarbox horizontal offset).
        ViewRect v = ComputeView(1920, 540);
        Check(Near(v.scale, 1.0f) && Near(v.offset.x, 480.0f) && Near(v.offset.y, 0.0f),
              "1920x540 gives scale 1 and horizontal offset 480");
    }
}

void TestParseWindowSize() {
    int w = 0;
    int h = 0;

    Check(ParseWindowSize("720p", w, h) && w == 1280 && h == 720,
          "ParseWindowSize accepts 720p");
    Check(ParseWindowSize("1080p", w, h) && w == 1920 && h == 1080,
          "ParseWindowSize accepts 1080p");
    Check(ParseWindowSize("4k", w, h) && w == 3840 && h == 2160,
          "ParseWindowSize accepts 4k");
    Check(ParseWindowSize("4K", w, h) && w == 3840 && h == 2160,
          "ParseWindowSize accepts 4K");
    Check(ParseWindowSize("1280x720", w, h) && w == 1280 && h == 720,
          "ParseWindowSize accepts 1280x720");
    Check(ParseWindowSize("320x180", w, h) && w == 320 && h == 180,
          "ParseWindowSize accepts lower bound 320x180");
    Check(ParseWindowSize("7680x4320", w, h) && w == 7680 && h == 4320,
          "ParseWindowSize accepts upper bound 7680x4320");

    w = 99;
    h = 99;
    Check(!ParseWindowSize("1280x", w, h) && w == 99 && h == 99,
          "ParseWindowSize rejects 1280x");
    Check(!ParseWindowSize("abc", w, h) && w == 99 && h == 99,
          "ParseWindowSize rejects abc");
    Check(!ParseWindowSize("100x100", w, h) && w == 99 && h == 99,
          "ParseWindowSize rejects 100x100");
    Check(!ParseWindowSize("99999x99999", w, h) && w == 99 && h == 99,
          "ParseWindowSize rejects 99999x99999");
    Check(!ParseWindowSize("960x5000", w, h) && w == 99 && h == 99,
          "ParseWindowSize rejects height above 4320");
    Check(!ParseWindowSize("1280x720x", w, h) && w == 99 && h == 99,
          "ParseWindowSize rejects 1280x720x");
    Check(!ParseWindowSize("", w, h) && !ParseWindowSize(nullptr, w, h),
          "ParseWindowSize rejects empty and null strings");
}

} // namespace

int main() {
    try {
        TestComputeView();
        TestParseWindowSize();
    } catch (const std::exception& e) {
        std::cerr << "[FAIL] " << e.what() << '\n';
        return 1;
    }
    return 0;
}
