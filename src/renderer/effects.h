#if !defined(EFFECTS_HEADER)
#define EFFECTS_HEADER

#include "math/math.h"
#include "renderer/renderer.h"

float NDCToWorldDepth(float zNdc, const Camera *cam);
Vec4 fog(Renderer *renderer, int idx, Vec4 modelColor);

#endif // EFFECTS_HEADER
