#include "renderer/renderer.h"

#include <raylib.h>
#include <stdlib.h>

#include "math/math.h"
#include "stb_ds.h" // For dynamic arrays
#include "renderer/wireframe.h"
#include "renderer/zbuffer.h"

void plotPixel(Renderer *renderer, const int x, const int y, const Vec4 color) {
    if (0 <= x && x < renderer->settings->width && 0 <= y && y < renderer->settings->height) {
        renderer->pixels[y * renderer->settings->width + x] = color;
    }
}


Mat4 getCameraViewProj(const Camera *cam, const Renderer *renderer) {
    (void)renderer;
    Mat4 lookAtMat = M4LookAt(cam->Position, cam->target, cam->up);
    Mat4 p = MAT4_IDENTITY;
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

bool readyBuffersSSAA(Renderer *renderer, unsigned int factor){
    if(renderer == NULL){return false;}
    
    if(renderer->ssaaHeight != renderer->settings->height * factor || renderer->ssaaWidth != renderer->settings->width * factor){
        //reallocate and update fields
        renderer->ssaaHeight = renderer->settings->height * factor;
        renderer->ssaaWidth = renderer->settings->width * factor;
        size_t pixelCountSSAA = renderer->ssaaHeight * renderer->ssaaWidth;
        Vec4 *ssaaPixels = MemRealloc(renderer->ssaaPixels, pixelCountSSAA * sizeof(Vec4));
        if(ssaaPixels == NULL){return false;}
        renderer->ssaaPixels = ssaaPixels;
        float *ssaaZBuffer = MemRealloc(renderer->ssaaZBuffer, sizeof(float));
        if(ssaaZBuffer == NULL){return false;}
        renderer->ssaaZBuffer = ssaaZBuffer;
    }
    return true;
}
/**
 * Projects a homogeneous clip-space vertex into screen space (x, y in pixels, z in NDC [-1, 1]).
 *
 * Algorithm: Perspective divide (homogeneous coordinates -> Normalized Device Coordinates)
 * followed by viewport scaling/translation.
 *
 * References:
 * - https://www.songho.ca/opengl/gl_transform.html
 * - https://en.wikipedia.org/wiki/Homogeneous_coordinates
 */
Vec3 ClipToNDC(Vec4 v) {
    float invW = 1.0f / v.w;
    return (Vec3){v.x * invW, v.y * invW, v.z * invW};
}

Vec3 NDCToScreen(Vec3 ndc, const Renderer *r) {
    float scale = r->settings->scaleWithWindow ? (MIN((float)r->settings->width, (float)r->settings->height) * 0.5f)
                                               : r->settings->pixelsPerUnit;
    return (Vec3){
        ((float)r->settings->width * 0.5f) + scale * ndc.x,
        ((float)r->settings->height * 0.5f) + scale * ndc.y,
        ndc.z,
    };
}

Vec3 ClipToScreen(Vec4 v, const Renderer *r) { return NDCToScreen(ClipToNDC(v), r); }

Vec2i V4toScreen(Vec4 v, const Renderer *r) {
    Vec3 screen = ClipToScreen(v, r);
    return (Vec2i){(int)screen.x, (int)screen.y};
}

bool IsClipPointVisible(Vec4 v) { return (v.w > EPSILON) && (-v.w <= v.z) && (v.z <= v.w); }

RenderSettings MakeDefaultRenderSettings(void) {
    RenderSettings settings = {};

    settings.backgroundColor = (Vec4){0.14f, 0.16f, 0.20f, 1.0f}; // Soft slate twilight
    settings.wireframeColor = (Vec4){0.78f, 0.82f, 0.88f, 1.0f}; // Soft mist blue-gray
    settings.activeModelColor = (Vec4){0.62f, 0.82f, 0.74f, 1.0f}; // Calming sage mint
    settings.boundingBoxColor = (Vec4){0.90f, 0.82f, 0.62f, 1.0f}; // Muted warm sand
    settings.vertexNormalColor = (Vec4){0.62f, 0.78f, 0.88f, 1.0f}; // Dusty powder blue
    settings.faceNormalColor = (Vec4){0.88f, 0.68f, 0.62f, 1.0f}; // Muted terracotta rose

    settings.showDebugLayer = true;
    settings.showCameras = true;
    settings.showWorldAxes = false;
    settings.showStats = true;
    settings.showBoundingBox = false;
    settings.normalLength = 0.5f;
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
    settings.enableLineClipping = true;
    settings.backfaceCulling = false;
    settings.enableSSAA = false;
    settings.ssaaFactor = 2;

    settings.renderingMethod = RENDERING_METHOD_SOFTWARE;
    return settings;
}

void RenderScene(Scene *scene, Renderer *renderer, double time) {
    (void)time;
    const RenderSettings *settings = renderer->settings;

    if (settings->showDebugLayer && settings->showStats) {
        float scaleH = (float)settings->height / 900.0f;
        float scaleW = (float)settings->width / 1280.0f;
        float uiScale = CLAMP(MIN(scaleH, scaleW), 0.85f, 1.5f);
        int fontSize = CLAMP((int)roundf(14.0f * uiScale), 12, 22);
        int pad = MAX(8, (int)roundf(12.0f * uiScale));
        const char *statsText = TextFormat("FPS: %d | Models: %d", GetFPS(), (int)arrlen(scene->models));
        int textWidth = MeasureText(statsText, fontSize);
        DrawText(statsText, settings->width - textWidth - pad, pad, fontSize, WHITE);
    }

    // Clear color and Z-buffer before drawing the frame
    int pixelCount = settings->width * settings->height;
    for (int i = 0; i < pixelCount; ++i) {
        renderer->pixels[i] = settings->backgroundColor;
    }
    ZBufferClear(renderer);

    if (settings->showProblem && 0 <= settings->problemX && settings->problemX < settings->width &&
        0 <= settings->problemY && settings->problemY < settings->height) {
        renderer->pixels[settings->problemY * settings->width + settings->problemX] = (Vec4){0};
        if (settings->showDebugLayer) {
            // An example of drawing a circle and some text with raylib over your scene
            DrawCircleLines(settings->problemX, settings->problemY, 2, RED);
            DrawText("^problem", settings->problemX, settings->problemY + 2, 8, RED);
        }
    }

    renderer->activeCamera = NULL;
    if (arrlen(scene->cameras) > 0 && scene->activeCameraIndex >= 0 &&
        scene->activeCameraIndex < arrlen(scene->cameras)) {
        renderer->activeCamera = &scene->cameras[scene->activeCameraIndex];
        renderer->viewProj = getCameraViewProj(renderer->activeCamera, renderer);
    }
    int ssaaFactor = CLAMP(settings->ssaaFactor, 2, 4);
    bool useSSAA = settings->enableSSAA && settings->showSolid && (renderer->zBuffer != NULL) && MIN(settings->width, settings->height) > 0;
    if(useSSAA && readyBuffersSSAA(renderer, ssaaFactor)){
        //store in local pointers
        Vec4 *origPixels = renderer->pixels;
        float *origZBuffer = renderer->zBuffer;
        int origWidth = settings->width;
        int origHeight = settings->height;
        float origPixelsPerUnit = settings->pixelsPerUnit;
        // replace with ssaa for easier calling of existing functions
        renderer->pixels = renderer->ssaaPixels;
        renderer->zBuffer = renderer->ssaaZBuffer;
        renderer->settings->width = renderer->ssaaWidth;
        renderer->settings->height = renderer->ssaaHeight;
        if(!settings->scaleWithWindow){
            renderer->settings->pixelsPerUnit = origPixelsPerUnit * ssaaFactor;
        }
        //render supersampled
        int pixelCount = renderer->ssaaWidth * renderer->ssaaHeight;
        for (int i = 0; i < pixelCount; ++i) {
            renderer->pixels[i] = settings->backgroundColor;
        }
        ZBufferClear(renderer);
        DrawModelsSolid(scene, renderer);
        //restore original parameters
        
        // downsample
    }
    DrawModelsSolid(scene, renderer);
    DrawModelOverlays(scene, renderer);

    if (settings->showCameras) {
        DrawCameraPositions(scene, renderer);
    }

    if (settings->showZBuffer && renderer->zBuffer != NULL) {
        VisualizeZBuffer(renderer);
    }
}
