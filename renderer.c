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
static Vec3 ClipToScreen(Vec4 v, const Renderer *r) {
    float invW = 1.0f / v.w;
    return (Vec3){
        ((float)r->settings->width * 0.5f) + 600.0f * (v.x * invW),
        ((float)r->settings->height * 0.5f) + 600.0f * (v.y * invW),
        v.z * invW,
    };
}

static bool IsClipPointVisible(Vec4 v) { return (v.w > 0) && (-v.w <= v.z) && (v.z <= v.w); }

/**
 * Writes a single pixel if its NDC depth z in [-1, 1] is strictly closer (smaller) than the
 * current Z-buffer entry at (x, y).
 *
 * Algorithm: Z-buffering (depth-buffer hidden surface removal, Catmull 1974).
 *
 * References:
 * - https://en.wikipedia.org/wiki/Z-buffering
 * - https://www.scratchapixel.com/lessons/3d-basic-rendering/rasterization-practical-implementation/visibility-problem-depth-buffer-depth-interpolation.html
 */
static void PlotPixelZ(Renderer *renderer, int x, int y, float z, Vec4 color) {
    int width = renderer->settings->width;
    int height = renderer->settings->height;
    if (x < 0 || x >= width || y < 0 || y >= height) {
        return;
    }
    if (z < -1.0f || z > 1.0f) {
        return;
    }
    int idx = y * width + x;
    if (z < renderer->zBuffer[idx]) {
        renderer->zBuffer[idx] = z;
        renderer->pixels[idx] = color;
    }
}

/**
 * Draws a depth-tested 2D line between screen-space endpoints p1 and p2 (xy = pixels, z = NDC depth).
 * Applies a small constant depth bias so wireframe edges coplanar with solid triangles remain visible
 * without overwriting the Z-buffer.
 *
 * Algorithm: Generalized integer Bresenham's line algorithm with linear NDC depth interpolation
 * and constant depth-bias testing against the Z-buffer.
 *
 * References:
 * - https://en.wikipedia.org/wiki/Bresenham%27s_line_algorithm
 * - https://en.wikipedia.org/wiki/Z-fighting
 */
static void DrawLineZ(Renderer *renderer, Vec3 p1, Vec3 p2, Vec4 color) {
    int x0 = (int)p1.x, y0 = (int)p1.y;
    int x1 = (int)p2.x, y1 = (int)p2.y;
    int dx = ABS(x1 - x0);
    int dy = ABS(y1 - y0);
    int sx = (x0 < x1) ? 1 : -1;
    int sy = (y0 < y1) ? 1 : -1;
    int steps = MAX(dx, dy);
    int width = renderer->settings->width;
    int height = renderer->settings->height;
    const float depthBias = 1e-3f;

    if (steps == 0) {
        if (x0 >= 0 && x0 < width && y0 >= 0 && y0 < height) {
            int idx = y0 * width + x0;
            if (p1.z >= -1.0f && p1.z <= 1.0f && (p1.z - depthBias) <= renderer->zBuffer[idx]) {
                renderer->pixels[idx] = color;
            }
        }
        return;
    }

    int err = dx - dy;
    float dz = (p2.z - p1.z) / (float)steps;
    float z = p1.z;
    for (int i = 0; i <= steps; ++i) {
        if (x0 >= 0 && x0 < width && y0 >= 0 && y0 < height) {
            int idx = y0 * width + x0;
            if (z >= -1.0f && z <= 1.0f && (z - depthBias) <= renderer->zBuffer[idx]) {
                renderer->pixels[idx] = color;
            }
        }
        if (x0 == x1 && y0 == y1) {
            break;
        }
        int e2 = 2 * err;
        if (e2 > -dy) {
            err -= dy;
            x0 += sx;
        }
        if (e2 < dx) {
            err += dx;
            y0 += sy;
        }
        z += dz;
    }
}

static void DrawClipLine(Renderer *renderer, Vec4 p1, Vec4 p2, Vec4 color) {
    if (IsClipPointVisible(p1) && IsClipPointVisible(p2)) {
        if (renderer->settings->showSolid && renderer->zBuffer != NULL) {
            DrawLineZ(renderer, ClipToScreen(p1, renderer), ClipToScreen(p2, renderer), color);
        } else {
            bresenham(renderer, V4toScreen(p1, renderer), V4toScreen(p2, renderer), color);
        }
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

/**
 * Tests whether all three homogeneous clip-space vertices lie completely outside any single
 * frustum boundary plane (-w <= x, y, z <= w).
 *
 * Algorithm: Homogeneous clip-space trivial rejection (6-plane view frustum culling).
 *
 * References:
 * - https://en.wikipedia.org/wiki/Viewing_frustum
 * - https://www.songho.ca/opengl/gl_projectionmatrix.html
 */
static bool IsTriangleOutsideFrustum(Vec4 a, Vec4 b, Vec4 c) {
    if (a.x < -a.w && b.x < -b.w && c.x < -c.w) return true;
    if (a.x >  a.w && b.x >  b.w && c.x >  c.w) return true;
    if (a.y < -a.w && b.y < -b.w && c.y < -c.w) return true;
    if (a.y >  a.w && b.y >  b.w && c.y >  c.w) return true;
    if (a.z < -a.w && b.z < -b.w && c.z < -c.w) return true;
    if (a.z >  a.w && b.z >  b.w && c.z >  c.w) return true;
    return false;
}

/**
 * Clips a homogeneous clip-space triangle (a, b, c) against the near plane (z + w >= 0),
 * preventing division by zero or sign inversion when vertices lie behind the camera.
 * Writes 0, 3, or 4 convex polygon vertices into outVerts and returns the vertex count.
 *
 * Algorithm: Sutherland-Hodgman polygon clipping in 4D homogeneous clip space (Blinn & Newell 1978).
 *
 * References:
 * - https://en.wikipedia.org/wiki/Sutherland%E2%80%93Hodgman_algorithm
 * - https://fabiensanglard.net/polygon_codec/clippingdocument/Clipping.pdf
 */
static int ClipTriangleNearPlane(Vec4 a, Vec4 b, Vec4 c, Vec4 outVerts[4]) {
    Vec4 inVerts[3] = {a, b, c};
    int outCount = 0;

    for (int i = 0; i < 3; ++i) {
        Vec4 curr = inVerts[i];
        Vec4 next = inVerts[(i + 1) % 3];
        float dCurr = curr.z + curr.w;
        float dNext = next.z + next.w;
        bool currIn = (dCurr >= 0.0f);
        bool nextIn = (dNext >= 0.0f);

        if (currIn) {
            outVerts[outCount++] = curr;
        }
        if (currIn != nextIn) {
            float denom = dCurr - dNext;
            if (fabsf(denom) > EPSILON) {
                float t = dCurr / denom;
                outVerts[outCount++] = V4Lerp(curr, t, next);
            }
        }
    }
    return outCount;
}

/**
 * Rasterizes a single horizontal scanline span at row y between edge intersections (xA, zA)
 * and (xB, zB), testing and updating the Z-buffer at each covered pixel center (x + 0.5).
 *
 * Algorithm: Incremental scanline span rasterization with top-left fill convention
 * (ceil(x - 0.5) pixel-center coverage) and linear NDC depth stepping (dz/dx).
 *
 * References:
 * - https://learn.microsoft.com/en-us/windows/win32/direct3d11/d3d10-graphics-programming-guide-rasterizer-stage-rules
 * - https://www.scratchapixel.com/lessons/3d-basic-rendering/rasterization-practical-implementation/rasterization-stage.html
 */
static void RasterizeSpanZ(Renderer *renderer, int y, float xA, float zA, float xB, float zB, Vec4 color) {
    if (xA > xB) {
        float tx = xA; xA = xB; xB = tx;
        float tz = zA; zA = zB; zB = tz;
    }

    int width = renderer->settings->width;
    int xStart = (int)ceilf(xA - 0.5f);
    int xEnd = (int)ceilf(xB - 0.5f) - 1;
    if (xStart < 0) xStart = 0;
    if (xEnd >= width) xEnd = width - 1;
    if (xStart > xEnd) {
        return;
    }

    float spanWidth = xB - xA;
    float dzdx = (spanWidth > 1e-6f) ? ((zB - zA) / spanWidth) : 0.0f;
    float z = zA + (((float)xStart + 0.5f) - xA) * dzdx;

    int rowOffset = y * width;
    for (int x = xStart; x <= xEnd; ++x) {
        if (z >= -1.0f && z <= 1.0f && z < renderer->zBuffer[rowOffset + x]) {
            renderer->zBuffer[rowOffset + x] = z;
            renderer->pixels[rowOffset + x] = color;
        }
        z += dzdx;
    }
}

/**
 * Rasterizes a screen-space triangle (v0, v1, v2) into the color and Z-buffers.
 * Performs optional backface culling via 2D signed area, sorts vertices by Y, and walks
 * the long edge against the lower/upper short edges scanline by scanline. Linear interpolation
 * of NDC z in screen space is exact under perspective projection because z_ndc is affine in 1/z_view.
 *
 * Algorithm: Scanline triangle rasterization (split-triangle edge walking) with 2D cross-product
 * backface culling and Z-buffer hidden surface removal.
 *
 * References:
 * - https://en.wikipedia.org/wiki/Scanline_rendering
 * - https://en.wikipedia.org/wiki/Back-face_culling
 * - https://www.scratchapixel.com/lessons/3d-basic-rendering/rasterization-practical-implementation/visibility-problem-depth-buffer-depth-interpolation.html
 */
static void RasterizeTriangleZ(Renderer *renderer, Vec3 v0, Vec3 v1, Vec3 v2, Vec4 color) {
    float area2 = (v1.x - v0.x) * (v2.y - v0.y) - (v2.x - v0.x) * (v1.y - v0.y);
    if (renderer->settings->backfaceCulling) {
        if (area2 <= 0.0f) {
            return;
        }
    } else if (fabsf(area2) < 1e-6f) {
        return;
    }

    // Sort vertices by y ascending: v0.y <= v1.y <= v2.y
    if (v0.y > v1.y) { Vec3 tmp = v0; v0 = v1; v1 = tmp; }
    if (v1.y > v2.y) { Vec3 tmp = v1; v1 = v2; v2 = tmp; }
    if (v0.y > v1.y) { Vec3 tmp = v0; v0 = v1; v1 = tmp; }

    float dyLong = v2.y - v0.y;
    if (dyLong < 1e-6f) {
        return;
    }

    int height = renderer->settings->height;
    int yMin = (int)ceilf(v0.y - 0.5f);
    int yMax = (int)ceilf(v2.y - 0.5f) - 1;
    if (yMin < 0) yMin = 0;
    if (yMax >= height) yMax = height - 1;
    if (yMin > yMax) {
        return;
    }

    float dyLower = v1.y - v0.y;
    float dyUpper = v2.y - v1.y;

    for (int y = yMin; y <= yMax; ++y) {
        float yc = (float)y + 0.5f;
        float tLong = (yc - v0.y) / dyLong;
        float xLong = v0.x + tLong * (v2.x - v0.x);
        float zLong = v0.z + tLong * (v2.z - v0.z);

        float xShort, zShort;
        if (yc < v1.y) {
            if (dyLower < 1e-6f) {
                continue;
            }
            float tShort = (yc - v0.y) / dyLower;
            xShort = v0.x + tShort * (v1.x - v0.x);
            zShort = v0.z + tShort * (v1.z - v0.z);
        } else {
            if (dyUpper < 1e-6f) {
                continue;
            }
            float tShort = (yc - v1.y) / dyUpper;
            xShort = v1.x + tShort * (v2.x - v1.x);
            zShort = v1.z + tShort * (v2.z - v1.z);
        }

        RasterizeSpanZ(renderer, y, xLong, zLong, xShort, zShort, color);
    }
}

/**
 * Computes a single flat-shaded RGBA color for a world-space triangle (wA, wB, wC) at its centroid.
 * Evaluates emissive, ambient, Lambertian diffuse, and Phong specular terms across all enabled
 * scene lights (or a default directional headlight when no lights exist in the scene).
 *
 * Algorithm: Flat shading with the Phong reflection model (Bui Tuong Phong, 1975) and
 * Lambertian cosine diffuse reflectance.
 *
 * References:
 * - https://en.wikipedia.org/wiki/Phong_reflection_model
 * - https://en.wikipedia.org/wiki/Lambertian_reflectance
 * - https://learnopengl.com/Lighting/Basic-Lighting
 */
static Vec4 ComputeFlatFaceColor(const Scene *scene, const Model *model, Vec3 wA, Vec3 wB, Vec3 wC,
                                 bool backfaceCulling) {
    Vec3 n = V3Normalize(V3Cross(V3Sub(wB, wA), V3Sub(wC, wA)));
    Vec3 center = V3DivS(V3Add(V3Add(wA, wB), wC), 3.0f);

    Vec3 camPos = (Vec3){0.0f, 0.0f, 3.0f};
    if (arrlen(scene->cameras) > 0 && scene->activeCameraIndex >= 0 &&
        scene->activeCameraIndex < arrlen(scene->cameras)) {
        camPos = scene->cameras[scene->activeCameraIndex].Position;
    }
    Vec3 viewDir = V3Normalize(V3Sub(camPos, center));
    if (!backfaceCulling && V3Dot(n, viewDir) < 0.0f) {
        n = V3Neg(n);
    }

    Vec3 color = model->material.emissiveColor;
    int lightCount = arrlen(scene->lights);
    if (lightCount == 0) {
        // Default headlight so models are clearly shaded even before lights are added
        Vec3 defaultLightDir = V3Normalize((Vec3){0.4f, 0.7f, 0.8f});
        float ndotl = MAX(0.0f, V3Dot(n, defaultLightDir));
        Vec3 shaded = V3MulS(model->material.diffuseColor, 0.25f + 0.75f * ndotl);
        color = V3Add(color, shaded);
    } else {
        for (int i = 0; i < lightCount; ++i) {
            const LightSource *light = &scene->lights[i];
            if (!light->enabled) {
                continue;
            }
            Vec3 lightRgb = V3MulS(light->color.rgb, light->intensity);
            if (light->type == LIGHT_AMBIENT) {
                color = V3Add(color, V3Mul(lightRgb, model->material.ambientColor));
            } else {
                Vec3 lightDir = (light->type == LIGHT_POINT) ? V3Normalize(V3Sub(light->position, center))
                                                             : V3Normalize(V3Neg(light->direction));
                float ndotl = MAX(0.0f, V3Dot(n, lightDir));
                if (ndotl > 0.0f) {
                    Vec3 diff = V3Mul(V3MulS(lightRgb, ndotl), model->material.diffuseColor);
                    color = V3Add(color, diff);

                    Vec3 reflectDir = V3Sub(V3MulS(n, 2.0f * ndotl), lightDir);
                    float rdotv = MAX(0.0f, V3Dot(reflectDir, viewDir));
                    float shininess = MAX(1.0f, model->material.shininess);
                    float specFactor = powf(rdotv, shininess);
                    Vec3 spec = V3Mul(V3MulS(lightRgb, specFactor), model->material.specularColor);
                    color = V3Add(color, spec);
                }
            }
        }
    }

    return (Vec4){
        CLAMP(color.r, 0.0f, 1.0f),
        CLAMP(color.g, 0.0f, 1.0f),
        CLAMP(color.b, 0.0f, 1.0f),
        1.0f,
    };
}

/**
 * Overwrites the color buffer with a grayscale visualization of the Z-buffer for debugging.
 * Maps finite depths across [minZ, maxZ] so nearer pixels appear brighter (1.0) and farther
 * pixels darker (0.0); unwritten background pixels (+INFINITY) render black.
 *
 * Algorithm: Min-max contrast normalization of the NDC depth buffer.
 *
 * References:
 * - https://en.wikipedia.org/wiki/Depth_map
 * - https://learnopengl.com/Advanced-OpenGL/Depth-testing
 */
static void VisualizeZBuffer(Renderer *renderer) {
    if (renderer->zBuffer == NULL) {
        return;
    }
    int pixelCount = renderer->settings->width * renderer->settings->height;
    float minZ = INFINITY;
    float maxZ = -INFINITY;
    for (int i = 0; i < pixelCount; ++i) {
        float z = renderer->zBuffer[i];
        if (isfinite(z)) {
            if (z < minZ) minZ = z;
            if (z > maxZ) maxZ = z;
        }
    }

    float range = maxZ - minZ;
    for (int i = 0; i < pixelCount; ++i) {
        float z = renderer->zBuffer[i];
        if (!isfinite(z)) {
            renderer->pixels[i] = (Vec4){0.0f, 0.0f, 0.0f, 1.0f};
        } else {
            float norm = (range > 1e-5f) ? ((z - minZ) / range) : ((z + 1.0f) * 0.5f);
            float intensity = 1.0f - CLAMP(norm, 0.0f, 1.0f);
            renderer->pixels[i] = (Vec4){intensity, intensity, intensity, 1.0f};
        }
    }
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

void DrawModelsSolid(Scene *scene, Renderer *renderer) {
    const RenderSettings *settings = renderer->settings;
    if (!settings->showSolid || renderer->zBuffer == NULL) {
        return;
    }

    int modelLength = arrlen(scene->models);
    for (int modelIndex = 0; modelIndex < modelLength; modelIndex++) {
        Model *m = &scene->models[modelIndex];
        if (m->hidden) {
            continue;
        }

        Mat4 modelMat = m->modelTransform;
        Mat4 mvp = getModelTransform(renderer->viewProj, m);

        for (int faceIndex = 0; faceIndex < m->faceCount; faceIndex++) {
            TriangleFace *f = &m->faces[faceIndex];
            int aIndex = f->a.v, bIndex = f->b.v, cIndex = f->c.v;
            if (aIndex == 0 || bIndex == 0 || cIndex == 0) {
                continue;
            }
            if (aIndex > m->vertexCount || bIndex > m->vertexCount || cIndex > m->vertexCount) {
                continue;
            }

            // Indexes start from 1 according to obj spec
            Vec3 a = m->vertices[aIndex - 1];
            Vec3 b = m->vertices[bIndex - 1];
            Vec3 c = m->vertices[cIndex - 1];

            Vec4 aClip = M4MulV4(mvp, V3toV4(a));
            Vec4 bClip = M4MulV4(mvp, V3toV4(b));
            Vec4 cClip = M4MulV4(mvp, V3toV4(c));

            if (IsTriangleOutsideFrustum(aClip, bClip, cClip)) {
                continue;
            }

            Vec4 clipped[4];
            int clippedCount = ClipTriangleNearPlane(aClip, bClip, cClip, clipped);
            if (clippedCount < 3) {
                continue;
            }

            Vec3 wA = M4MulV3(modelMat, a);
            Vec3 wB = M4MulV3(modelMat, b);
            Vec3 wC = M4MulV3(modelMat, c);
            Vec4 faceColor = ComputeFlatFaceColor(scene, m, wA, wB, wC, settings->backfaceCulling);

            Vec3 s0 = ClipToScreen(clipped[0], renderer);
            for (int k = 1; k < clippedCount - 1; ++k) {
                Vec3 s1 = ClipToScreen(clipped[k], renderer);
                Vec3 s2 = ClipToScreen(clipped[k + 1], renderer);
                RasterizeTriangleZ(renderer, s0, s1, s2, faceColor);
            }
        }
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
    (void)time;
    const RenderSettings *settings = renderer->settings;

    if (settings->showDebugLayer && settings->showStats) {
        DrawText(TextFormat("FPS: %d | Models: %d", GetFPS(), (int)arrlen(scene->models)), 420, 12, 12, WHITE);
    }

    // Clear color and Z-buffer before drawing the frame
    int pixelCount = settings->width * settings->height;
    for (int i = 0; i < pixelCount; ++i) {
        renderer->pixels[i] = settings->backgroundColor;
    }
    if (renderer->zBuffer != NULL) {
        for (int i = 0; i < pixelCount; ++i) {
            renderer->zBuffer[i] = INFINITY;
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

    DrawModelsSolid(scene, renderer);
    DrawModels(scene, renderer);

    if (settings->showCameras) {
        DrawCameraPositions(scene, renderer);
    }

    if (settings->showZBuffer && renderer->zBuffer != NULL) {
        VisualizeZBuffer(renderer);
    }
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
