#include "shading.h"

#include <math.h>
#include "stb_ds.h" // For dynamic arrays

ShadeVertex LerpShadeVertex(ShadeVertex a, float t, ShadeVertex b) {
    return (ShadeVertex){
        .clipPos = V4Lerp(a.clipPos, t, b.clipPos),
        .screenPos = V3Lerp(a.screenPos, t, b.screenPos),
        .worldPos = V3Lerp(a.worldPos, t, b.worldPos),
        .normal = V3Lerp(a.normal, t, b.normal),
        .color = V4Lerp(a.color, t, b.color),
    };
}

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

// Computes the lit color at a single world-space point (emissive + ambient + diffuse + specular)
// across all enabled scene lights, or a soft default headlight when no lights are in the scene.
// Ref: https://en.wikipedia.org/wiki/Phong_reflection_model
// Ref: https://en.wikipedia.org/wiki/Lambertian_reflectance
// Ref: https://learnopengl.com/Lighting/Basic-Lighting
Vec4 ShadePoint(const ShadeContext *context, Vec3 point, Vec3 normal) {
    const Scene *scene = context->scene;
    const Model *model = context->model;
    Vec3 n = normal;

    Vec3 viewDir = V3Normalize(V3Sub(context->camPos, point));
    if (!context->backfaceCulling && V3Dot(n, viewDir) < 0.0f) {
        n = V3Neg(n);
    }

    Vec3 color = model->material.emissiveColor;
    int lightCount = arrlen(scene->lights);
    if (lightCount == 0) {
        // Default headlight so models are clearly visible even before lights are added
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
                Vec3 lightDir = (light->type == LIGHT_POINT) ? V3Normalize(V3Sub(light->position, point))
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

// Computes one flat color for the whole triangle (a, b, c in world space) at its center.
Vec4 ShadeFlat(const ShadeContext *context, Vec3 a, Vec3 b, Vec3 c) {
    Vec3 n = V3Normalize(V3Cross(V3Sub(b, a), V3Sub(c, a)));
    Vec3 center = V3DivS(V3Add(V3Add(a, b), c), 3.0f);
    return ShadePoint(context, center, n);
}

Vec4 ShadeGouraudVertex(const ShadeContext *context, Vec3 vertexPos, Vec3 vertexNormal) {
    vertexNormal = V3Normalize(vertexNormal);
    return ShadePoint(context, vertexPos, vertexNormal);
}

Vec4 ShadePhongPixel(const ShadeContext *context, Vec3 pixelPos, Vec3 normal) {
    normal = V3Normalize(normal);
    return ShadePoint(context, pixelPos, normal);
}
