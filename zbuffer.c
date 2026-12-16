#include "zbuffer.h"
#include "effects.h"
#include <math.h>
#include <stddef.h>
#include "math.h"
#include "stb_ds.h" // For dynamic arrays

void ZBufferClear(Renderer *renderer) {
    if (renderer->zBuffer == NULL) {
        return;
    }
    int pixelCount = renderer->settings->width * renderer->settings->height;
    for (int i = 0; i < pixelCount; ++i) {
        renderer->zBuffer[i] = INFINITY;
    }
}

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
static inline void PlotPixelZ(Renderer *renderer, int x, int y, float z, Vec4 color) {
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
        if(renderer->settings->enableFog){
            color = V3toV4(fog(renderer, idx, color));
        }
        renderer->pixels[idx] = color;
    }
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

    for (int x = xStart; x <= xEnd; ++x) {
        PlotPixelZ(renderer, x, y, z, color);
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
            float norm = (range > 1e-5f) ? ((z - minZ) / range) : ((z + 1.0f) * 0.5f);
            float intensity = 1.0f - CLAMP(norm, 0.0f, 1.0f);
            renderer->pixels[i] = (Vec4){intensity, intensity, intensity, 1.0f};
        }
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
