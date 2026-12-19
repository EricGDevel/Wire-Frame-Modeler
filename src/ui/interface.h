#if !defined(INTERFACE_HEADER)
#define INTERFACE_HEADER

#include <raylib.h>

#include "renderer/renderer.h"
#include "scene/scene.h"
#include "scene/primitives.h"

static inline Vec4 V4FromColor(Color c) {
    return (Vec4){(float)(c).r / 255.f, (float)(c).g / 255.f, (float)(c).b / 255.f, (float)(c).a / 255.f};
}

static inline Color ColorFromV4(Vec4 v) {
    v = V4Clamp(v, 0.0f, 1.0f);
    return (Color){(int)(v.r * 255.f), (int)(v.g * 255.f), (int)(v.b * 255.f), (int)(v.a * 255.f)};
}

void FocusCameraOnPoint(Camera *cam, Vec3 targetPos);
Vec3 TransformDeltaByRotation(Vec3 localDelta, Vec3 rotation, bool localSpace);
Vec3 TransformDeltaByCamera(Vec3 localDelta, const Camera *cam, bool relativeToCamera);
void CreateInterface(RenderSettings *settings, Scene *scene);

#endif // INTERFACE_HEADER
