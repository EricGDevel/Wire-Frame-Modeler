#include "renderer.h"

#include <raylib.h>

#include "math.h"
#include "stb_ds.h" // For dynamic arrays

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

Mat4 getCameraTransform(Camera *cam, Renderer *renderer, Mat4 modelTransform) {
    Mat4 lookAtMat = M4LookAt(cam->Position, cam->target, cam->up);
    Mat4 p = M4DiagS(1);
    if (cam->pType == PTOrthographic) {
        p = M4Orthographic(cam->left, cam->right, cam->bottom, cam->top, cam->zNear, cam->zFar);
    } else if (cam->pType == PTPerspective) {
        p = M4Perspective(cam->fov, 1, cam->zNear,
                          cam->zFar);
    }
    return M4MulM4(p, M4MulM4(lookAtMat, modelTransform));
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

Vec4 transformNormal(Mat4 projMat, Vec3 normal){
    return V3toV4(M3MulV3(M3Transpose(M3Inverse(M4toM3(projMat))), normal));;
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

    settings.showWireframe = true;
    settings.backfaceCulling = false;
    settings.ssaaFactor = 1;

    settings.renderingMethod = RENDERING_METHOD_SOFTWARE;
    return settings;
}

static Vec2i V4toScreen(Vec4 v, const Renderer *r) {
    Vec2 screen_v2f = {
        ((float)r->settings->width / 2) + 600 * v.x,
        ((float)r->settings->height / 2) + 600 * v.y,
    };
    return (Vec2i){(int)screen_v2f.x, (int)screen_v2f.y};
}

void RenderScene(Scene *scene, Renderer *renderer, double time) {
    RenderSettings *settings = renderer->settings;

    if (settings->showStats) {
        DrawText(TextFormat("FPS: %d | Models: %d", GetFPS(), (int)arrlen(scene->models)), 420, 12, 12, WHITE);
    }

    // Set background color before drawing model wireframes
    for (int y = 0; y < settings->height; ++y) {
        for (int x = 0; x < settings->width; ++x) {
            Vec4 *pixel = &renderer->pixels[y * settings->width + x];
            if (settings->showProblem && (x == settings->problemX && y == settings->problemY)) {
                *pixel = (Vec4){0};
                // An example of drawing a circle and some text with raylib over your scene
                DrawCircleLines(x, y, 2, RED);
                DrawText("^problem", x, y + 2, 8, RED);
            } else {
                *pixel = settings->backgroundColor;
            }
        }
    }

    int modelLength = arrlen(scene->models);
    for (int modelIndex = 0; modelIndex < modelLength; modelIndex++) {
        Model *m = &scene->models[modelIndex];
        Mat4 projMat = getCameraTransform(&scene->cameras[scene->activeCameraIndex], renderer,
                                          scene->models[modelIndex].modelTransform);
        if (scene->models[modelIndex].hidden || !settings->showWireframe) {
            continue;
        }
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
            Vec3 an = V3Add(m->normals[aIndex - 1], a),
                 bn = V3Add(m->normals[bIndex - 1], b),
                 cn = V3Add(m->normals[cIndex - 1], c);
            Vec4 a4 = V3toV4(a), b4 = V3toV4(b), c4 = V3toV4(c);
            a4 = M4MulV4(projMat, a4);
            b4 = M4MulV4(projMat, b4);
            c4 = M4MulV4(projMat, c4);
            Vec4 an4 = transformNormal(projMat, an), bn4 = transformNormal(projMat, bn), cn4 = transformNormal(projMat, cn);

            bool azWithinBounds = (a4.w > 0) && (-a4.w <= a4.z) && (a4.z <= a4.w);
            bool bzWithinBounds = (b4.w > 0) && (-b4.w <= b4.z) && (b4.z <= b4.w);
            bool czWithinBounds = (c4.w > 0) && (-c4.w <= c4.z) && (c4.z <= c4.w);

            Vec2i scr_a = (azWithinBounds) ? V4toScreen(a4, renderer) : (Vec2i){0.0f, 0.0f};
            Vec2i scr_b = (bzWithinBounds) ? V4toScreen(b4, renderer) : (Vec2i){0.0f, 0.0f};
            Vec2i scr_c = (czWithinBounds) ? V4toScreen(c4, renderer) : (Vec2i){0.0f, 0.0f};

            // Draw visable wireframe lines
            if (azWithinBounds && bzWithinBounds) {
                bresenham(renderer, scr_a, scr_b, edgeColor);
            }
            if (bzWithinBounds && czWithinBounds) {
                bresenham(renderer, scr_b, scr_c, edgeColor);
            }
            if (czWithinBounds && azWithinBounds) {
                bresenham(renderer, scr_a, scr_c, edgeColor);
            }
        }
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
