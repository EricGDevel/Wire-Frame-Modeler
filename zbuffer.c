#include "zbuffer.h"
#include "effects.h"
#include "shading.h"

#include <math.h>
#include <stddef.h>
#include "math.h"
#include "stb_ds.h" // For dynamic arrays

// Resets every pixel's stored depth to infinity before drawing a new frame.
void ZBufferClear(Renderer *renderer) {
    if (renderer->zBuffer == NULL) {
        return;
    }
    int pixelCount = renderer->settings->width * renderer->settings->height;
    for (int i = 0; i < pixelCount; ++i) {
        renderer->zBuffer[i] = INFINITY;
    }
}

// Draws a pixel at (x, y) only if its depth z (in [-1, 1]) is closer than what is already in the Z-buffer.
// Ref: https://en.wikipedia.org/wiki/Z-buffering
void PlotPixelZ(Renderer *renderer, int x, int y, float z, Vec4 color) {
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
        if (renderer->settings->enableFog) {
            color = fog(renderer, idx, color);
        }
        renderer->pixels[idx] = color;
    }
}

// Returns true if all 3 corners lie completely outside the same side of the camera's view (-w..w).
// Ref: https://en.wikipedia.org/wiki/Viewing_frustum
// Ref: https://www.songho.ca/opengl/gl_projectionmatrix.html
static bool IsTriangleOutsideView(Vec4 a, Vec4 b, Vec4 c) {
    if (a.x < -a.w && b.x < -b.w && c.x < -c.w) return true;
    if (a.x >  a.w && b.x >  b.w && c.x >  c.w) return true;
    if (a.y < -a.w && b.y < -b.w && c.y < -c.w) return true;
    if (a.y >  a.w && b.y >  b.w && c.y >  c.w) return true;
    if (a.z < -a.w && b.z < -b.w && c.z < -c.w) return true;
    if (a.z >  a.w && b.z >  b.w && c.z >  c.w) return true;
    return false;
}

// Cuts off any part of triangle (a, b, c) behind the camera's near plane (z + w >= 0) so we never divide by zero.
// Writes 0, 3, or 4 corners into out and returns how many were written.
// Ref: https://en.wikipedia.org/wiki/Sutherland%E2%80%93Hodgman_algorithm
// Ref: https://fabiensanglard.net/polygon_codec/clippingdocument/Clipping.pdf
static int ClipTriangleNearPlane(Vec4 a, Vec4 b, Vec4 c, Vec4 out[4]) {
    Vec4 corners[3] = {a, b, c};
    int count = 0;

    for (int i = 0; i < 3; ++i) {
        Vec4 curr = corners[i];
        Vec4 next = corners[(i + 1) % 3];
        float distCurr = curr.z + curr.w;
        float distNext = next.z + next.w;
        bool currInside = (distCurr >= 0.0f);
        bool nextInside = (distNext >= 0.0f);

        if (currInside) {
            out[count++] = curr;
        }
        if (currInside != nextInside) {
            float diff = distCurr - distNext;
            if (fabsf(diff) > EPSILON) {
                float t = distCurr / diff;
                out[count++] = V4Lerp(curr, t, next);
            }
        }
    }
    return count;
}

// Draws one horizontal row of pixels at row y between leftX and rightX, stepping depth z across the row.
// Ref: https://learn.microsoft.com/en-us/windows/win32/direct3d11/d3d10-graphics-programming-guide-rasterizer-stage-rules
// Ref: https://www.scratchapixel.com/lessons/3d-basic-rendering/rasterization-practical-implementation/rasterization-stage.html
static void DrawHorizontalSpan(Renderer *renderer, int y, float leftX, float leftZ, float rightX, float rightZ,
                               Vec4 color) {
    if (leftX > rightX) {
        float tmpX = leftX; leftX = rightX; rightX = tmpX;
        float tmpZ = leftZ; leftZ = rightZ; rightZ = tmpZ;
    }

    int width = renderer->settings->width;
    int xStart = (int)ceilf(leftX - 0.5f);
    int xEnd = (int)ceilf(rightX - 0.5f) - 1;
    if (xStart < 0) xStart = 0;
    if (xEnd >= width) xEnd = width - 1;
    if (xStart > xEnd) {
        return;
    }

    float dx = rightX - leftX;
    float zStep = (dx > 1e-6f) ? ((rightZ - leftZ) / dx) : 0.0f;
    float z = leftZ + (((float)xStart + 0.5f) - leftX) * zStep;

    for (int x = xStart; x <= xEnd; ++x) {
        PlotPixelZ(renderer, x, y, z, color);
        z += zStep;
    }
}

// Fills a screen-space triangle (v0, v1, v2) row by row using the Z-buffer.
// Ref: https://en.wikipedia.org/wiki/Scanline_rendering
// Ref: https://en.wikipedia.org/wiki/Back-face_culling
// Ref: https://www.scratchapixel.com/lessons/3d-basic-rendering/rasterization-practical-implementation/visibility-problem-depth-buffer-depth-interpolation.html
static void DrawTriangleZ(Renderer *renderer, Vec3 v0, Vec3 v1, Vec3 v2, Vec4 color) {
    float signedArea = (v1.x - v0.x) * (v2.y - v0.y) - (v2.x - v0.x) * (v1.y - v0.y);
    if (renderer->settings->backfaceCulling) {
        if (signedArea <= 0.0f) {
            return;
        }
    } else if (fabsf(signedArea) < 1e-6f) {
        return;
    }

    // Sort corners from top to bottom: v0.y <= v1.y <= v2.y
    if (v0.y > v1.y) { Vec3 tmp = v0; v0 = v1; v1 = tmp; }
    if (v1.y > v2.y) { Vec3 tmp = v1; v1 = v2; v2 = tmp; }
    if (v0.y > v1.y) { Vec3 tmp = v0; v0 = v1; v1 = tmp; }

    float totalHeight = v2.y - v0.y;
    if (totalHeight < 1e-6f) {
        return;
    }

    int height = renderer->settings->height;
    int yStart = (int)ceilf(v0.y - 0.5f);
    int yEnd = (int)ceilf(v2.y - 0.5f) - 1;
    if (yStart < 0) yStart = 0;
    if (yEnd >= height) yEnd = height - 1;
    if (yStart > yEnd) {
        return;
    }

    float topHeight = v1.y - v0.y;
    float bottomHeight = v2.y - v1.y;

    for (int y = yStart; y <= yEnd; ++y) {
        float rowY = (float)y + 0.5f;
        float tLong = (rowY - v0.y) / totalHeight;
        Vec3 longEdge = V3Lerp(v0, tLong, v2);

        Vec3 shortEdge;
        if (rowY < v1.y) {
            if (topHeight < 1e-6f) {
                continue;
            }
            float tShort = (rowY - v0.y) / topHeight;
            shortEdge = V3Lerp(v0, tShort, v1);
        } else {
            if (bottomHeight < 1e-6f) {
                continue;
            }
            float tShort = (rowY - v1.y) / bottomHeight;
            shortEdge = V3Lerp(v1, tShort, v2);
        }

        DrawHorizontalSpan(renderer, y, longEdge.x, longEdge.z, shortEdge.x, shortEdge.z, color);
    }
}

// Replaces the screen with a grayscale depth map (closer = brighter, farther = darker, background = black).
// Ref: https://en.wikipedia.org/wiki/Depth_map
// Ref: https://learnopengl.com/Advanced-OpenGL/Depth-testing
void VisualizeZBuffer(Renderer *renderer) {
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
            float t = (range > 1e-5f) ? ((z - minZ) / range) : ((z + 1.0f) * 0.5f);
            float brightness = 1.0f - CLAMP(t, 0.0f, 1.0f);
            renderer->pixels[i] = (Vec4){brightness, brightness, brightness, 1.0f};
        }
    }
}

void DrawModelsSolid(Scene *scene, Renderer *renderer) {
    const RenderSettings *settings = renderer->settings;
    if (!settings->showSolid || renderer->zBuffer == NULL) {
        return;
    }

    int modelCount = arrlen(scene->models);
    for (int modelIndex = 0; modelIndex < modelCount; modelIndex++) {
        Model *m = &scene->models[modelIndex];
        if (m->hidden) {
            continue;
        }

        Mat4 modelToClip = getModelTransform(renderer->viewProj, m);
        ShadeContext shadeContext = MakeShadeContext(scene, m, settings->backfaceCulling);

        for (int faceIndex = 0; faceIndex < m->faceCount; faceIndex++) {
            TriangleFace *f = &m->faces[faceIndex];
            Vec3 a, b, c;
            if (!GetFaceVertices(m, f, &a, &b, &c)) {
                continue;
            }

            Vec4 aClip = M4MulV4(modelToClip, V3toV4(a));
            Vec4 bClip = M4MulV4(modelToClip, V3toV4(b));
            Vec4 cClip = M4MulV4(modelToClip, V3toV4(c));

            if (IsTriangleOutsideView(aClip, bClip, cClip)) {
                continue;
            }

            Vec4 clipped[4];
            int clippedCount = ClipTriangleNearPlane(aClip, bClip, cClip, clipped);
            if (clippedCount < 3) {
                continue;
            }

            Vec3 wA, wB, wC;
            TransformFaceToWorld(m, a, b, c, &wA, &wB, &wC);

            Vec4 faceColor;
            Vec3 wNA, wNB, wNC;
            if (!GetFaceWorldNormals(m, f, &wNA, &wNB, &wNC)) {
                // Fall back to using face normal
                wNA = wNB = wNC = CalcFaceNormal(wA, wB, wC);
            }
            switch (m->shadingMode) {
                case SHADING_GOURAUD:
                    // TODO: compute a color at each corner via ShadeGouraudVertex and blend it across the triangle
                    faceColor = ShadeFlat(&shadeContext, wA, wB, wC);
                    break;
                case SHADING_PHONG:
                    // TODO: blend world positions & normals across the triangle and call ShadePhongPixel at each pixel
                    faceColor = ShadeFlat(&shadeContext, wA, wB, wC);
                    break;
                case SHADING_FLAT:
                default:
                    faceColor = ShadeFlat(&shadeContext, wA, wB, wC);
                    break;
            }

            Vec3 screen0 = ClipToScreen(clipped[0], renderer);
            for (int k = 1; k < clippedCount - 1; ++k) {
                Vec3 screen1 = ClipToScreen(clipped[k], renderer);
                Vec3 screen2 = ClipToScreen(clipped[k + 1], renderer);
                DrawTriangleZ(renderer, screen0, screen1, screen2, faceColor);
            }
        }
    }
}
