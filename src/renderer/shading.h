#if !defined(SHADING_HEADER)
#define SHADING_HEADER

#include "scene/scene.h"
#include "math/math.h"

// Shared lighting info for one model, created once per model before drawing its triangles.
typedef struct ShadeContext {
    const Scene *scene;
    const Model *model;
    Vec3 camPos;
    bool backfaceCulling;
} ShadeContext;

// Data stored for each corner of a triangle as it gets clipped and drawn.
typedef struct ShadeVertex {
    Vec4 clipPos;
    Vec3 screenPos; // Screen-space (x, y) in pixels and z in NDC [-1, 1], filled after clipping
    Vec3 worldPos;
    Vec3 normal;
    Vec4 color; // Used by Flat (one color for the whole triangle) and Gouraud (one color per corner)
} ShadeVertex;

// Blends all fields of two ShadeVertex structs by fraction t in [0, 1].
ShadeVertex LerpShadeVertex(ShadeVertex a, float t, ShadeVertex b);

// Collects the scene, model, active camera position, and backface-culling flag for shading.
ShadeContext MakeShadeContext(const Scene *scene, const Model *model, bool backfaceCulling);

// Computes the lit color at a single 3D point in world space using all enabled lights.
Vec4 ShadePoint(const ShadeContext *context, Vec3 point, Vec3 normal);

// Flat shading: computes one color for the whole triangle at its center.
Vec4 ShadeFlat(const ShadeContext *context, Vec3 a, Vec3 b, Vec3 c);

// Gouraud shading: computes the lit color at one corner of a triangle.
Vec4 ShadeGouraudVertex(const ShadeContext *context, Vec3 vertexPos, Vec3 vertexNormal);

// Phong shading: computes the lit color at a single pixel using its blended position and normal.
Vec4 ShadePhongPixel(const ShadeContext *context, Vec3 pixelPos, Vec3 normal);

#endif // SHADING_HEADER
