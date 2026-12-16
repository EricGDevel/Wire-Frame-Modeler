#include "renderer.h"

#include <raylib.h>

#include "stb_ds.h" // For dynamic arrays

#define CAMPLUS_FORWARD_LEN 0.6f
#define CAMPLUS_UP_LEN      0.3f
#define CAMPLUS_RIGHT_LEN   0.3f

void plotPixel(Renderer *renderer, const int x, const int y, const Vec4 color) {
    if (0 <= x && x < renderer->settings->width && 0 <= y && y < renderer->settings->height) {
        renderer->pixels[y * renderer->settings->width + x] = color;
    }
}

void bresenhamHighSlope(Renderer *renderer, const Vec2i p1, const Vec2i p2, const Vec4 color) {
    int x = p1.x;
    int y = p1.y;
    int dir_x = p2.x >= p1.x ? 1 : -1;
    int dir_y = p2.y >= p1.y ? 1 : -1;
    int dx = p2.x - p1.x;
    int dy = p2.y - p1.y;
    dy = dy * dir_y;
    dx = dx * dir_x;
    int d = 2 * dx - dy;
    int de = 2 * dx;
    int dne = 2 * (dx - dy);
    plotPixel(renderer, x, y, color);
    for (int y_curr = p1.y; y_curr != p2.y; y_curr += dir_y) {
        if (d < 0) {
            d += de;
        } else {
            x += dir_x; //advance x
            d += dne;
        }
        plotPixel(renderer, x, y_curr, color);
    }
}

void bresenhamLowSlope(Renderer *renderer, const Vec2i p1, const Vec2i p2, const Vec4 color) {
    int y = p1.y;
    int x = p1.x;
    int dir_x = p2.x >= p1.x ? 1 : -1;
    int dir_y = p2.y >= p1.y ? 1 : -1;
    int dx = p2.x - p1.x;
    int dy = p2.y - p1.y;
    dy = dy * dir_y;
    dx = dx * dir_x;
    int d = 2 * dy - dx;
    int de = 2 * dy;
    int dne = 2 * (dy - dx);
    plotPixel(renderer, x, y, color);
    for (int x_curr = p1.x; x_curr != p2.x; x_curr += dir_x) {
        if (d < 0) {
            d += de;
        } else {
            y += dir_y; //advance y
            d += dne;
        }
        plotPixel(renderer, x_curr, y, color);
    }
}

Mat4 getCameraViewProj(const Camera *cam, const Renderer *renderer) {
    (void)renderer;
    Mat4 lookAtMat = M4LookAt(cam->Position, cam->target, cam->up);
    Mat4 p = M4DiagS(1);
    if (cam->pType == PTOrthographic) {
        p = M4Orthographic(cam->left, cam->right, cam->bottom, cam->top, cam->zNear, cam->zFar);
    } else if (cam->pType == PTPerspective) {
        p = M4Perspective(cam->fov, 1, cam->zNear, cam->zFar);
    }
    return M4MulM4(p, lookAtMat);
}

Mat4 getModelTransform(Mat4 viewProj, const Model *model) { return M4MulM4(viewProj, model->modelTransform); }

Mat4 getCameraTransform(const Camera *cam, Renderer *renderer, Mat4 modelTransform) {
    return M4MulM4(getCameraViewProj(cam, renderer), modelTransform);
}

void bresenham(Renderer *renderer, const Vec2i p1, const Vec2i p2, const Vec4 color) {
    //bresenham works in 2d coordinates
    // This is just from the ppt, might need to expand cases
    if (ABS(p2.y - p1.y) > ABS(p2.x - p1.x)) {
        bresenhamHighSlope(renderer, p1, p2, color);
    } else {
        bresenhamLowSlope(renderer, p1, p2, color);
    }
}

RenderSettings MakeDefaultRenderSettings(void) {
    RenderSettings settings = {};

    settings.backgroundColor = (Vec4){0.10f, 0.10f, 0.13f, 1.0f};
    settings.wireframeColor = (Vec4){0.85f, 0.90f, 1.0f, 1.0f};
    settings.activeModelColor = (Vec4){0.35f, 0.95f, 0.65f, 1.0f};
    settings.boundingBoxColor = (Vec4){1.0f, 0.85f, 0.20f, 1.0f};
    settings.vertexNormalColor = (Vec4){0.25f, 0.85f, 1.0f, 1.0f};
    settings.faceNormalColor = (Vec4){1.0f, 0.50f, 0.20f, 1.0f};
    settings.cameraWidgetColor = (Vec4){1.0f, 0.35f, 0.75f, 1.0f};

    settings.showDebugLayer = true;
    settings.showCameras = true;
    settings.showWorldAxes = false;
    settings.showStats = true;
    settings.normalLength = 0.2f;
    settings.scaleWithWindow = true;
    settings.pixelsPerUnit = 450.0f;

    settings.showProblem = false;
    settings.problemX = 300;
    settings.problemY = 300;

    settings.enableFog = false;
    settings.fogColor = settings.backgroundColor;
    settings.fogNear = 2.0f;
    settings.fogFar = 15.0f;

    settings.showSolid = true;
    settings.showZBuffer = false;
    settings.showWireframe = false;
    settings.backfaceCulling = false;
    settings.enableSSAA = false;
    settings.ssaaFactor = 2;

    settings.renderingMethod = RENDERING_METHOD_SOFTWARE;
    return settings;
}

static Vec2i V4toScreen(Vec4 v, const Renderer *r) {
    Vec2 screen_v2f = {
        ((float)r->settings->width / 2) + 600 * (v.x / v.w),
        ((float)r->settings->height / 2) + 600 * (v.y / v.w),
    };
    return (Vec2i){(int)screen_v2f.x, (int)screen_v2f.y};
}

static bool IsClipPointVisible(Vec4 v) { return (v.w > 0) && (-v.w <= v.z) && (v.z <= v.w); }

static void DrawClipLine(Renderer *renderer, Vec4 p1, Vec4 p2, Vec4 color) {
    if (IsClipPointVisible(p1) && IsClipPointVisible(p2)) {
        bresenham(renderer, V4toScreen(p1, renderer), V4toScreen(p2, renderer), color);
    }
}

static void Draw3DLine(Renderer *renderer, Mat4 projMat, Vec3 p1, Vec3 p2, Vec4 color) {
    Vec4 p1Clip = M4MulV4(projMat, V3toV4(p1));
    Vec4 p2Clip = M4MulV4(projMat, V3toV4(p2));
    DrawClipLine(renderer, p1Clip, p2Clip, color);
}


static void DrawCentredLine(Renderer *renderer, Mat4 projMat, Vec3 centre, Vec3 direction, float len, Vec4 color) {
    Vec3 half = V3MulS(V3Normalize(direction), len / 2);
    Vec3 p0 = V3Add(centre, half), p1 = V3Sub(centre, half);
    Draw3DLine(renderer, projMat, p0, p1, color);
}


void DrawCameraPositions(Scene *scene, Renderer *renderer) {
    Mat4 worldToClip = renderer->viewProj;
    for (int i = 0; i < arrlen(scene->cameras); i++) {
        if (i == scene->activeCameraIndex) {
            continue;
        }

        const Vec3 *cameraPos = &scene->cameras[i].Position;

        // Create Asymmetric plus so orientation and target can be determined at a glance
        // TODO
        Vec3 cameraUp = scene->cameras[i].up;
        Vec3 cameraForward = V3Sub(scene->cameras[i].target, *cameraPos);
        Vec3 cameraRight = V3Cross(cameraForward, cameraUp);

        DrawCentredLine(renderer, worldToClip, *cameraPos, cameraUp, CAMPLUS_UP_LEN, renderer->settings->cameraWidgetColor);
        DrawCentredLine(renderer, worldToClip, *cameraPos, cameraForward, CAMPLUS_FORWARD_LEN, renderer->settings->cameraWidgetColor);
        DrawCentredLine(renderer, worldToClip, *cameraPos, cameraRight, CAMPLUS_RIGHT_LEN, renderer->settings->cameraWidgetColor);
    }
}


void DrawModels(Scene *scene, Renderer *renderer) {
    const RenderSettings *settings = renderer->settings;
    if (!settings->showWireframe) {
        return;
    }
    int modelLength = arrlen(scene->models);
    for (int modelIndex = 0; modelIndex < modelLength; modelIndex++) {
        Model *m = &scene->models[modelIndex];
        if (m->hidden) {
            continue;
        }
        Mat4 projMat = getModelTransform(renderer->viewProj, m);
        Vec4 edgeColor = (modelIndex == scene->activeModelIndex) ? settings->activeModelColor : settings->wireframeColor;
        for (int faceIndex = 0; faceIndex < m->faceCount; faceIndex++) {
            TriangleFace *f = &m->faces[faceIndex];
            int aIndex = f->a.v, bIndex = f->b.v, cIndex = f->c.v;
            if (aIndex == 0 || bIndex == 0 || cIndex == 0) {
                // TODO: Print warning
                continue;
            }
            if (aIndex > m->vertexCount || bIndex > m->vertexCount || cIndex > m->vertexCount) {
                // TODO: Print warning
                continue;
            }

            // Indexes start from 1 according to obj spec
            Vec3 a = m->vertices[aIndex - 1], b = m->vertices[bIndex - 1], c = m->vertices[cIndex - 1];
            Vec4 a4 = M4MulV4(projMat, V3toV4(a));
            Vec4 b4 = M4MulV4(projMat, V3toV4(b));
            Vec4 c4 = M4MulV4(projMat, V3toV4(c));

            // Draw visible wireframe lines
            DrawClipLine(renderer, a4, b4, edgeColor);
            DrawClipLine(renderer, b4, c4, edgeColor);
            DrawClipLine(renderer, a4, c4, edgeColor);
        }
    }
}

void RenderScene(Scene *scene, Renderer *renderer, double time) {
    const RenderSettings *settings = renderer->settings;

    if (settings->showDebugLayer && settings->showStats) {
        DrawText(TextFormat("FPS: %d | Models: %d", GetFPS(), (int)arrlen(scene->models)), 420, 12, 12, WHITE);
    }

    // Set background color before drawing model wireframes
    for (int y = 0; y < settings->height; ++y) {
        for (int x = 0; x < settings->width; ++x) {
            renderer->pixels[y * settings->width + x] = settings->backgroundColor;
        }
    }

    if (settings->showProblem && 0 <= settings->problemX && settings->problemX < settings->width &&
        0 <= settings->problemY && settings->problemY < settings->height) {
        renderer->pixels[settings->problemY * settings->width + settings->problemX] = (Vec4){0};
        if (settings->showDebugLayer) {
            // An example of drawing a circle and some text with raylib over your scene
            DrawCircleLines(settings->problemX, settings->problemY, 2, RED);
            DrawText("^problem", settings->problemX, settings->problemY + 2, 8, RED);
        }
    }

    if (arrlen(scene->cameras) > 0 && scene->activeCameraIndex >= 0 &&
        scene->activeCameraIndex < arrlen(scene->cameras)) {
        renderer->viewProj = getCameraViewProj(&scene->cameras[scene->activeCameraIndex], renderer);
    }

    DrawModels(scene, renderer);

    if (settings->showCameras) {
        DrawCameraPositions(scene, renderer);
    }
    //bresenham(renderer, (Vec2i){-1, 759}, (Vec2i){1000,250});
}


// static void debugSkeleton() {
//     // You can use raylib to draw shapes to help debug some things, what you draw using raylib's functions
//     // will end up on the debug layer and will be overlayed above the actual scene (if enabled).
//     // Note that you're expected to implement everything yourself, those functions are only here for helping
//     // you debug your own code!
//     for (int modelIndex = 0; modelIndex < arrlen(scene->models); ++modelIndex) {
//         Model model = scene->models[modelIndex];

//         for (int i = 0; i < arrlen(model.vertices); i += 3) {
//             // Vector2 v1 = { (model.vertices[i + 0].x + 1.f) * settings->width / 2, (model.vertices[i + 0].y + 1.f) * settings->width / 2 };
//             // Vector2 v2 = { (model.vertices[i + 1].x + 1.f) * settings->width / 2, (model.vertices[i + 1].y + 1.f) * settings->width / 2 };
//             // Vector2 v3 = { (model.vertices[i + 2].x + 1.f) * settings->width / 2, (model.vertices[i + 2].y + 1.f) * settings->width / 2 };
//             // DrawTriangle(v1, v2, v3, WHITE);
//         }
//     }

//     // Here's where the real stuff happens: we go over every pixel and initialize it with some random values,
//     // but soon you'll render geometry here instead :)

//     // A little advice, I recommend using the naming convensions for projection matrices from Anton Mikhailov,
//     // i.e. fromXtoY (fromModelToCamera, fromCameraToScreen, etc.),
//     // that'll save you a lot of time. Reference: https://youtu.be/QV5OwOCtHQE?t=2750

//     // TL;DR: Debug loop
//     for (int y = 0; y < settings->height; ++y) {
//         for (int x = 0; x < settings->width; ++x) {
//             Vec4 *pixel = &renderer->pixels[y*settings->width + x];

//             if (x == settings->problemX && y == settings->problemY) {
//                 *pixel = (Vec4){0};
//                 // An example of drawing a circle and some text with raylib over your scene
//                 DrawCircleLines(x, y, 2, RED);
//                 DrawText("^problem", x, y + 2, 8, RED);
//             } else {
//                 pixel->r = (((float)x / (float)(renderer->settings->width))  + renderer->settings->tint.r) / 2.f;
//                 pixel->g = (((float)y / (float)(renderer->settings->height)) + renderer->settings->tint.g) / 2.f;
//                 pixel->b = (((sin(time) + 1.0)/2.0) + renderer->settings->tint.b) / 2.f;
//                 pixel->a = 255;
//             }
//         }
//     }
// }
