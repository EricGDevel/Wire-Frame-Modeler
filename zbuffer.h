#if !defined(ZBUFFER_HEADER)
#define ZBUFFER_HEADER

#include "renderer.h"

void ZBufferClear(Renderer *renderer);
void DrawModelsSolid(Scene *scene, Renderer *renderer);
void VisualizeZBuffer(Renderer *renderer);

#endif // ZBUFFER_HEADER
