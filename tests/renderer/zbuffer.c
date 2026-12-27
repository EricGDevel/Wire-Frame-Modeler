#include "../test_common.h"

#include <math.h>
#include <stdlib.h>
#include <raylib.h>

#include "renderer/renderer.h"
#include "scene/scene.h"
#include "renderer/effects.h"

static Renderer MakeZTestRenderer(RenderSettings *settings, int width, int height) {
    *settings = MakeDefaultRenderSettings();
    settings->width = width;
    settings->height = height;
    settings->showStats = false;
    settings->showProblem = false;
    settings->showWireframe = false;
    settings->showSolid = true;
    settings->showZBuffer = false;
    settings->showCameras = false;
    settings->showBackdropGrid = false;
    settings->backgroundColor = (Vec4){0.0f, 0.0f, 0.0f, 1.0f};

    Renderer renderer = {};
    renderer.settings = settings;
    renderer.pixels = (Vec4 *)calloc((size_t)(width * height), sizeof(Vec4));
    renderer.zBuffer = (float *)calloc((size_t)(width * height), sizeof(float));
    return renderer;
}

static void FreeZTestRenderer(Renderer *renderer) {
    free(renderer->pixels);
    free(renderer->zBuffer);
    renderer->pixels = NULL;
    renderer->zBuffer = NULL;
}

// Create a single CCW triangle in XY plane at z = zPos with pure emissive color
static Model MakeSolidTriangle(Vec3 a, Vec3 b, Vec3 c, Vec3 emissiveColor) {
    char obj[256];
    snprintf(obj, sizeof(obj),
             "v %.4f %.4f %.4f\n"
             "v %.4f %.4f %.4f\n"
             "v %.4f %.4f %.4f\n"
             "f 1 2 3\n",
             a.x, a.y, a.z, b.x, b.y, b.z, c.x, c.y, c.z);
    Model m = LoadModelFromStr(obj);
    m.material.diffuseColor = (Vec3){0.0f, 0.0f, 0.0f};
    m.material.ambientColor = (Vec3){0.0f, 0.0f, 0.0f};
    m.material.specularColor = (Vec3){0.0f, 0.0f, 0.0f};
    m.material.emissiveColor = emissiveColor;
    return m;
}

static void TestZBufferClearAndDepthWrite(void) {
    RenderSettings settings;
    const int W = 300, H = 300;
    Renderer renderer = MakeZTestRenderer(&settings, W, H);

    Scene scene = {};
    AddCamera(&scene, MakeDefaultCamera()); // Position (0,0,3), looking at (0,0,0)
    AddModel(&scene,
             MakeSolidTriangle((Vec3){-0.5f, -0.5f, 0.0f}, (Vec3){0.5f, -0.5f, 0.0f}, (Vec3){0.0f, 0.5f, 0.0f},
                               (Vec3){1.0f, 0.0f, 0.0f}));

    RenderScene(&scene, &renderer, 0.0);

    int centerIdx = (H / 2) * W + (W / 2);
    int cornerIdx = 0;

    EXPECT_VEC4("ZBuffer: center pixel gets triangle color", renderer.pixels[centerIdx],
                ((Vec4){1.0f, 0.0f, 0.0f, 1.0f}));
    EXPECT_TRUE("ZBuffer: center pixel depth is finite and in [-1, 1]",
                isfinite(renderer.zBuffer[centerIdx]) && renderer.zBuffer[centerIdx] >= -1.0f &&
                    renderer.zBuffer[centerIdx] <= 1.0f);
    EXPECT_VEC4("ZBuffer: corner pixel stays background", renderer.pixels[cornerIdx], settings.backgroundColor);
    EXPECT_TRUE("ZBuffer: corner pixel depth remains +INFINITY", isinf(renderer.zBuffer[cornerIdx]));

    // Hiding the model should clear zBuffer back to +INFINITY on the next frame
    scene.models[0].hidden = true;
    RenderScene(&scene, &renderer, 0.0);
    EXPECT_TRUE("ZBuffer: cleared to +INFINITY on next frame when model hidden", isinf(renderer.zBuffer[centerIdx]));
    EXPECT_VEC4("ZBuffer: color cleared to background when model hidden", renderer.pixels[centerIdx],
                settings.backgroundColor);

    RemoveModel(&scene, 0);
    arrfree(scene.models);
    arrfree(scene.cameras);
    FreeZTestRenderer(&renderer);
}

static void TestZBufferOcclusionBothOrders(void) {
    RenderSettings settings;
    const int W = 200, H = 200;
    Renderer renderer = MakeZTestRenderer(&settings, W, H);
    int centerIdx = (H / 2) * W + (W / 2);

    Vec4 red = (Vec4){1.0f, 0.0f, 0.0f, 1.0f};
    Vec4 blue = (Vec4){0.0f, 0.0f, 1.0f, 1.0f};

    // Order 1: Near (red, z = 0.5) drawn BEFORE Far (blue, z = -1.5)
    {
        Scene scene = {};
        AddCamera(&scene, MakeDefaultCamera());
        AddModel(&scene,
                 MakeSolidTriangle((Vec3){-0.6f, -0.6f, 0.5f}, (Vec3){0.6f, -0.6f, 0.5f}, (Vec3){0.0f, 0.6f, 0.5f},
                                   red.rgb));
        AddModel(&scene,
                 MakeSolidTriangle((Vec3){-1.2f, -1.2f, -1.5f}, (Vec3){1.2f, -1.2f, -1.5f}, (Vec3){0.0f, 1.2f, -1.5f},
                                   blue.rgb));
        RenderScene(&scene, &renderer, 0.0);

        EXPECT_VEC4("Occlusion (near first, far second): center pixel stays near red", renderer.pixels[centerIdx], red);

        RemoveModel(&scene, 1);
        RemoveModel(&scene, 0);
        arrfree(scene.models);
        arrfree(scene.cameras);
    }

    // Order 2: Far (blue, z = -1.5) drawn BEFORE Near (red, z = 0.5)
    {
        Scene scene = {};
        AddCamera(&scene, MakeDefaultCamera());
        AddModel(&scene,
                 MakeSolidTriangle((Vec3){-1.2f, -1.2f, -1.5f}, (Vec3){1.2f, -1.2f, -1.5f}, (Vec3){0.0f, 1.2f, -1.5f},
                                   blue.rgb));
        AddModel(&scene,
                 MakeSolidTriangle((Vec3){-0.6f, -0.6f, 0.5f}, (Vec3){0.6f, -0.6f, 0.5f}, (Vec3){0.0f, 0.6f, 0.5f},
                                   red.rgb));
        RenderScene(&scene, &renderer, 0.0);

        EXPECT_VEC4("Occlusion (far first, near second): center pixel becomes near red", renderer.pixels[centerIdx],
                    red);

        RemoveModel(&scene, 1);
        RemoveModel(&scene, 0);
        arrfree(scene.models);
        arrfree(scene.cameras);
    }

    FreeZTestRenderer(&renderer);
}

static void TestZBufferIntersectingTriangles(void) {
    RenderSettings settings;
    const int W = 300, H = 300;
    Renderer renderer = MakeZTestRenderer(&settings, W, H);

    Vec4 red = (Vec4){1.0f, 0.0f, 0.0f, 1.0f};
    Vec4 blue = (Vec4){0.0f, 0.0f, 1.0f, 1.0f};

    Scene scene = {};
    AddCamera(&scene, MakeDefaultCamera());

    // Red triangle: closer on the left (z=+0.5 at x=-0.8), farther on the right (z=-0.5 at x=+0.8)
    AddModel(
        &scene,
        MakeSolidTriangle((Vec3){-0.8f, -0.5f, 0.5f}, (Vec3){0.8f, -0.5f, -0.5f}, (Vec3){0.0f, 0.8f, 0.0f}, red.rgb));
    // Blue triangle: farther on the left (z=-0.5 at x=-0.8), closer on the right (z=+0.5 at x=+0.8)
    AddModel(
        &scene,
        MakeSolidTriangle((Vec3){-0.8f, -0.5f, -0.5f}, (Vec3){0.8f, -0.5f, 0.5f}, (Vec3){0.0f, 0.8f, 0.0f}, blue.rgb));

    RenderScene(&scene, &renderer, 0.0);

    int row = H / 2 - 20;
    int leftX = W / 2 - 40;
    int rightX = W / 2 + 40;

    EXPECT_VEC4("Intersecting triangles: left side shows closer red triangle", renderer.pixels[row * W + leftX], red);
    EXPECT_VEC4("Intersecting triangles: right side shows closer blue triangle", renderer.pixels[row * W + rightX],
                blue);

    RemoveModel(&scene, 1);
    RemoveModel(&scene, 0);
    arrfree(scene.models);
    arrfree(scene.cameras);
    FreeZTestRenderer(&renderer);
}

static void TestZBufferBackfaceCulling(void) {
    RenderSettings settings;
    const int W = 200, H = 200;
    Renderer renderer = MakeZTestRenderer(&settings, W, H);
    int centerIdx = (H / 2) * W + (W / 2);

    Vec4 green = (Vec4){0.0f, 1.0f, 0.0f, 1.0f};

    Scene scene = {};
    AddCamera(&scene, MakeDefaultCamera());
    // Clockwise (back-facing) triangle facing away from camera at +Z
    AddModel(
        &scene,
        MakeSolidTriangle((Vec3){-0.5f, -0.5f, 0.0f}, (Vec3){0.0f, 0.5f, 0.0f}, (Vec3){0.5f, -0.5f, 0.0f}, green.rgb));

    settings.backfaceCulling = false;
    RenderScene(&scene, &renderer, 0.0);
    EXPECT_VEC4("Backface culling OFF: CW triangle is rendered", renderer.pixels[centerIdx], green);

    settings.backfaceCulling = true;
    RenderScene(&scene, &renderer, 0.0);
    EXPECT_VEC4("Backface culling ON: CW triangle is culled", renderer.pixels[centerIdx], settings.backgroundColor);
    EXPECT_TRUE("Backface culling ON: zBuffer untouched", isinf(renderer.zBuffer[centerIdx]));

    RemoveModel(&scene, 0);
    arrfree(scene.models);
    arrfree(scene.cameras);
    FreeZTestRenderer(&renderer);
}

static void TestZBufferNearPlaneClippingAndOrtho(void) {
    RenderSettings settings;
    const int W = 200, H = 200;
    Renderer renderer = MakeZTestRenderer(&settings, W, H);
    int centerIdx = (H / 2) * W + (W / 2);

    Vec4 yellow = (Vec4){1.0f, 1.0f, 0.0f, 1.0f};
    Vec4 cyan = (Vec4){0.0f, 1.0f, 1.0f, 1.0f};

    // Near-plane clipping: one vertex behind camera (z = 4.0 while camera at z = 3.0), two in front (z = 0.0)
    {
        Scene scene = {};
        AddCamera(&scene, MakeDefaultCamera());
        AddModel(&scene,
                 MakeSolidTriangle((Vec3){-1.0f, -1.0f, 0.0f}, (Vec3){1.0f, -1.0f, 0.0f}, (Vec3){0.0f, 1.0f, 4.0f},
                                   yellow.rgb));
        RenderScene(&scene, &renderer, 0.0);

        int yellowCount = 0;
        for (int i = 0; i < W * H; ++i) {
            if (Vec4Near(renderer.pixels[i], yellow)) {
                yellowCount++;
            }
        }
        EXPECT_TRUE("Near-plane clipping: partially visible triangle renders clipped portion", yellowCount > 0);

        RemoveModel(&scene, 0);
        arrfree(scene.models);
        arrfree(scene.cameras);
    }

    // Orthographic projection depth occlusion
    {
        Scene scene = {};
        Camera orthoCam = MakeDefaultCamera();
        orthoCam.pType = PTOrthographic;
        orthoCam.left = -2.0f;
        orthoCam.right = 2.0f;
        orthoCam.bottom = -2.0f;
        orthoCam.top = 2.0f;
        AddCamera(&scene, orthoCam);

        AddModel(&scene,
                 MakeSolidTriangle((Vec3){-0.8f, -0.8f, -1.0f}, (Vec3){0.8f, -0.8f, -1.0f}, (Vec3){0.0f, 0.8f, -1.0f},
                                   yellow.rgb));
        AddModel(&scene,
                 MakeSolidTriangle((Vec3){-0.8f, -0.8f, 1.0f}, (Vec3){0.8f, -0.8f, 1.0f}, (Vec3){0.0f, 0.8f, 1.0f},
                                   cyan.rgb));

        RenderScene(&scene, &renderer, 0.0);
        EXPECT_VEC4("Orthographic Z-buffer: closer cyan triangle occludes farther yellow triangle",
                    renderer.pixels[centerIdx], cyan);

        RemoveModel(&scene, 1);
        RemoveModel(&scene, 0);
        arrfree(scene.models);
        arrfree(scene.cameras);
    }

    FreeZTestRenderer(&renderer);
}

static void TestZBufferVisualization(void) {
    RenderSettings settings;
    const int W = 200, H = 200;
    Renderer renderer = MakeZTestRenderer(&settings, W, H);
    settings.showZBuffer = true;

    Scene scene = {};
    AddCamera(&scene, MakeDefaultCamera());
    // Left triangle closer (z = +0.5), right triangle farther (z = -1.5)
    AddModel(&scene,
             MakeSolidTriangle((Vec3){-0.9f, -0.4f, 0.5f}, (Vec3){-0.1f, -0.4f, 0.5f}, (Vec3){-0.5f, 0.4f, 0.5f},
                               (Vec3){1.0f, 0.0f, 0.0f}));
    AddModel(&scene,
             MakeSolidTriangle((Vec3){0.1f, -0.4f, -1.5f}, (Vec3){0.9f, -0.4f, -1.5f}, (Vec3){0.5f, 0.4f, -1.5f},
                               (Vec3){0.0f, 0.0f, 1.0f}));

    RenderScene(&scene, &renderer, 0.0);

    // Sample centers of left (near) and right (far) triangles
    float nearBrightness = 0.0f;
    float farBrightness = 1.0f;
    for (int x = 0; x < W / 2; ++x) {
        Vec4 p = renderer.pixels[(H / 2) * W + x];
        if (p.r > nearBrightness) {
            nearBrightness = p.r;
        }
    }
    bool foundFar = false;
    for (int x = W / 2; x < W; ++x) {
        if (isfinite(renderer.zBuffer[(H / 2) * W + x])) {
            farBrightness = renderer.pixels[(H / 2) * W + x].r;
            foundFar = true;
            break;
        }
    }

    EXPECT_TRUE("Z-Buffer visualization: found written far pixel", foundFar);
    EXPECT_TRUE("Z-Buffer visualization: closer triangle is brighter than farther triangle",
                nearBrightness > farBrightness);
    EXPECT_VEC4("Z-Buffer visualization: unwritten corner is black", renderer.pixels[0],
                ((Vec4){0.0f, 0.0f, 0.0f, 1.0f}));

    RemoveModel(&scene, 1);
    RemoveModel(&scene, 0);
    arrfree(scene.models);
    arrfree(scene.cameras);
    FreeZTestRenderer(&renderer);
}

static void TestFogEffect(void) {
    RenderSettings settings;
    const int W = 200, H = 200;
    Renderer renderer = MakeZTestRenderer(&settings, W, H);
    settings.fogColor = (Vec4){0.2f, 0.4f, 0.8f, 1.0f};
    settings.fogNear = 2.0f;
    settings.fogFar = 4.0f;

    Camera orthoCam = MakeDefaultCamera();
    orthoCam.pType = PTOrthographic;
    orthoCam.zNear = 1.0f;
    orthoCam.zFar = 5.0f;

    Camera perspCam = MakeDefaultCamera(); // zNear=0.1, zFar=100.0, PTPerspective

    // 0. NDCToWorldDepth conversion (ortho and perspective)
    EXPECT_FLOAT("NDCToWorldDepth (ortho): -1 -> zNear", NDCToWorldDepth(-1.0f, &orthoCam), 1.0f);
    EXPECT_FLOAT("NDCToWorldDepth (ortho):  0 -> midpoint", NDCToWorldDepth(0.0f, &orthoCam), 3.0f);
    EXPECT_FLOAT("NDCToWorldDepth (ortho): +1 -> zFar", NDCToWorldDepth(1.0f, &orthoCam), 5.0f);

    EXPECT_FLOAT("NDCToWorldDepth (persp): -1 -> zNear", NDCToWorldDepth(-1.0f, &perspCam), perspCam.zNear);
    EXPECT_FLOAT("NDCToWorldDepth (persp): +1 -> zFar", NDCToWorldDepth(1.0f, &perspCam), perspCam.zFar);
    {
        Mat4 vp = getCameraViewProj(&perspCam, &renderer);
        Vec3 ndcAtOrigin = ClipToNDC(M4MulV4(vp, V3toV4((Vec3){0.0f, 0.0f, 0.0f}))); // distance 3.0 from (0,0,3)
        EXPECT_FLOAT("NDCToWorldDepth (persp): origin at dist 3.0 recovers 3.0",
                     NDCToWorldDepth(ndcAtOrigin.z, &perspCam), 3.0f);
    }

    renderer.activeCamera = &orthoCam;
    Vec4 red = (Vec4){1.0f, 0.0f, 0.0f, 1.0f};

    // 1. Disabled: returns modelColor unchanged even past fogFar
    settings.enableFog = false;
    renderer.zBuffer[0] = 1.0f; // world depth 5.0 >= fogFar (4.0)
    EXPECT_VEC4("Fog: disabled returns modelColor unchanged", fog(&renderer, 0, red), red);

    // 2. Enabled: world depth <= fogNear -> modelColor (ndc -0.5 -> world depth 2.0)
    settings.enableFog = true;
    renderer.zBuffer[0] = -0.5f;
    EXPECT_VEC4("Fog: depth <= fogNear returns modelColor", fog(&renderer, 0, red), red);

    // 3. Enabled: world depth >= fogFar -> fogColor (ndc +0.5 -> world depth 4.0)
    renderer.zBuffer[0] = 0.5f;
    EXPECT_VEC4("Fog: depth >= fogFar returns fogColor", fog(&renderer, 0, red), settings.fogColor);

    // 4. Enabled: midpoint world depth (ndc 0.0 -> world depth 3.0) -> 50/50 blend
    renderer.zBuffer[0] = 0.0f;
    EXPECT_VEC4("Fog: midpoint depth blends 50/50", fog(&renderer, 0, red), ((Vec4){0.6f, 0.2f, 0.4f, 1.0f}));

    // 5. End-to-end RenderScene (perspective camera at z=3, zNear=0.1, zFar=100):
    //    near tri at z=1 (dist=2.0 == fogNear), far tri at z=-1 (dist=4.0 == fogFar)
    Scene scene = {};
    AddCamera(&scene, perspCam);

    // Left triangle closer (z = 1.0, dist = 2.0), right triangle farther (z = -1.0, dist = 4.0)
    AddModel(&scene,
             MakeSolidTriangle((Vec3){-1.0f, -0.4f, 1.0f}, (Vec3){-0.2f, -0.4f, 1.0f}, (Vec3){-0.6f, 0.4f, 1.0f},
                               (Vec3){1.0f, 0.0f, 0.0f}));
    AddModel(&scene,
             MakeSolidTriangle((Vec3){0.4f, -0.8f, -1.0f}, (Vec3){2.0f, -0.8f, -1.0f}, (Vec3){1.2f, 0.8f, -1.0f},
                               (Vec3){1.0f, 0.0f, 0.0f}));

    settings.fogNear = 2.0f;
    settings.fogFar = 4.0f;
    settings.fogColor = (Vec4){0.0f, 0.0f, 1.0f, 1.0f};
    settings.enableFog = true;
    RenderScene(&scene, &renderer, 0.0);

    // Sample a filled pixel on the left (near) and right (far) halves at y = H/2
    float nearBlue = -1.0f, farBlue = -1.0f;
    for (int x = 0; x < W / 2; ++x) {
        if (isfinite(renderer.zBuffer[(H / 2) * W + x])) {
            nearBlue = renderer.pixels[(H / 2) * W + x].b;
            break;
        }
    }
    for (int x = W / 2; x < W; ++x) {
        if (isfinite(renderer.zBuffer[(H / 2) * W + x])) {
            farBlue = renderer.pixels[(H / 2) * W + x].b;
            break;
        }
    }
    EXPECT_TRUE("Fog RenderScene (persp): found filled near and far pixels", nearBlue >= 0.0f && farBlue >= 0.0f);
    EXPECT_TRUE("Fog RenderScene (persp): farther triangle blends much more toward blue fogColor",
                farBlue > nearBlue + 0.5f);

    RemoveModel(&scene, 1);
    RemoveModel(&scene, 0);
    arrfree(scene.models);
    arrfree(scene.cameras);
    FreeZTestRenderer(&renderer);
}

int main(void) {
    SetTraceLogLevel(LOG_ERROR);
    PrintSuiteHeader("Running Z-Buffer Renderer Unit Tests");

    TestZBufferClearAndDepthWrite();
    TestZBufferOcclusionBothOrders();
    TestZBufferIntersectingTriangles();
    TestZBufferBackfaceCulling();
    TestZBufferNearPlaneClippingAndOrtho();
    TestZBufferVisualization();
    TestFogEffect();

    return TestSummary();
}
