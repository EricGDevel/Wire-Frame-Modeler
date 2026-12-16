#if !defined(WIREFRAME_HEADER)
#define WIREFRAME_HEADER

#include "renderer.h"

void bresenham(Renderer *renderer, const Vec2i p1, const Vec2i p2, const Vec4 color);
void DrawClipLine(Renderer *renderer, Vec4 p1, Vec4 p2, Vec4 color);
void Draw3DLine(Renderer *renderer, Mat4 projMat, Vec3 p1, Vec3 p2, Vec4 color);
void DrawCentredLine(Renderer *renderer, Mat4 projMat, Vec3 centre, Vec3 direction, float len, Vec4 color);

void DrawCameraPositions(Scene *scene, Renderer *renderer);
void DrawBoundingBox(Renderer *renderer, Mat4 viewProj, Model *m);
void DrawModelWireframes(Scene *scene, Renderer *renderer);

#endif // WIREFRAME_HEADER
