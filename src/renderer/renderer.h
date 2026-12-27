#if !defined(RENDERER_HEADER)
#define RENDERER_HEADER

#include "scene/scene.h"
#include "math/math.h"

typedef enum {
    RENDERING_METHOD_SOFTWARE = 0, // HW1-2
    RENDERING_METHOD_OPENGL = 1, // HW3
    RENDERING_METHOD_RAYTRACING = 2, // HW4

    RENDERING_METHOD_COUNT,
} RenderingMethod;

// RenderSettings is pointed by the renderer and not stored on it directly,
// so we can share it between different renderers.
typedef struct RenderSettings {
    int width, height;

    // Colors
    Vec4 backgroundColor;
    Vec4 wireframeColor;
    Vec4 activeModelColor;
    Vec4 boundingBoxColor;
    Vec4 vertexNormalColor;
    Vec4 faceNormalColor;

    // Display & overlay controls
    bool showDebugLayer;
    bool showCameras;
    bool showStats;
    bool showBoundingBox;
    bool showBackdropGrid;
    bool showRenderBounds;
    float normalLength;
    bool scaleWithWindow;
    float pixelsPerUnit;

    // Problem pixel debug helper
    bool showProblem;
    int problemX, problemY;

    // Fog (distance attenuation)
    bool enableFog;
    Vec4 fogColor;
    float fogNear;
    float fogFar;

    // HW2-ready toggles
    bool showSolid;
    bool showZBuffer;
    bool showWireframe;
    bool enableLineClipping;
    bool backfaceCulling;
    bool enableSSAA;
    int ssaaFactor;

    RenderingMethod renderingMethod;
} RenderSettings;

typedef struct Renderer {
    RenderSettings *settings;
    const Camera *activeCamera; // Active camera for the current frame, updated in RenderScene
    Vec4 *pixels;
    float *zBuffer;
    Mat4 viewProj; // Active camera P * V, updated once per frame in RenderScene

    // Optional SSAA scratch buffers (allocated when enableSSAA is active)
    Vec4 *ssaaPixels;
    float *ssaaZBuffer;
    int ssaaWidth;
    int ssaaHeight;
} Renderer;

// Shared functions used by both wireframe and zbuffer modules
void plotPixel(Renderer *renderer, const int x, const int y, const Vec4 color);
Mat4 getCameraViewProj(const Camera *cam, const Renderer *renderer);
Mat4 getModelTransform(Mat4 viewProj, const Model *model);
Mat4 getCameraTransform(const Camera *cam, Renderer *renderer, Mat4 modelTransform);
Vec3 ClipToNDC(Vec4 v);
Vec3 NDCToScreen(Vec3 ndc, const Renderer *r);
Vec3 ClipToScreen(Vec4 v, const Renderer *r);
Vec2i V4toScreen(Vec4 v, const Renderer *r);
bool IsClipPointVisible(Vec4 v);

RenderSettings MakeDefaultRenderSettings(void);
void RenderScene(Scene *scene, Renderer *renderer, double time);

#endif // RENDERER_HEADER
