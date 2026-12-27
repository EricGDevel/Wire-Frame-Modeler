#include "scene/scene.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <raylib.h> // For PI
#include "stb_ds.h" // For dynamic arrays

Camera MakeDefaultCamera(void) {
    Camera cam = {};
    cam.Position = (Vec3){0.0f, 0.0f, 3.0f};
    cam.rotation = (Vec3){0.0f, 0.0f, 0.0f};
    cam.pType = PTPerspective;
    cam.fov = PI / 2; // 90 degrees in radians
    cam.target = (Vec3){0, 0, 0};
    cam.up = (Vec3){0, 1, 0};
    cam.zNear = 0.1f;
    cam.zFar = 100.0f;
    cam.left = -1.0f;
    cam.right = 1.0f;
    cam.bottom = -1.0f;
    cam.top = 1.0f;
    return cam;
}

LightSource MakeDefaultLight(LightType type) {
    LightSource light = {};
    light.type = type;
    light.position = (Vec3){2.0f, 3.0f, 3.0f};
    light.direction = (Vec3){0.0f, -1.0f, -1.0f};
    light.color = (Vec4){1.0f, 1.0f, 1.0f, 1.0f};
    light.intensity = (type == LIGHT_AMBIENT) ? 0.2f : 1.0f;
    light.enabled = true;
    return light;
}

static bool SceneHasModelName(const Scene *scene, const char *name) {
    int count = (int)arrlen(scene->models);
    for (int i = 0; i < count; ++i) {
        if (strcmp(scene->models[i].name, name) == 0) {
            return true;
        }
    }
    return false;
}

void AddModel(Scene *scene, Model model) {
    if (model.name[0] == '\0') {
        snprintf(model.name, sizeof(model.name), "Model");
    }
    if (SceneHasModelName(scene, model.name)) {
        char base[sizeof(model.name)];
        snprintf(base, sizeof(base), "%s", model.name);
        char candidate[sizeof(model.name)];
        for (int suffix = 2;; ++suffix) {
            snprintf(candidate, sizeof(candidate), "%.*s (%d)", (int)(sizeof(candidate) - 16), base, suffix);
            if (!SceneHasModelName(scene, candidate)) {
                snprintf(model.name, sizeof(model.name), "%s", candidate);
                break;
            }
        }
    }
    arrput(scene->models, model);
}

void RemoveModel(Scene *scene, int modelIndex) {
    if (modelIndex >= 0 && modelIndex < arrlen(scene->models)) {
        FreeModel(&scene->models[modelIndex]);
        arrdel(scene->models, modelIndex);
    }
}

void AddCamera(Scene *scene, Camera camera) { arrput(scene->cameras, camera); }

void RemoveCamera(Scene *scene, int cameraIndex) {
    if (arrlen(scene->cameras) > 1 && cameraIndex >= 0 && cameraIndex < arrlen(scene->cameras)) {
        arrdel(scene->cameras, cameraIndex);
    }
}

void AddLight(Scene *scene, LightSource light) { arrput(scene->lights, light); }

void RemoveLight(Scene *scene, int lightIndex) {
    if (lightIndex >= 0 && lightIndex < arrlen(scene->lights)) {
        arrdel(scene->lights, lightIndex);
    }
}

void FreeScene(Scene *scene) {
    for (int i = 0; i < arrlen(scene->models); ++i) {
        FreeModel(&scene->models[i]);
    }
    arrfree(scene->models);
    arrfree(scene->cameras);
    arrfree(scene->lights);
    scene->activeModelIndex = 0;
    scene->activeCameraIndex = 0;
    scene->activeLightIndex = 0;
}
