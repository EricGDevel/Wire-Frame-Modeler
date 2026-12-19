#if !defined(SCENE_HEADER)
#define SCENE_HEADER

#include "scene/model.h"
#include "math/math.h"

typedef enum {
    PTPerspective = 0,
    PTOrthographic = 1,
} ProjectionType;

typedef struct Camera {
    Vec3 Position;
    Vec3 rotation;
    ProjectionType pType;
    Vec3 target;
    Vec3 up;

    // FoV in Radians
    float fov, zNear, zFar;
    float left, right, bottom, top;
} Camera;

typedef enum {
    LIGHT_AMBIENT = 0,
    LIGHT_POINT = 1,
    LIGHT_PARALLEL = 2,

    LIGHT_TYPE_COUNT,
} LightType;

typedef struct LightSource {
    LightType type;
    Vec3 position;
    Vec3 direction;
    Vec4 color;
    float intensity;
    bool enabled;
} LightSource;

typedef struct Scene {
    Model *models;
    Camera *cameras;
    LightSource *lights;

    int activeModelIndex;
    int activeCameraIndex;
    int activeLightIndex;

    bool advanceTime;
    float step;
} Scene;

Camera MakeDefaultCamera(void);
LightSource MakeDefaultLight(LightType type);
void AddModel(Scene *scene, Model model);
void RemoveModel(Scene *scene, int modelIndex);
void AddCamera(Scene *scene, Camera camera);
void RemoveCamera(Scene *scene, int cameraIndex);
void AddLight(Scene *scene, LightSource light);
void RemoveLight(Scene *scene, int lightIndex);
void FreeScene(Scene *scene);

#endif // SCENE_HEADER
