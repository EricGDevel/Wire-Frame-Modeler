#include "../test_common.h"

#include <math.h>
#include <stdlib.h>
#include <raylib.h>

#include "renderer/renderer.h"
#include "scene/scene.h"
#include "renderer/shading.h"

static Renderer MakeShadingTestRenderer(RenderSettings *settings, int width, int height) {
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

static void FreeShadingTestRenderer(Renderer *renderer) {
    free(renderer->pixels);
    free(renderer->zBuffer);
    renderer->pixels = NULL;
    renderer->zBuffer = NULL;
}

static void ResetMaterialDiffuseOnly(Model *m, Vec3 diffuse) {
    m->material.ambientColor = (Vec3){0.0f, 0.0f, 0.0f};
    m->material.emissiveColor = (Vec3){0.0f, 0.0f, 0.0f};
    m->material.diffuseColor = diffuse;
    m->material.specularColor = (Vec3){0.0f, 0.0f, 0.0f};
    m->material.shininess = 32.0f;
}

// Curved surface facing the camera: left corner normal tilts left (-X,+Z), right corner tilts right (+X,+Z)
static Model MakeCurvedNormalTriangle(void) {
    const char *obj = "v -0.6 -0.4 0.0\n"
                      "v  0.6 -0.4 0.0\n"
                      "v  0.0  0.6 0.0\n"
                      "vn -0.7071 0.0 0.7071\n"
                      "vn  0.7071 0.0 0.7071\n"
                      "vn  0.0    0.0 1.0\n"
                      "f 1//1 2//2 3//3\n";
    Model m = LoadModelFromStr(obj);
    ResetMaterialDiffuseOnly(&m, (Vec3){1.0f, 1.0f, 1.0f});
    return m;
}

static void TestFlatVsGouraudGradient(void) {
    RenderSettings settings;
    const int W = 240, H = 240;
    Renderer renderer = MakeShadingTestRenderer(&settings, W, H);

    Scene scene = {};
    AddCamera(&scene, MakeDefaultCamera()); // Position (0,0,3), target (0,0,0)

    // Parallel light from (+X, +Z) so left normal (-X,+Z) gets 0, center (+Z) gets ~0.71, right (+X,+Z) gets 1.0
    LightSource light = MakeDefaultLight(LIGHT_PARALLEL);
    light.direction = (Vec3){-0.7071f, 0.0f, -0.7071f};
    light.color = (Vec4){1.0f, 1.0f, 1.0f, 1.0f};
    light.intensity = 1.0f;
    AddLight(&scene, light);

    AddModel(&scene, MakeCurvedNormalTriangle());

    // Sample three horizontal points inside the lower-middle of the triangle (base at y = H/2 - 24, tip at H/2 + 24)
    int sampleY = H / 2 - 10;
    int leftX = W / 2 - 15;
    int midX = W / 2;
    int rightX = W / 2 + 15;

    // 1. Flat shading: uniform color across left, mid, right
    scene.models[0].shadingMode = SHADING_FLAT;
    RenderScene(&scene, &renderer, 0.0);
    Vec4 flatLeft = renderer.pixels[sampleY * W + leftX];
    Vec4 flatRight = renderer.pixels[sampleY * W + rightX];
    EXPECT_VEC4("Flat: left and right pixels have identical color", flatLeft, flatRight);

    // 2. Gouraud shading: right corner faces light (+X), left corner faces away (-X) -> smooth gradient
    scene.models[0].shadingMode = SHADING_GOURAUD;
    RenderScene(&scene, &renderer, 0.0);
    Vec4 gLeft = renderer.pixels[sampleY * W + leftX];
    Vec4 gMid = renderer.pixels[sampleY * W + midX];
    Vec4 gRight = renderer.pixels[sampleY * W + rightX];
    EXPECT_TRUE("Gouraud: right side is brighter than left side", gRight.r > gLeft.r + 0.1f);
    EXPECT_TRUE("Gouraud: middle brightness lies strictly between left and right",
                gMid.r > gLeft.r + 0.05f && gMid.r < gRight.r - 0.05f);

    // 3. Phong shading: also produces smooth gradient across curved normals
    scene.models[0].shadingMode = SHADING_PHONG;
    RenderScene(&scene, &renderer, 0.0);
    Vec4 pLeft = renderer.pixels[sampleY * W + leftX];
    Vec4 pMid = renderer.pixels[sampleY * W + midX];
    Vec4 pRight = renderer.pixels[sampleY * W + rightX];
    EXPECT_TRUE("Phong: right side is brighter than left side", pRight.r > pLeft.r + 0.1f);
    EXPECT_TRUE("Phong: middle brightness lies strictly between left and right",
                pMid.r > pLeft.r + 0.05f && pMid.r < pRight.r - 0.05f);

    RemoveModel(&scene, 0);
    arrfree(scene.models);
    arrfree(scene.cameras);
    arrfree(scene.lights);
    FreeShadingTestRenderer(&renderer);
}

static void TestPhongCapturesInteriorSpecularHighlight(void) {
    RenderSettings settings;
    const int W = 240, H = 240;
    Renderer renderer = MakeShadingTestRenderer(&settings, W, H);

    Scene scene = {};
    AddCamera(&scene, MakeDefaultCamera()); // Position (0,0,3), target (0,0,0)

    // Point light close to the center (0, 0, 0.4) -> sharp specular highlight right at (0,0,0), missed by distant corners
    LightSource pt = MakeDefaultLight(LIGHT_POINT);
    pt.position = (Vec3){0.0f, 0.0f, 0.4f};
    pt.color = (Vec4){1.0f, 1.0f, 1.0f, 1.0f};
    pt.intensity = 1.0f;
    AddLight(&scene, pt);

    const char *obj = "v -0.8 -0.6 0.0\n"
                      "v  0.8 -0.6 0.0\n"
                      "v  0.0  0.8 0.0\n"
                      "vn 0.0 0.0 1.0\n"
                      "f 1//1 2//1 3//1\n";
    Model m = LoadModelFromStr(obj);
    m.material.ambientColor = (Vec3){0.0f, 0.0f, 0.0f};
    m.material.emissiveColor = (Vec3){0.0f, 0.0f, 0.0f};
    m.material.diffuseColor = (Vec3){0.0f, 0.0f, 0.0f};
    m.material.specularColor = (Vec3){1.0f, 1.0f, 1.0f};
    m.material.shininess = 64.0f;
    AddModel(&scene, m);

    int centerIdx = (H / 2) * W + (W / 2);

    scene.models[0].shadingMode = SHADING_GOURAUD;
    RenderScene(&scene, &renderer, 0.0);
    float gouraudCenter = renderer.pixels[centerIdx].r;

    scene.models[0].shadingMode = SHADING_PHONG;
    RenderScene(&scene, &renderer, 0.0);
    float phongCenter = renderer.pixels[centerIdx].r;

    EXPECT_TRUE("Phong: captures bright specular highlight at triangle center (> 0.8)", phongCenter > 0.8f);
    EXPECT_TRUE("Phong vs Gouraud: Phong center specular is much brighter than Gouraud",
                phongCenter > gouraudCenter + 0.5f);

    RemoveModel(&scene, 0);
    arrfree(scene.models);
    arrfree(scene.cameras);
    arrfree(scene.lights);
    FreeShadingTestRenderer(&renderer);
}

static void TestFallbackToFaceNormalWithoutVN(void) {
    RenderSettings settings;
    const int W = 200, H = 200;
    Renderer renderer = MakeShadingTestRenderer(&settings, W, H);

    Scene scene = {};
    AddCamera(&scene, MakeDefaultCamera());

    // Parallel light straight along -Z (lightDir = +Z, matches face normal (0,0,1))
    LightSource light = MakeDefaultLight(LIGHT_PARALLEL);
    light.direction = (Vec3){0.0f, 0.0f, -1.0f};
    light.color = (Vec4){1.0f, 1.0f, 1.0f, 1.0f};
    light.intensity = 1.0f;
    AddLight(&scene, light);

    // No vn entries in OBJ -> must fall back to face normal
    const char *obj = "v -0.5 -0.5 0.0\n"
                      "v  0.5 -0.5 0.0\n"
                      "v  0.0  0.5 0.0\n"
                      "f 1 2 3\n";
    Model m = LoadModelFromStr(obj);
    ResetMaterialDiffuseOnly(&m, (Vec3){0.2f, 0.6f, 0.8f});
    AddModel(&scene, m);

    int centerIdx = (H / 2) * W + (W / 2);

    scene.models[0].shadingMode = SHADING_FLAT;
    RenderScene(&scene, &renderer, 0.0);
    Vec4 flatCol = renderer.pixels[centerIdx];

    scene.models[0].shadingMode = SHADING_GOURAUD;
    RenderScene(&scene, &renderer, 0.0);
    Vec4 gouraudCol = renderer.pixels[centerIdx];

    scene.models[0].shadingMode = SHADING_PHONG;
    RenderScene(&scene, &renderer, 0.0);
    Vec4 phongCol = renderer.pixels[centerIdx];

    EXPECT_VEC4("No-vn fallback: Flat produces expected lit diffuse color", flatCol, ((Vec4){0.2f, 0.6f, 0.8f, 1.0f}));
    EXPECT_VEC4("No-vn fallback: Gouraud matches Flat using face normal", gouraudCol, flatCol);
    EXPECT_VEC4("No-vn fallback: Phong matches Flat using face normal", phongCol, flatCol);

    RemoveModel(&scene, 0);
    arrfree(scene.models);
    arrfree(scene.cameras);
    arrfree(scene.lights);
    FreeShadingTestRenderer(&renderer);
}

int main(void) {
    SetTraceLogLevel(LOG_ERROR);
    PrintSuiteHeader("Running Flat, Gouraud & Phong Shading Unit Tests");

    TestFlatVsGouraudGradient();
    TestPhongCapturesInteriorSpecularHighlight();
    TestFallbackToFaceNormalWithoutVN();

    return TestSummary();
}
