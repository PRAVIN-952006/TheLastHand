#pragma once

#include "raylib.h"

void ViewBegin();     // start drawing in world units (call after BeginDrawing)
void ViewEnd();       // back to window pixels
Vector2 WorldMouse(); // mouse position in world units
float ViewScale();    // window pixels per world unit (2.0 at 1080p)

struct ViewRect {
    float scale;
    Vector2 offset;
};

ViewRect ComputeView(int windowW, int windowH); // pure maths, no window needed

bool ParseWindowSize(const char* text, int& width, int& height); // "1080p", "4k", "1600x900"
