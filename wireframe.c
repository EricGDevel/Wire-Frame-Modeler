#include "wireframe.h"

#include <stddef.h>
#include <stdlib.h>
#include "math.h"
#include "stb_ds.h" // For dynamic arrays

#define CAMPLUS_FORWARD_LEN 0.6f
#define CAMPLUS_UP_LEN 0.3f
#define CAMPLUS_RIGHT_LEN 0.3f

// Muted pastel Blender-style axis colors (X=Right red, Y=Up green, Z=Forward blue)
static const Vec4 CAM_AXIS_RIGHT_COLOR = {0.84f, 0.56f, 0.58f, 1.0f}; // Dusty rose
static const Vec4 CAM_AXIS_UP_COLOR = {0.58f, 0.78f, 0.64f, 1.0f}; // Soft sage
static const Vec4 CAM_AXIS_FORWARD_COLOR = {0.56f, 0.70f, 0.86f, 1.0f}; // Powder periwinkle

/**
 * Generalized integer Bresenham line drawer between screen-space endpoints p1 and p2 (xy = pixels, z = NDC depth).
 * When depthTest is true, linearly interpolates NDC depth with a small constant bias against renderer->zBuffer
 * (so wireframe edges coplanar with solid triangles remain visible without overwriting the Z-buffer).
 */
static void DrawLineInternal(Renderer *renderer, Vec3 p1, Vec3 p2, Vec4 color, bool depthTest) {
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

    int err = dx - dy;
    float dz = (steps > 0) ? ((p2.z - p1.z) / (float)steps) : 0.0f;
    float z = p1.z;
    for (int i = 0; i <= steps; ++i) {
        if (x0 >= 0 && x0 < width && y0 >= 0 && y0 < height) {
            if (!depthTest) {
                renderer->pixels[y0 * width + x0] = color;
            } else {
                int idx = y0 * width + x0;
                if (z >= -1.0f && z <= 1.0f && (z - depthBias) <= renderer->zBuffer[idx]) {
                    renderer->pixels[idx] = color;
                }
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

void bresenham(Renderer *renderer, const Vec2i p1, const Vec2i p2, const Vec4 color) {
    DrawLineInternal(renderer, (Vec3){(float)p1.x, (float)p1.y, 0.0f}, (Vec3){(float)p2.x, (float)p2.y, 0.0f}, color,
                     false);
}

void DrawNDCLine(Renderer *renderer, Vec3 p1Ndc, Vec3 p2Ndc, Vec4 color) {
    bool depthTest = renderer->settings->showSolid && renderer->zBuffer != NULL;
    DrawLineInternal(renderer, NDCToScreen(p1Ndc, renderer), NDCToScreen(p2Ndc, renderer), color, depthTest);
}

void DrawClipLine(Renderer *renderer, Vec4 p1, Vec4 p2, Vec4 color) {
    if (renderer->settings->enableLineClipping) {
        Vec4 clipped[2];
        if (liangBarskyClipper(p1, p2, clipped)) {
            DrawNDCLine(renderer, ClipToNDC(clipped[0]), ClipToNDC(clipped[1]), color);
        }
    } else if (IsClipPointVisible(p1) && IsClipPointVisible(p2)) {
        DrawNDCLine(renderer, ClipToNDC(p1), ClipToNDC(p2), color);
    }
}

void Draw3DLine(Renderer *renderer, Mat4 projMat, Vec3 p1, Vec3 p2, Vec4 color) {
    Vec4 p1Clip = M4MulV4(projMat, V3toV4(p1));
    Vec4 p2Clip = M4MulV4(projMat, V3toV4(p2));
    DrawClipLine(renderer, p1Clip, p2Clip, color);
}

void DrawCentredLine(Renderer *renderer, Mat4 projMat, Vec3 centre, Vec3 direction, float len, Vec4 color) {
    Vec3 half = V3MulS(V3Normalize(direction), len / 2);
    Vec3 p0 = V3Add(centre, half), p1 = V3Sub(centre, half);
    Draw3DLine(renderer, projMat, p0, p1, color);
}

void DrawCameraPositions(Scene *scene, Renderer *renderer) {
    Mat4 worldToClip = renderer->viewProj;
    int cameraCount = (int)arrlen(scene->cameras);

    for (int i = 0; i < cameraCount; ++i) {
        if (i == scene->activeCameraIndex) {
            continue;
        }

        const Camera *cam = &scene->cameras[i];
        Vec3 pos = cam->Position;
        Vec3 up = V3Normalize(cam->up);
        Vec3 forward = V3Normalize(V3Sub(cam->target, pos));
        Vec3 right = V3Cross(forward, up);

        Draw3DLine(renderer, worldToClip, pos, V3Add(pos, V3MulS(forward, CAMPLUS_FORWARD_LEN)),
                   CAM_AXIS_FORWARD_COLOR);
        Draw3DLine(renderer, worldToClip, pos, V3Add(pos, V3MulS(up, CAMPLUS_UP_LEN)), CAM_AXIS_UP_COLOR);
        Draw3DLine(renderer, worldToClip, pos, V3Add(pos, V3MulS(right, CAMPLUS_RIGHT_LEN)), CAM_AXIS_RIGHT_COLOR);
    }
}

void DrawBoundingBox(Renderer *renderer, Mat4 projMat, const Model *m) {
    // Draw all 12 cube edges using a 3-bit corner bitmask (1 bit per axis: 0 = min, 1 = max).
    // Only draw an edge along an axis when its bit is 0 (0 -> 1) so each edge is drawn once.
    for (unsigned int i = 0; i < (1u << 3); i++) {
        Vec3 startVertex = m->minBound;
        for (int bit = 0; bit < 3; bit++) {
            if (i & (1u << bit)) {
                startVertex.values[bit] = m->maxBound.values[bit];
            }
        }
        for (int axis = 0; axis < 3; axis++) {
            if (i & (1u << axis)) {
                continue;
            }
            Vec3 endVertex = startVertex;
            endVertex.values[axis] = m->maxBound.values[axis];
            Draw3DLine(renderer, projMat, startVertex, endVertex, renderer->settings->boundingBoxColor);
        }
    }
}

// Fetches the 3 local-space corners of a face (1-based OBJ indices). Returns false if any index is out of range.
static bool GetFaceVertices(const Model *m, const TriangleFace *f, Vec3 *a, Vec3 *b, Vec3 *c) {
    int aIndex = f->a.v, bIndex = f->b.v, cIndex = f->c.v;
    if (aIndex == 0 || bIndex == 0 || cIndex == 0 ||
        aIndex > m->vertexCount || bIndex > m->vertexCount || cIndex > m->vertexCount) {
        return false;
    }
    *a = m->vertices[aIndex - 1];
    *b = m->vertices[bIndex - 1];
    *c = m->vertices[cIndex - 1];
    return true;
}

void DrawModelWireframe(Renderer *renderer, Mat4 projMat, const Model *m, Vec4 edgeColor) {
    for (int faceIndex = 0; faceIndex < m->faceCount; faceIndex++) {
        Vec3 a, b, c;
        if (!GetFaceVertices(m, &m->faces[faceIndex], &a, &b, &c)) {
            continue;
        }
        Vec4 a4 = M4MulV4(projMat, V3toV4(a));
        Vec4 b4 = M4MulV4(projMat, V3toV4(b));
        Vec4 c4 = M4MulV4(projMat, V3toV4(c));

        // Draw visible wireframe lines
        DrawClipLine(renderer, a4, b4, edgeColor);
        DrawClipLine(renderer, b4, c4, edgeColor);
        DrawClipLine(renderer, a4, c4, edgeColor);
    }
}

void DrawModelVertexNormals(Renderer *renderer, Mat4 projMat, const Model *m) {
    // TODO: draw vertex normals using settings->normalLength and settings->vertexNormalColor
    (void)renderer;
    (void)projMat;
    (void)m;
}

void DrawModelFaceNormals(Renderer *renderer, const Model *m) {
    Mat4 modelMat = m->modelTransform;
    float normalLength = renderer->settings->normalLength;
    Vec4 color = renderer->settings->faceNormalColor;

    for (int faceIndex = 0; faceIndex < m->faceCount; faceIndex++) {
        Vec3 a, b, c;
        if (!GetFaceVertices(m, &m->faces[faceIndex], &a, &b, &c)) {
            continue;
        }

        Vec3 wA = M4MulV3(modelMat, a);
        Vec3 wB = M4MulV3(modelMat, b);
        Vec3 wC = M4MulV3(modelMat, c);

        Vec3 faceCenter = CalcFaceCenter(wA, wB, wC);
        Vec3 faceNormal = CalcFaceNormal(wA, wB, wC);
        Vec3 normalEnd = V3Add(faceCenter, V3MulS(faceNormal, normalLength));

        Draw3DLine(renderer, renderer->viewProj, faceCenter, normalEnd, color);
    }
}

void DrawModelOverlays(Scene *scene, Renderer *renderer) {
    const RenderSettings *settings = renderer->settings;
    int modelLength = arrlen(scene->models);
    for (int modelIndex = 0; modelIndex < modelLength; modelIndex++) {
        const Model *m = &scene->models[modelIndex];
        if (m->hidden) {
            continue;
        }

        bool drawWireframe = settings->showWireframe;
        bool drawBBox = settings->showBoundingBox || m->showBoundingBox;
        bool drawVNorm = m->showVertexNormals;
        bool drawFNorm = m->showFaceNormals;
        if (!drawWireframe && !drawBBox && !drawVNorm && !drawFNorm) {
            continue;
        }

        if (drawWireframe || drawBBox || drawVNorm) {
            Mat4 projMat = getModelTransform(renderer->viewProj, m);
            if (drawWireframe) {
                Vec4 edgeColor =
                    (modelIndex == scene->activeModelIndex) ? settings->activeModelColor : settings->wireframeColor;
                DrawModelWireframe(renderer, projMat, m, edgeColor);
            }
            if (drawBBox) {
                DrawBoundingBox(renderer, projMat, m);
            }
            if (drawVNorm) {
                DrawModelVertexNormals(renderer, projMat, m);
            }
        }
        if (drawFNorm) {
            DrawModelFaceNormals(renderer, m);
        }
    }
}

/**
 * Clips a homogeneous clip-space line segment [pnt0, pnt1] against the 6 frustum planes
 * (-w <= x, y, z <= w) using the 4D Liang-Barsky algorithm before perspective division.
 * Writes the clipped endpoints to clippedPoints[0..1] and returns true if visible.
 */
bool liangBarskyClipper(Vec4 pnt0, Vec4 pnt1, Vec4 *clippedPoints) {
    Vec4 delta = V4Sub(pnt1, pnt0);

    float p[6] = {
        -delta.w - delta.x, // left:   x >= -w
         delta.x - delta.w, // right:  x <=  w
        -delta.w - delta.y, // bottom: y >= -w
         delta.y - delta.w, // top:    y <=  w
        -delta.w - delta.z, // near:   z >= -w
         delta.z - delta.w, // far:    z <=  w
    };

    float q[6] = {
        pnt0.x + pnt0.w,
        pnt0.w - pnt0.x,
        pnt0.y + pnt0.w,
        pnt0.w - pnt0.y,
        pnt0.z + pnt0.w,
        pnt0.w - pnt0.z,
    };

    float u1 = 0.0f;
    float u2 = 1.0f;
    for (int i = 0; i < 6; i++) {
        if (fabsf(p[i]) < EPSILON) {
            if (q[i] < 0.0f) {
                return false;
            }
        } else {
            float r = q[i] / p[i];
            if (p[i] < 0.0f) {
                u1 = MAX(u1, r);
            } else {
                u2 = MIN(u2, r);
            }
        }
    }

    if (u1 > u2) {
        return false;
    }

    Vec4 clippedStart = V4Add(pnt0, V4MulS(delta, u1));
    Vec4 clippedEnd = V4Add(pnt0, V4MulS(delta, u2));
    if (clippedStart.w <= EPSILON || clippedEnd.w <= EPSILON) {
        return false;
    }

    clippedPoints[0] = clippedStart;
    clippedPoints[1] = clippedEnd;
    return true;
}
