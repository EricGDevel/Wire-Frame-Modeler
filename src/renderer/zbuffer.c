#include "renderer/zbuffer.h"
#include "renderer/effects.h"
#include "renderer/shading.h"

#include <math.h>
#include <stddef.h>
#include "math/math.h"
#include "stb_ds.h" // For dynamic arrays



//attempt to implement pseudocode
void scanLineZBuffer(Scene scene){
    //allocate the scene2d array
    Triangle2D* scene2d = //stbds or something
    scene2d = projectScene(scene);
}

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
    if (a.x < -a.w && b.x < -b.w && c.x < -c.w) {
        return true;
    }
    if (a.x > a.w && b.x > b.w && c.x > c.w) {
        return true;
    }
    if (a.y < -a.w && b.y < -b.w && c.y < -c.w) {
        return true;
    }
    if (a.y > a.w && b.y > b.w && c.y > c.w) {
        return true;
    }
    if (a.z < -a.w && b.z < -b.w && c.z < -c.w) {
        return true;
    }
    if (a.z > a.w && b.z > b.w && c.z > c.w) {
        return true;
    }
    return false;
}

// Cuts off any part of triangle (a, b, c) behind the camera's near plane (z + w >= 0) so we never divide by zero.
// Writes 0, 3, or 4 corners into out and returns how many were written.
// Ref: https://en.wikipedia.org/wiki/Sutherland%E2%80%93Hodgman_algorithm
// Ref: https://fabiensanglard.net/polygon_codec/clippingdocument/Clipping.pdf
static int ClipTriangleNearPlane(ShadeVertex a, ShadeVertex b, ShadeVertex c, ShadeVertex out[4]) {
    ShadeVertex corners[3] = {a, b, c};
    int count = 0;

    for (int i = 0; i < 3; ++i) {
        ShadeVertex curr = corners[i];
        ShadeVertex next = corners[(i + 1) % 3];
        float distCurr = curr.clipPos.z + curr.clipPos.w;
        float distNext = next.clipPos.z + next.clipPos.w;
        bool currInside = (distCurr >= 0.0f);
        bool nextInside = (distNext >= 0.0f);

        if (currInside) {
            out[count++] = curr;
        }
        if (currInside != nextInside) {
            float diff = distCurr - distNext;
            if (!IS_ZERO(diff)) {
                float t = distCurr / diff;
                out[count++] = LerpShadeVertex(curr, t, next);
            }
        }
    }
    return count;
}

// Draws one horizontal row of pixels at row y between left and right edge points, stepping depth z across the row.
// Ref: https://learn.microsoft.com/en-us/windows/win32/direct3d11/d3d10-graphics-programming-guide-rasterizer-stage-rules
// Ref: https://www.scratchapixel.com/lessons/3d-basic-rendering/rasterization-practical-implementation/rasterization-stage.html
static void DrawHorizontalSpan(Renderer *renderer, const ShadeContext *shadeContext, int y, ShadeVertex left,
                               ShadeVertex right) {
    if (left.screenPos.x > right.screenPos.x) {
        ShadeVertex tmp = left;
        left = right;
        right = tmp;
    }

    int width = renderer->settings->width;
    int xStart = (int)ceilf(left.screenPos.x - 0.5f);
    int xEnd = (int)ceilf(right.screenPos.x - 0.5f) - 1;
    if (xStart < 0) {
        xStart = 0;
    }
    if (xEnd >= width) {
        xEnd = width - 1;
    }
    if (xStart > xEnd) {
        return;
    }

    float dx = right.screenPos.x - left.screenPos.x;
    float zStep = !IS_ZERO(dx) ? ((right.screenPos.z - left.screenPos.z) / dx) : 0.0f;
    float z = left.screenPos.z + (((float)xStart + 0.5f) - left.screenPos.x) * zStep;
    int rowOffset = y * width;

    for (int x = xStart; x <= xEnd; ++x, z += zStep) {
        Vec4 color = left.color;
        switch (shadeContext->model->shadingMode) {
            case SHADING_GOURAUD: {
                float t = !IS_ZERO(dx) ? (((float)x + 0.5f - left.screenPos.x) / dx) : 0.0f;
                color = V4Lerp(left.color, t, right.color);
            } break;
            case SHADING_PHONG: {
                if (z < -1.0f || z > 1.0f || z >= renderer->zBuffer[rowOffset + x]) {
                    continue;
                }
                float t = !IS_ZERO(dx) ? (((float)x + 0.5f - left.screenPos.x) / dx) : 0.0f;
                ShadeVertex pixel = LerpShadeVertex(left, t, right);
                color = ShadePhongPixel(shadeContext, pixel.worldPos, pixel.normal);
            } break;
            case SHADING_FLAT:
            default: {
                color = left.color;
            } break;
        }
        PlotPixelZ(renderer, x, y, z, color);
    }
}

// Fills a screen-space triangle (v0, v1, v2) row by row using the Z-buffer.
// Ref: https://en.wikipedia.org/wiki/Scanline_rendering
// Ref: https://en.wikipedia.org/wiki/Back-face_culling
// Ref: https://www.scratchapixel.com/lessons/3d-basic-rendering/rasterization-practical-implementation/visibility-problem-depth-buffer-depth-interpolation.html
static void DrawTriangleZ(Renderer *renderer, const ShadeContext *shadeContext, ShadeVertex v0, ShadeVertex v1,
                          ShadeVertex v2) {
    float signedArea = (v1.screenPos.x - v0.screenPos.x) * (v2.screenPos.y - v0.screenPos.y) -
        (v2.screenPos.x - v0.screenPos.x) * (v1.screenPos.y - v0.screenPos.y);
    if (renderer->settings->backfaceCulling) {
        if (signedArea <= 0.0f) {
            return;
        }
    } else if (IS_ZERO(signedArea)) {
        return;
    }

    // Sort corners from top to bottom: v0.screenPos.y <= v1.screenPos.y <= v2.screenPos.y
    if (v0.screenPos.y > v1.screenPos.y) {
        ShadeVertex tmp = v0;
        v0 = v1;
        v1 = tmp;
    }
    if (v1.screenPos.y > v2.screenPos.y) {
        ShadeVertex tmp = v1;
        v1 = v2;
        v2 = tmp;
    }
    if (v0.screenPos.y > v1.screenPos.y) {
        ShadeVertex tmp = v0;
        v0 = v1;
        v1 = tmp;
    }

    float totalHeight = v2.screenPos.y - v0.screenPos.y;
    if (IS_ZERO(totalHeight)) {
        return;
    }

    int height = renderer->settings->height;
    int yStart = (int)ceilf(v0.screenPos.y - 0.5f);
    int yEnd = (int)ceilf(v2.screenPos.y - 0.5f) - 1;
    if (yStart < 0) {
        yStart = 0;
    }
    if (yEnd >= height) {
        yEnd = height - 1;
    }
    if (yStart > yEnd) {
        return;
    }

    float topHeight = v1.screenPos.y - v0.screenPos.y;
    float bottomHeight = v2.screenPos.y - v1.screenPos.y;

    for (int y = yStart; y <= yEnd; ++y) {
        float rowY = (float)y + 0.5f;
        float tLong = (rowY - v0.screenPos.y) / totalHeight;
        ShadeVertex longEdge = LerpShadeVertex(v0, tLong, v2);

        ShadeVertex shortEdge;
        if (rowY < v1.screenPos.y) {
            if (IS_ZERO(topHeight)) {
                continue;
            }
            float tShort = (rowY - v0.screenPos.y) / topHeight;
            shortEdge = LerpShadeVertex(v0, tShort, v1);
        } else {
            if (IS_ZERO(bottomHeight)) {
                continue;
            }
            float tShort = (rowY - v1.screenPos.y) / bottomHeight;
            shortEdge = LerpShadeVertex(v1, tShort, v2);
        }

        DrawHorizontalSpan(renderer, shadeContext, y, longEdge, shortEdge);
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
            if (z < minZ) {
                minZ = z;
            }
            if (z > maxZ) {
                maxZ = z;
            }
        }
    }

    float range = maxZ - minZ;
    for (int i = 0; i < pixelCount; ++i) {
        float z = renderer->zBuffer[i];
        if (!isfinite(z)) {
            renderer->pixels[i] = (Vec4){0.0f, 0.0f, 0.0f, 1.0f};
        } else {
            float t = !IS_ZERO(range) ? ((z - minZ) / range) : ((z + 1.0f) * 0.5f);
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

            Vec3 wA, wB, wC;
            TransformFaceToWorld(m, a, b, c, &wA, &wB, &wC);

            Vec3 wNA, wNB, wNC;
            GetFaceWorldNormals(m, f, &wNA, &wNB, &wNC);

            ShadeVertex vA = {.clipPos = aClip, .worldPos = wA, .normal = wNA};
            ShadeVertex vB = {.clipPos = bClip, .worldPos = wB, .normal = wNB};
            ShadeVertex vC = {.clipPos = cClip, .worldPos = wC, .normal = wNC};

            switch (m->shadingMode) {
                case SHADING_GOURAUD: {
                    vA.color = ShadeGouraudVertex(&shadeContext, wA, wNA);
                    vB.color = ShadeGouraudVertex(&shadeContext, wB, wNB);
                    vC.color = ShadeGouraudVertex(&shadeContext, wC, wNC);
                } break;
                case SHADING_PHONG: {
                    // worldPos and normal are interpolated per pixel in DrawHorizontalSpan
                } break;
                case SHADING_FLAT:
                default: {
                    Vec4 faceColor = ShadeFlat(&shadeContext, wA, wB, wC);
                    vA.color = vB.color = vC.color = faceColor;
                } break;
            }

            ShadeVertex clipped[4];
            int clippedCount = ClipTriangleNearPlane(vA, vB, vC, clipped);
            if (clippedCount < 3) {
                continue;
            }

            for (int k = 0; k < clippedCount; ++k) {
                clipped[k].screenPos = ClipToScreen(clipped[k].clipPos, renderer);
            }
            for (int k = 1; k < clippedCount - 1; ++k) {
                DrawTriangleZ(renderer, &shadeContext, clipped[0], clipped[k], clipped[k + 1]);
            }
        }
    }
}
