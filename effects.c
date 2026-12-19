#include "effects.h"
#include "renderer.h"
#include "math.h"
#include <math.h>
#include <stddef.h>

// Converts NDC depth zNdc in [-1, 1] (-1 = near plane, +1 = far plane) to positive
// world/view-space distance from the camera in [zNear, zFar].
float NDCToWorldDepth(float zNdc, const Camera *cam) {
    if (cam == NULL) {
        return zNdc;
    }

    float zNear = cam->zNear;
    float zFar = cam->zFar;
    if (cam->pType == PTOrthographic) {
        return 0.5f * ((zFar - zNear) * zNdc + (zFar + zNear));
    }

    float denom = zFar * (1.0f - zNdc) + zNear * (1.0f + zNdc);
    if (fabsf(denom) < EPSILON) {
        return zFar;
    }
    return (2.0f * zNear * zFar) / denom;
}

// Blends modelColor toward fogColor based on linear camera distance in [fogNear, fogFar] when enableFog is on.
Vec4 fog(Renderer *renderer, int idx, Vec4 modelColor) {
    const RenderSettings *settings = renderer->settings;
    if (!settings->enableFog) {
        return modelColor;
    }

    float depth = NDCToWorldDepth(renderer->zBuffer[idx], renderer->activeCamera);
    float range = CLAMP(settings->fogFar - settings->fogNear, EPSILON, INFINITY);
    float t = CLAMP((depth - settings->fogNear) / range, 0.0f, 1.0f);

    Vec4 blended = V4Lerp(modelColor, t, settings->fogColor);
    blended.a = modelColor.a;
    return blended;
}
