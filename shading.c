#include "shading.h"

#include <math.h>
#include "stb_ds.h" // For dynamic arrays

ShadeContext MakeShadeContext(const Scene *scene, const Model *model, bool backfaceCulling) {
    Vec3 camPos = (Vec3){0.0f, 0.0f, 3.0f};
    if (arrlen(scene->cameras) > 0 && scene->activeCameraIndex >= 0 &&
        scene->activeCameraIndex < arrlen(scene->cameras)) {
        camPos = scene->cameras[scene->activeCameraIndex].Position;
    }

    ShadeContext ctx = {
        .scene = scene,
        .model = model,
        .camPos = camPos,
        .backfaceCulling = backfaceCulling,
    };
    return ctx;
}

/**
 * Evaluates emissive, ambient, Lambertian diffuse, and Phong specular terms at a single world-space
 * point with surface normal n across all enabled scene lights (or a default directional headlight
 * when no lights exist in the scene).
 *
 * Algorithm: Phong reflection model (Bui Tuong Phong, 1975) with Lambertian cosine diffuse reflectance.
 *
 * References:
 * - https://en.wikipedia.org/wiki/Phong_reflection_model
 * - https://en.wikipedia.org/wiki/Lambertian_reflectance
 * - https://learnopengl.com/Lighting/Basic-Lighting
 */
Vec4 ShadePoint(const ShadeContext *ctx, Vec3 worldPos, Vec3 normal) {
    const Scene *scene = ctx->scene;
    const Model *model = ctx->model;
    Vec3 n = normal;

    Vec3 viewDir = V3Normalize(V3Sub(ctx->camPos, worldPos));
    if (!ctx->backfaceCulling && V3Dot(n, viewDir) < 0.0f) {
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
                Vec3 lightDir = (light->type == LIGHT_POINT) ? V3Normalize(V3Sub(light->position, worldPos))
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
 * Computes a single flat-shaded RGBA color for a world-space triangle (wA, wB, wC) at its centroid.
 */
Vec4 ShadeFlat(const ShadeContext *ctx, Vec3 wA, Vec3 wB, Vec3 wC) {
    Vec3 n = V3Normalize(V3Cross(V3Sub(wB, wA), V3Sub(wC, wA)));
    Vec3 center = V3DivS(V3Add(V3Add(wA, wB), wC), 3.0f);
    return ShadePoint(ctx, center, n);
}

Vec4 ShadeGouraudVertex(const ShadeContext *ctx, Vec3 worldPos, Vec3 vertexNormal) {
    // TODO: implement Gouraud per-vertex shading
    (void)worldPos;
    (void)vertexNormal;
    Vec3 d = ctx->model->material.diffuseColor;
    return (Vec4){d.r, d.g, d.b, 1.0f};
}

Vec4 ShadePhongFragment(const ShadeContext *ctx, Vec3 worldPos, Vec3 interpNormal) {
    // TODO: implement Phong per-pixel shading
    (void)worldPos;
    (void)interpNormal;
    Vec3 d = ctx->model->material.diffuseColor;
    return (Vec4){d.r, d.g, d.b, 1.0f};
}
