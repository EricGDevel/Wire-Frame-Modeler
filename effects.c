#include "effects.h"
#include "renderer.h"
#include "math.h"
#include <stddef.h>

// Blends modelColor toward fogColor based on zBuffer[idx] in [fogNear, fogFar] when enableFog is on.
Vec4 fog(Renderer *renderer, int idx, Vec4 modelColor) {
    const RenderSettings *settings = renderer->settings;
    if (!settings->enableFog) {
        return modelColor;
    }

    float depth = renderer->zBuffer[idx];
    float t;
    if (depth <= settings->fogNear) {
        t = 0.0f;
    } else if (depth >= settings->fogFar) {
        t = 1.0f;
    } else {
        t = (depth - settings->fogNear) / (settings->fogFar - settings->fogNear);
    }

    Vec4 blended = V4Lerp(modelColor, t, settings->fogColor);
    blended.a = modelColor.a;
    return blended;
}
