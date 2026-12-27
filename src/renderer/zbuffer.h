#if !defined(ZBUFFER_HEADER)
#define ZBUFFER_HEADER

#include "renderer/renderer.h"

void ZBufferClear(Renderer *renderer);
void PlotPixelZ(Renderer *renderer, int x, int y, float z, Vec4 color);
void DrawModelsSolid(Scene *scene, Renderer *renderer);
void VisualizeZBuffer(Renderer *renderer);

typedef struct {
  Vec2 a, b, c;
} Triangle2D;

#endif // ZBUFFER_HEADER
