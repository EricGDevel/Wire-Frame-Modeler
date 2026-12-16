#if !defined(WIREFRAME_HEADER)
#define WIREFRAME_HEADER

#include "renderer.h"

void bresenham(Renderer *renderer, const Vec2i p1, const Vec2i p2, const Vec4 color);
void DrawNDCLine(Renderer *renderer, Vec3 p1Ndc, Vec3 p2Ndc, Vec4 color);
void DrawClipLine(Renderer *renderer, Vec4 p1, Vec4 p2, Vec4 color);
void Draw3DLine(Renderer *renderer, Mat4 projMat, Vec3 p1, Vec3 p2, Vec4 color);
void DrawCentredLine(Renderer *renderer, Mat4 projMat, Vec3 centre, Vec3 direction, float len, Vec4 color);

void DrawCameraPositions(Scene *scene, Renderer *renderer);
// Single-model overlay helpers
void DrawModelWireframe(Renderer *renderer, Mat4 projMat, const Model *m, Vec4 edgeColor);
void DrawBoundingBox(Renderer *renderer, Mat4 projMat, const Model *m);
void DrawModelVertexNormals(Renderer *renderer, Mat4 projMat, const Model *m);
void DrawModelFaceNormals(Renderer *renderer, Mat4 projMat, const Model *m);

// Single render pass for all enabled per-model overlays (wireframe, bounding box, normals)
void DrawModelOverlays(Scene *scene, Renderer *renderer);
bool liangBarskyClipper(Vec4 pnt0, Vec4 pnt1, Vec4 *clippedPoints);

#endif // WIREFRAME_HEADER
