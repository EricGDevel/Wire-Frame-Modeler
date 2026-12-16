#if !defined(SHADING_HEADER)
#define SHADING_HEADER

#include "scene.h"
#include "math.h"

/**
 * Per-model shading state built once per model in DrawModelsSolid and passed into shading functions.
 */
typedef struct ShadeContext {
    const Scene *scene;
    const Model *model;
    Vec3 camPos;
    bool backfaceCulling;
} ShadeContext;

/**
 * Per-vertex attributes carried through clipping and rasterization for Flat, Gouraud, and Phong shading.
 */
typedef struct ShadeVertex {
    Vec4 clipPos;
    Vec3 worldPos;
    Vec3 normal;
    Vec4 color; // Used by Flat (constant) and Gouraud (per-vertex evaluated color)
} ShadeVertex;

// Builds a ShadeContext for the given model and active scene camera.
ShadeContext MakeShadeContext(const Scene *scene, const Model *model, bool backfaceCulling);

// Evaluates the Phong reflection model (emissive + ambient + diffuse + specular) at a world-space point.
Vec4 ShadePoint(const ShadeContext *ctx, Vec3 worldPos, Vec3 normal);

// Flat shading: evaluates lighting once per triangle at its centroid using the geometric face normal.
Vec4 ShadeFlat(const ShadeContext *ctx, Vec3 wA, Vec3 wB, Vec3 wC);

// Gouraud shading: evaluates lighting at a single vertex using its world-space normal.
Vec4 ShadeGouraudVertex(const ShadeContext *ctx, Vec3 worldPos, Vec3 vertexNormal);

// Phong shading: evaluates lighting per pixel using the interpolated world position and normal.
Vec4 ShadePhongFragment(const ShadeContext *ctx, Vec3 worldPos, Vec3 interpNormal);

#endif // SHADING_HEADER
