#include "../test_common.h"

#include <stdlib.h>
#include <raylib.h>

#include "renderer/renderer.h"
#include "scene/scene.h"
#include "scene/primitives.h"
#include "renderer/wireframe.h"

// Internal renderer functions with external linkage in renderer.c
void plotPixel(Renderer *renderer, const int x, const int y, const Vec4 color);
void bresenham(Renderer *renderer, const Vec2i p1, const Vec2i p2, const Vec4 color);

static Model MakeTestTriangle(float xOffset, float zOffset) {
    char obj[256];
    snprintf(obj, sizeof(obj),
             "v %.2f -0.50 %.2f\n"
             "v %.2f -0.50 %.2f\n"
             "v %.2f  0.50 %.2f\n"
             "f 1 2 3\n",
             xOffset - 0.5f, zOffset, xOffset + 0.5f, zOffset, xOffset, zOffset);
    return LoadModelFromStr(obj);
}

static int CountPixelsWithColor(const Renderer *renderer, Vec4 color) {
    int count = 0;
    int total = renderer->settings->width * renderer->settings->height;
    for (int i = 0; i < total; ++i) {
        if (Vec4Near(renderer->pixels[i], color)) {
            count++;
        }
    }
    return count;
}

static int MeasureColorWidthSpan(const Renderer *renderer, Vec4 color) {
    int w = renderer->settings->width;
    int h = renderer->settings->height;
    int minX = w;
    int maxX = -1;
    for (int y = 0; y < h; ++y) {
        for (int x = 0; x < w; ++x) {
            if (Vec4Near(renderer->pixels[y * w + x], color)) {
                if (x < minX) {
                    minX = x;
                }
                if (x > maxX) {
                    maxX = x;
                }
            }
        }
    }
    return (maxX >= minX) ? (maxX - minX) : 0;
}

static Renderer MakeTestRenderer(RenderSettings *settings, int width, int height) {
    *settings = MakeDefaultRenderSettings();
    settings->width = width;
    settings->height = height;
    settings->showStats = false; // Avoid Raylib DrawText without an initialized window
    settings->showProblem = false; // Avoid Raylib DrawCircleLines without an initialized window
    settings->showBackdropGrid = false; // Keep solid backgroundColor for exact pixel counting
    settings->showWireframe = true; // This suite tests wireframe pipeline behavior

    Renderer renderer = {};
    renderer.settings = settings;
    renderer.pixels = (Vec4 *)calloc((size_t)(width * height), sizeof(Vec4));
    return renderer;
}

static void TestPlotPixelAndBresenhamColor(void) {
    RenderSettings settings;
    Renderer renderer = MakeTestRenderer(&settings, 32, 32);

    Vec4 bg = (Vec4){0.0f, 0.0f, 0.0f, 1.0f};
    Vec4 red = (Vec4){1.0f, 0.0f, 0.0f, 1.0f};
    Vec4 green = (Vec4){0.0f, 1.0f, 0.0f, 1.0f};

    for (int i = 0; i < 32 * 32; ++i) {
        renderer.pixels[i] = bg;
    }

    // Valid plotPixel writes exact color
    plotPixel(&renderer, 5, 7, red);
    EXPECT_VEC4("plotPixel writes exact color at (5,7)", renderer.pixels[7 * 32 + 5], red);
    EXPECT_VEC4("plotPixel leaves neighbor (6,7) untouched", renderer.pixels[7 * 32 + 6], bg);

    // Out-of-bounds plotPixel is safely ignored
    plotPixel(&renderer, -1, 0, red);
    plotPixel(&renderer, 0, -1, red);
    plotPixel(&renderer, 32, 5, red);
    plotPixel(&renderer, 5, 32, red);
    EXPECT_INT("plotPixel out-of-bounds does not write extra pixels", CountPixelsWithColor(&renderer, red), 1);

    // Bresenham low-slope (horizontal) and high-slope (vertical) use passed color
    bresenham(&renderer, (Vec2i){2, 10}, (Vec2i){12, 10}, green);
    EXPECT_VEC4("bresenham low-slope draws start pixel", renderer.pixels[10 * 32 + 2], green);
    EXPECT_VEC4("bresenham low-slope draws mid pixel", renderer.pixels[10 * 32 + 7], green);
    EXPECT_VEC4("bresenham low-slope leaves adjacent row untouched", renderer.pixels[11 * 32 + 7], bg);

    bresenham(&renderer, (Vec2i){20, 4}, (Vec2i){20, 14}, red);
    EXPECT_VEC4("bresenham high-slope draws start pixel", renderer.pixels[4 * 32 + 20], red);
    EXPECT_VEC4("bresenham high-slope draws mid pixel", renderer.pixels[9 * 32 + 20], red);
    EXPECT_VEC4("bresenham high-slope leaves adjacent col untouched", renderer.pixels[9 * 32 + 21], bg);

    free(renderer.pixels);
}

static void TestBackgroundAndWireframeColors(void) {
    RenderSettings settings;
    const int W = 600, H = 600;
    Renderer renderer = MakeTestRenderer(&settings, W, H);
    settings.backgroundColor = (Vec4){0.05f, 0.05f, 0.05f, 1.0f};
    settings.wireframeColor = (Vec4){0.0f, 0.0f, 1.0f, 1.0f};
    settings.activeModelColor = (Vec4){0.0f, 1.0f, 0.0f, 1.0f};

    Scene scene = {};
    AddCamera(&scene, MakeDefaultCamera());
    AddModel(&scene, MakeTestTriangle(-1.0f, 0.0f));
    AddModel(&scene, MakeTestTriangle(1.0f, 0.0f));
    scene.activeModelIndex = 0;

    // Active model uses activeModelColor, non-active uses wireframeColor
    RenderScene(&scene, &renderer, 0.0);
    int activePixels = CountPixelsWithColor(&renderer, settings.activeModelColor);
    int inactivePixels = CountPixelsWithColor(&renderer, settings.wireframeColor);
    int bgPixels = CountPixelsWithColor(&renderer, settings.backgroundColor);
    EXPECT_TRUE("RenderScene draws active model with activeModelColor", activePixels > 0);
    EXPECT_TRUE("RenderScene draws non-active model with wireframeColor", inactivePixels > 0);
    EXPECT_INT("All pixels accounted for (bg + active + inactive == width*height)",
               bgPixels + activePixels + inactivePixels, W * H);

    // Turning off showWireframe leaves only backgroundColor
    settings.showWireframe = false;
    RenderScene(&scene, &renderer, 0.0);
    EXPECT_INT("showWireframe=false draws 0 active pixels", CountPixelsWithColor(&renderer, settings.activeModelColor),
               0);
    EXPECT_INT("showWireframe=false draws 0 wireframe pixels", CountPixelsWithColor(&renderer, settings.wireframeColor),
               0);
    EXPECT_INT("showWireframe=false fills entire buffer with backgroundColor",
               CountPixelsWithColor(&renderer, settings.backgroundColor), W * H);

    // Hiding active model suppresses only that model
    settings.showWireframe = true;
    scene.models[0].hidden = true;
    RenderScene(&scene, &renderer, 0.0);
    EXPECT_INT("hidden active model draws 0 activeModelColor pixels",
               CountPixelsWithColor(&renderer, settings.activeModelColor), 0);
    EXPECT_TRUE("visible non-active model still draws wireframeColor pixels",
                CountPixelsWithColor(&renderer, settings.wireframeColor) > 0);

    RemoveModel(&scene, 1);
    RemoveModel(&scene, 0);
    arrfree(scene.models);
    arrfree(scene.cameras);
    free(renderer.pixels);
}

static void TestPerspectiveDepthForeshortening(void) {
    RenderSettings settings;
    Renderer renderer = MakeTestRenderer(&settings, 200, 200);

    Scene scene = {};
    AddCamera(&scene, MakeDefaultCamera());
    AddModel(&scene, MakeTestTriangle(0.0f, 0.0f));
    scene.activeModelIndex = 0;

    // Camera closer (z = 2.0) vs farther (z = 6.0)
    scene.cameras[0].Position = (Vec3){0.0f, 0.0f, 2.0f};
    RenderScene(&scene, &renderer, 0.0);
    int nearSpan = MeasureColorWidthSpan(&renderer, settings.activeModelColor);

    scene.cameras[0].Position = (Vec3){0.0f, 0.0f, 6.0f};
    RenderScene(&scene, &renderer, 0.0);
    int farSpan = MeasureColorWidthSpan(&renderer, settings.activeModelColor);

    EXPECT_TRUE("Perspective: triangle visible at z=2", nearSpan > 0);
    EXPECT_TRUE("Perspective: triangle visible at z=6", farSpan > 0);
    EXPECT_TRUE("Perspective: closer camera produces wider projected triangle than farther camera", nearSpan > farSpan);

    RemoveModel(&scene, 0);
    arrfree(scene.models);
    arrfree(scene.cameras);
    free(renderer.pixels);
}

static void TestFrustumZCulling(void) {
    RenderSettings settings;
    Renderer renderer = MakeTestRenderer(&settings, 120, 120);

    Scene scene = {};
    AddCamera(&scene, MakeDefaultCamera()); // Position (0,0,3), target (0,0,0), zNear=0.1, zFar=100
    AddModel(&scene, MakeTestTriangle(0.0f, 0.0f));
    scene.activeModelIndex = 0;

    // Inside frustum (distance 3 in [0.1, 100])
    RenderScene(&scene, &renderer, 0.0);
    EXPECT_TRUE("Frustum culling: triangle inside [zNear, zFar] is drawn",
                CountPixelsWithColor(&renderer, settings.activeModelColor) > 0);

    // Closer than zNear (distance 3 < zNear 5.0)
    scene.cameras[0].zNear = 5.0f;
    scene.cameras[0].zFar = 100.0f;
    RenderScene(&scene, &renderer, 0.0);
    EXPECT_INT("Frustum culling: triangle closer than zNear is culled",
               CountPixelsWithColor(&renderer, settings.activeModelColor), 0);

    // Farther than zFar (distance 3 > zFar 2.0)
    scene.cameras[0].zNear = 0.1f;
    scene.cameras[0].zFar = 2.0f;
    RenderScene(&scene, &renderer, 0.0);
    EXPECT_INT("Frustum culling: triangle farther than zFar is culled",
               CountPixelsWithColor(&renderer, settings.activeModelColor), 0);

    // Behind camera (model at z=5 while camera is at z=3 looking toward -Z -> w < 0)
    scene.cameras[0].zNear = 0.1f;
    scene.cameras[0].zFar = 100.0f;
    scene.models[0].position = (Vec3){0.0f, 0.0f, 5.0f};
    scene.models[0].modelTransform = CalcModelTransform(&scene.models[0]);
    RenderScene(&scene, &renderer, 0.0);
    EXPECT_INT("Frustum culling: triangle behind camera (w < 0) is culled",
               CountPixelsWithColor(&renderer, settings.activeModelColor), 0);

    RemoveModel(&scene, 0);
    arrfree(scene.models);
    arrfree(scene.cameras);
    free(renderer.pixels);
}

static bool HasColorNearPoint(const Renderer *r, Vec2i p, Vec4 expected, int radius) {
    for (int dy = -radius; dy <= radius; ++dy) {
        for (int dx = -radius; dx <= radius; ++dx) {
            int x = p.x + dx;
            int y = p.y + dy;
            if (x >= 0 && x < r->settings->width && y >= 0 && y < r->settings->height) {
                if (Vec4Near(r->pixels[y * r->settings->width + x], expected)) {
                    return true;
                }
            }
        }
    }
    return false;
}

static void TestBoundingBox(void) {
    RenderSettings settings;
    Renderer renderer = MakeTestRenderer(&settings, 240, 240);
    settings.showWireframe = false;
    settings.showSolid = false;
    settings.showBoundingBox = false;

    Scene scene = {};
    AddCamera(&scene, MakeDefaultCamera()); // Position (0,0,3), target (0,0,0)
    Model box = MakeTestTriangle(0.0f, 0.0f);
    box.minBound = (Vec3){-0.2f, -0.2f, -0.2f};
    box.maxBound = (Vec3){0.2f, 0.2f, 0.2f};
    AddModel(&scene, box);
    scene.activeModelIndex = 0;

    // 1. Toggle OFF: no bounding box pixels drawn
    RenderScene(&scene, &renderer, 0.0);
    EXPECT_INT("BoundingBox: toggle OFF draws 0 pixels", CountPixelsWithColor(&renderer, settings.boundingBoxColor), 0);

    // 2. Global toggle ON (with showWireframe=false): draws cube edges
    settings.showBoundingBox = true;
    RenderScene(&scene, &renderer, 0.0);
    int bboxPixels = CountPixelsWithColor(&renderer, settings.boundingBoxColor);
    EXPECT_TRUE("BoundingBox: global toggle ON draws pixels even with wireframe OFF", bboxPixels > 0);

    Mat4 mvp = getModelTransform(renderer.viewProj, &scene.models[0]);
    Vec2i centerPx = V4toScreen(M4MulV4(mvp, V3toV4((Vec3){0.0f, 0.0f, 0.2f})), &renderer);
    EXPECT_TRUE("BoundingBox: center of front face is empty (no face diagonals)",
                !Vec4Near(renderer.pixels[centerPx.y * settings.width + centerPx.x], settings.boundingBoxColor));

    // Check front-face and back-face edge midpoints
    Vec3 edgeMidpoints[8] = {
        {0.0f, 0.2f, 0.2f}, // front top
        {0.0f, -0.2f, 0.2f}, // front bottom
        {-0.2f, 0.0f, 0.2f}, // front left
        {0.2f, 0.0f, 0.2f}, // front right
        {0.0f, 0.2f, -0.2f}, // back top
        {0.0f, -0.2f, -0.2f}, // back bottom
        {-0.2f, 0.0f, -0.2f}, // back left
        {0.2f, 0.0f, -0.2f}, // back right
    };
    int hitEdges = 0;
    for (int i = 0; i < 8; ++i) {
        Vec2i mp = V4toScreen(M4MulV4(mvp, V3toV4(edgeMidpoints[i])), &renderer);
        if (HasColorNearPoint(&renderer, mp, settings.boundingBoxColor, 1)) {
            hitEdges++;
        }
    }
    EXPECT_INT("BoundingBox: all 8 front/back cube edge midpoints are drawn", hitEdges, 8);

    // 3. Per-model toggle ON with global toggle OFF
    settings.showBoundingBox = false;
    scene.models[0].showBoundingBox = true;
    RenderScene(&scene, &renderer, 0.0);
    EXPECT_TRUE("BoundingBox: per-model toggle ON draws pixels",
                CountPixelsWithColor(&renderer, settings.boundingBoxColor) > 0);

    // 4. Hidden model draws 0 bounding box pixels even with global toggle ON
    settings.showBoundingBox = true;
    scene.models[0].hidden = true;
    RenderScene(&scene, &renderer, 0.0);
    EXPECT_INT("BoundingBox: hidden model draws 0 pixels", CountPixelsWithColor(&renderer, settings.boundingBoxColor),
               0);

    RemoveModel(&scene, 0);
    arrfree(scene.models);
    arrfree(scene.cameras);
    free(renderer.pixels);
}

static void TestClipToNDCAndDrawNDCLine(void) {
    RenderSettings settings;
    Renderer renderer = MakeTestRenderer(&settings, 200, 200);
    Vec4 bg = (Vec4){0.0f, 0.0f, 0.0f, 1.0f};
    Vec4 white = (Vec4){1.0f, 1.0f, 1.0f, 1.0f};
    for (int i = 0; i < 200 * 200; ++i) {
        renderer.pixels[i] = bg;
    }

    Vec4 clipPt = (Vec4){0.5f, -0.25f, 0.75f, 2.0f};
    Vec3 ndc = ClipToNDC(clipPt);
    EXPECT_VEC3("ClipToNDC divides xyz by w", ndc, ((Vec3){0.25f, -0.125f, 0.375f}));
    EXPECT_VEC3("NDCToScreen(ClipToNDC(v)) matches ClipToScreen(v)", NDCToScreen(ndc, &renderer),
                ClipToScreen(clipPt, &renderer));

    // NDCToScreen respects scaleWithWindow and pixelsPerUnit
    settings.scaleWithWindow = true;
    EXPECT_VEC3("NDCToScreen (scaleWithWindow=true) uses min(w,h)/2",
                NDCToScreen((Vec3){1.0f, -0.5f, 0.25f}, &renderer), ((Vec3){200.0f, 50.0f, 0.25f}));
    settings.scaleWithWindow = false;
    settings.pixelsPerUnit = 40.0f;
    EXPECT_VEC3("NDCToScreen (scaleWithWindow=false) uses pixelsPerUnit",
                NDCToScreen((Vec3){1.0f, -0.5f, 0.25f}, &renderer), ((Vec3){140.0f, 80.0f, 0.25f}));
    settings.scaleWithWindow = true;

    // DrawNDCLine draws directly from post-w-divide NDC coordinates
    DrawNDCLine(&renderer, (Vec3){-0.1f, 0.0f, 0.0f}, (Vec3){0.1f, 0.0f, 0.0f}, white);
    EXPECT_TRUE("DrawNDCLine draws pixels from NDC endpoints", CountPixelsWithColor(&renderer, white) > 0);

    free(renderer.pixels);
}

static void TestLiangBarskyClipper(void) {
    // 1. Fully inside [-w, w]^3
    Vec4 out[2];
    Vec4 aIn = (Vec4){0.5f, -0.5f, 0.0f, 2.0f};
    Vec4 bIn = (Vec4){-0.5f, 0.5f, 1.0f, 2.0f};
    EXPECT_TRUE("Liang-Barsky accepts segment fully inside [-w, w]^3", liangBarskyClipper(aIn, bIn, out));
    EXPECT_VEC4("Liang-Barsky preserves start inside", out[0], aIn);
    EXPECT_VEC4("Liang-Barsky preserves end inside", out[1], bIn);

    // 2. Partially outside X right plane (x <= w)
    Vec4 aPart = (Vec4){0.0f, 0.0f, 0.0f, 2.0f};
    Vec4 bPart = (Vec4){4.0f, 0.0f, 0.0f, 2.0f};
    EXPECT_TRUE("Liang-Barsky clips segment crossing x = w", liangBarskyClipper(aPart, bPart, out));
    EXPECT_VEC4("Liang-Barsky clipped start unchanged", out[0], aPart);
    EXPECT_VEC4("Liang-Barsky clipped end clamped to x = w", out[1], ((Vec4){2.0f, 0.0f, 0.0f, 2.0f}));

    // 3. Completely outside
    Vec4 aOut = (Vec4){3.0f, 0.0f, 0.0f, 2.0f};
    Vec4 bOut = (Vec4){5.0f, 0.0f, 0.0f, 2.0f};
    EXPECT_TRUE("Liang-Barsky rejects segment outside [-w, w]^3", !liangBarskyClipper(aOut, bOut, out));

    // 4. Crossing behind camera (w < 0 to w > 0) clips cleanly at near plane z = -w with positive w
    Vec4 behind = (Vec4){0.0f, 0.0f, -2.0f, -1.0f}; // z + w = -3 < 0
    Vec4 front = (Vec4){0.0f, 0.0f, 0.0f, 2.0f}; // z + w = +2 > 0
    EXPECT_TRUE("Liang-Barsky clips segment crossing w <= 0", liangBarskyClipper(behind, front, out));
    EXPECT_TRUE("Liang-Barsky clipped endpoints have positive w", out[0].w > 0.0f && out[1].w > 0.0f);
    EXPECT_FLOAT("Liang-Barsky clipped start lies on near plane (z/w == -1)", out[0].z / out[0].w, -1.0f);

    // 5. enableLineClipping toggle in DrawClipLine
    RenderSettings settings;
    Renderer renderer = MakeTestRenderer(&settings, 200, 200);
    Vec4 bg = (Vec4){0.0f, 0.0f, 0.0f, 1.0f};
    Vec4 green = (Vec4){0.0f, 1.0f, 0.0f, 1.0f};

    for (int i = 0; i < 200 * 200; ++i) {
        renderer.pixels[i] = bg;
    }
    settings.enableLineClipping = false;
    DrawClipLine(&renderer, (Vec4){0.0f, 0.0f, 0.0f, 1.0f}, (Vec4){0.0f, 0.0f, 2.0f, 1.0f}, green);
    EXPECT_INT("enableLineClipping=false rejects partially outside edge", CountPixelsWithColor(&renderer, green), 0);

    settings.enableLineClipping = true;
    DrawClipLine(&renderer, (Vec4){0.0f, 0.0f, 0.0f, 1.0f}, (Vec4){0.0f, 0.0f, 2.0f, 1.0f}, green);
    EXPECT_TRUE("enableLineClipping=true clips and draws partially outside edge",
                CountPixelsWithColor(&renderer, green) > 0);

    free(renderer.pixels);
}

static void TestFaceNormalsDrawing(void) {
    RenderSettings settings;
    Renderer renderer = MakeTestRenderer(&settings, 240, 240);
    settings.showWireframe = false;
    settings.showSolid = false;
    settings.showBoundingBox = false;
    settings.normalLength = 0.25f;

    Scene scene = {};
    AddCamera(&scene, MakeDefaultCamera()); // Position (0,0,3), target (0,0,0)

    // Tilted triangle in XZ plane so its +Y normal projects vertically across the screen (not head-on!)
    Model tri = {};
    arrput(tri.vertices, ((Vec3){-0.2f, 0.0f, 0.2f}));
    arrput(tri.vertices, ((Vec3){0.2f, 0.0f, 0.2f}));
    arrput(tri.vertices, ((Vec3){0.0f, 0.0f, -0.2f}));
    tri.vertexCount = 3;
    TriangleFace f = {.a = {1, 0, 0}, .b = {2, 0, 0}, .c = {3, 0, 0}};
    arrput(tri.faces, f);
    tri.faceCount = 1;
    tri.scale = (Vec3){1.0f, 1.0f, 1.0f};
    tri.modelTransform = CalcModelTransform(&tri);
    AddModel(&scene, tri);
    scene.activeModelIndex = 0;

    // 1. Toggle OFF: 0 face-normal pixels
    scene.models[0].showFaceNormals = false;
    RenderScene(&scene, &renderer, 0.0);
    EXPECT_INT("FaceNormals: toggle OFF draws 0 pixels", CountPixelsWithColor(&renderer, settings.faceNormalColor), 0);

    // 2. Toggle ON: draws normal line from face center along +Y
    scene.models[0].showFaceNormals = true;
    RenderScene(&scene, &renderer, 0.0);
    int shortCount = CountPixelsWithColor(&renderer, settings.faceNormalColor);
    EXPECT_TRUE("FaceNormals: toggle ON draws pixels even with wireframe OFF", shortCount > 0);

    Vec3 center = CalcFaceCenter(tri.vertices[0], tri.vertices[1], tri.vertices[2]);
    Vec3 normal = CalcFaceNormal(tri.vertices[0], tri.vertices[1], tri.vertices[2]);
    Vec3 midPoint = V3Add(center, V3MulS(normal, settings.normalLength * 0.5f));
    Vec2i midPx = V4toScreen(M4MulV4(renderer.viewProj, V3toV4(midPoint)), &renderer);
    EXPECT_TRUE("FaceNormals: midpoint of drawn normal ray is colored",
                HasColorNearPoint(&renderer, midPx, settings.faceNormalColor, 1));

    // 3. Longer normalLength draws more pixels
    settings.normalLength = 0.6f;
    RenderScene(&scene, &renderer, 0.0);
    int longCount = CountPixelsWithColor(&renderer, settings.faceNormalColor);
    EXPECT_TRUE("FaceNormals: larger normalLength draws longer line", longCount > shortCount);

    // 4. Hidden model draws 0 face-normal pixels
    scene.models[0].hidden = true;
    RenderScene(&scene, &renderer, 0.0);
    EXPECT_INT("FaceNormals: hidden model draws 0 pixels", CountPixelsWithColor(&renderer, settings.faceNormalColor),
               0);

    RemoveModel(&scene, 0);
    arrfree(scene.models);
    arrfree(scene.cameras);
    free(renderer.pixels);
}

static void TestVertexNormalsDrawing(void) {
    RenderSettings settings;
    Renderer renderer = MakeTestRenderer(&settings, 240, 240);
    settings.showWireframe = false;
    settings.showSolid = false;
    settings.showBoundingBox = false;
    settings.normalLength = 0.25f;

    Scene scene = {};
    AddCamera(&scene, MakeDefaultCamera()); // Position (0,0,3), target (0,0,0)

    const char *obj = "v -0.2 -0.2 0.0\n"
                      "v  0.2 -0.2 0.0\n"
                      "v  0.0  0.2 0.0\n"
                      "vn -1.0 0.0 0.0\n"
                      "vn  1.0 0.0 0.0\n"
                      "vn  0.0 1.0 0.0\n"
                      "f 1//1 2//2 3//3\n";
    Model tri = LoadModelFromStr(obj);
    AddModel(&scene, tri);
    scene.activeModelIndex = 0;

    // 1. Toggle OFF: 0 vertex-normal pixels
    scene.models[0].showVertexNormals = false;
    RenderScene(&scene, &renderer, 0.0);
    EXPECT_INT("VertexNormals: toggle OFF draws 0 pixels", CountPixelsWithColor(&renderer, settings.vertexNormalColor),
               0);

    // 2. Toggle ON: draws all 3 corner normal rays even with wireframe OFF
    scene.models[0].showVertexNormals = true;
    RenderScene(&scene, &renderer, 0.0);
    int shortCount = CountPixelsWithColor(&renderer, settings.vertexNormalColor);
    EXPECT_TRUE("VertexNormals: toggle ON draws pixels even with wireframe OFF", shortCount > 0);

    int hitNormals = 0;
    for (int i = 0; i < 3; ++i) {
        Vec3 midPoint = V3Add(tri.vertices[i], V3MulS(tri.normals[i], settings.normalLength * 0.5f));
        Vec2i midPx = V4toScreen(M4MulV4(renderer.viewProj, V3toV4(midPoint)), &renderer);
        if (HasColorNearPoint(&renderer, midPx, settings.vertexNormalColor, 1)) {
            hitNormals++;
        }
    }
    EXPECT_INT("VertexNormals: all 3 vertex normal ray midpoints are colored", hitNormals, 3);

    // 3. Longer normalLength draws more pixels
    settings.normalLength = 0.6f;
    RenderScene(&scene, &renderer, 0.0);
    int longCount = CountPixelsWithColor(&renderer, settings.vertexNormalColor);
    EXPECT_TRUE("VertexNormals: larger normalLength draws longer lines", longCount > shortCount);

    // 4. Hidden model draws 0 vertex-normal pixels
    scene.models[0].hidden = true;
    RenderScene(&scene, &renderer, 0.0);
    EXPECT_INT("VertexNormals: hidden model draws 0 pixels",
               CountPixelsWithColor(&renderer, settings.vertexNormalColor), 0);

    // 5. Model without vn falls back to drawing the face normal at each vertex
    RemoveModel(&scene, 0);
    Model noVn = LoadModelFromStr("v -0.2 0.0 0.2\nv 0.2 0.0 0.2\nv 0.0 0.0 -0.2\nf 1 2 3\n");
    noVn.showVertexNormals = true;
    AddModel(&scene, noVn);
    RenderScene(&scene, &renderer, 0.0);
    EXPECT_TRUE("VertexNormals: model without vn falls back to drawing face normals",
                CountPixelsWithColor(&renderer, settings.vertexNormalColor) > 0);

    RemoveModel(&scene, 0);
    arrfree(scene.models);
    arrfree(scene.cameras);
    free(renderer.pixels);
}

static void TestBackdropGridAndRenderBounds(void) {
    RenderSettings defaults = MakeDefaultRenderSettings();
    EXPECT_TRUE("MakeDefaultRenderSettings: showBackdropGrid defaults to true", defaults.showBackdropGrid);
    EXPECT_TRUE("MakeDefaultRenderSettings: showRenderBounds defaults to false", !defaults.showRenderBounds);

    RenderSettings settings;
    Renderer renderer = MakeTestRenderer(&settings, 128, 96);
    settings.showWireframe = false;
    settings.showCameras = false;
    settings.showBackdropGrid = true;
    settings.showRenderBounds = false;

    Scene scene = {};
    AddCamera(&scene, MakeDefaultCamera());

    RenderScene(&scene, &renderer, 0.0);
    int nonBgGrid = (128 * 96) - CountPixelsWithColor(&renderer, settings.backgroundColor);
    EXPECT_TRUE("BackdropGrid: draws subtle grid pixels over background", nonBgGrid > 0 && nonBgGrid < 128 * 96);

    settings.showBackdropGrid = false;
    settings.showRenderBounds = true;
    RenderScene(&scene, &renderer, 0.0);
    int boundsPixels = CountPixelsWithColor(&renderer, settings.boundingBoxColor);
    EXPECT_TRUE("RenderBounds: draws dashed NDC boundary frame", boundsPixels > 20);

    arrfree(scene.cameras);
    free(renderer.pixels);
}

int main(void) {
    SetTraceLogLevel(LOG_ERROR);
    PrintSuiteHeader("Running Renderer, Color & Frustum Culling Unit Tests");

    TestPlotPixelAndBresenhamColor();
    TestBackgroundAndWireframeColors();
    TestPerspectiveDepthForeshortening();
    TestFrustumZCulling();
    TestBoundingBox();
    TestClipToNDCAndDrawNDCLine();
    TestLiangBarskyClipper();
    TestFaceNormalsDrawing();
    TestVertexNormalsDrawing();
    TestBackdropGridAndRenderBounds();

    return TestSummary();
}
