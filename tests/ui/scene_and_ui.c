#include "../test_common.h"

#include <raygui.h>

#include "scene/scene.h"
#include "renderer/renderer.h"
#include "ui/interface.h"

static void TestSceneModelManagement(void) {
    Scene scene = {};

    Model m0 = MakePrimativeCube();
    m0.position = (Vec3){1.0f, 0.0f, 0.0f};
    Model m1 = MakePrimativeCube();
    m1.position = (Vec3){2.0f, 0.0f, 0.0f};
    Model m2 = MakePrimativeCube();
    m2.position = (Vec3){3.0f, 0.0f, 0.0f};

    AddModel(&scene, m0);
    AddModel(&scene, m1);
    AddModel(&scene, m2);
    EXPECT_INT("AddModel: count == 3", arrlen(scene.models), 3);
    EXPECT_TRUE("AddModel: first Cube named 'Cube'", strcmp(scene.models[0].name, "Cube") == 0);
    EXPECT_TRUE("AddModel: second Cube named 'Cube (2)'", strcmp(scene.models[1].name, "Cube (2)") == 0);
    EXPECT_TRUE("AddModel: third Cube named 'Cube (3)'", strcmp(scene.models[2].name, "Cube (3)") == 0);

    // FormatModelName extracts Title Case basename without .obj suffix
    char formatted[64] = {0};
    FormatModelName("/path/to/my_cool-monkey.OBJ", formatted, sizeof(formatted));
    EXPECT_TRUE("FormatModelName: Title Case basename without .obj", strcmp(formatted, "My Cool Monkey") == 0);
    FormatModelName("models/monkey.obj", formatted, sizeof(formatted));
    EXPECT_TRUE("FormatModelName: monkey.obj -> Monkey", strcmp(formatted, "Monkey") == 0);

    // Out-of-bounds removals should be ignored safely
    RemoveModel(&scene, -1);
    RemoveModel(&scene, 99);
    EXPECT_INT("RemoveModel out-of-bounds ignored", arrlen(scene.models), 3);

    // Remove middle model (m1: 'Cube (2)'), adding another Cube reuses 'Cube (2)'
    RemoveModel(&scene, 1);
    EXPECT_INT("RemoveModel middle: count == 2", arrlen(scene.models), 2);
    EXPECT_VEC3("RemoveModel middle: models[0] is m0", scene.models[0].position, ((Vec3){1.0f, 0.0f, 0.0f}));
    EXPECT_VEC3("RemoveModel middle: models[1] is m2", scene.models[1].position, ((Vec3){3.0f, 0.0f, 0.0f}));

    AddModel(&scene, MakePrimativeCube());
    EXPECT_TRUE("AddModel: reuses freed duplicate suffix 'Cube (2)'", strcmp(scene.models[2].name, "Cube (2)") == 0);
    RemoveModel(&scene, 2);

    RemoveModel(&scene, 1);
    RemoveModel(&scene, 0);
    EXPECT_INT("RemoveModel all: count == 0", arrlen(scene.models), 0);
    arrfree(scene.models);
}

static void TestSceneCameraManagement(void) {
    Scene scene = {};

    Camera c0 = MakeDefaultCamera();
    c0.Position = (Vec3){0.0f, 0.0f, 1.0f};
    AddCamera(&scene, c0);
    EXPECT_INT("AddCamera: count == 1", arrlen(scene.cameras), 1);

    // Guard: cannot delete the last remaining camera
    RemoveCamera(&scene, 0);
    EXPECT_INT("RemoveCamera guards last remaining camera (count stays 1)", arrlen(scene.cameras), 1);

    Camera c1 = MakeDefaultCamera();
    c1.Position = (Vec3){0.0f, 0.0f, 2.0f};
    Camera c2 = MakeDefaultCamera();
    c2.Position = (Vec3){0.0f, 0.0f, 3.0f};
    AddCamera(&scene, c1);
    AddCamera(&scene, c2);
    EXPECT_INT("AddCamera: count == 3", arrlen(scene.cameras), 3);

    // Out-of-bounds removals ignored
    RemoveCamera(&scene, -1);
    RemoveCamera(&scene, 10);
    EXPECT_INT("RemoveCamera out-of-bounds ignored", arrlen(scene.cameras), 3);

    // Remove first camera (c0)
    RemoveCamera(&scene, 0);
    EXPECT_INT("RemoveCamera valid: count == 2", arrlen(scene.cameras), 2);
    EXPECT_VEC3("Remaining camera[0] is c1", scene.cameras[0].Position, ((Vec3){0.0f, 0.0f, 2.0f}));
    EXPECT_VEC3("Remaining camera[1] is c2", scene.cameras[1].Position, ((Vec3){0.0f, 0.0f, 3.0f}));

    arrfree(scene.cameras);
}

static void TestSceneLightManagement(void) {
    Scene scene = {};

    LightSource l0 = MakeDefaultLight(LIGHT_AMBIENT);
    LightSource l1 = MakeDefaultLight(LIGHT_POINT);
    l1.position = (Vec3){1.0f, 2.0f, 3.0f};
    LightSource l2 = MakeDefaultLight(LIGHT_PARALLEL);
    l2.direction = (Vec3){0.0f, -1.0f, 0.0f};

    AddLight(&scene, l0);
    AddLight(&scene, l1);
    AddLight(&scene, l2);
    EXPECT_INT("AddLight: count == 3", arrlen(scene.lights), 3);

    // Out-of-bounds removals ignored
    RemoveLight(&scene, -1);
    RemoveLight(&scene, 10);
    EXPECT_INT("RemoveLight out-of-bounds ignored", arrlen(scene.lights), 3);

    // Remove middle light (l1)
    RemoveLight(&scene, 1);
    EXPECT_INT("RemoveLight middle: count == 2", arrlen(scene.lights), 2);
    EXPECT_INT("Remaining light[0] is LIGHT_AMBIENT", scene.lights[0].type, LIGHT_AMBIENT);
    EXPECT_INT("Remaining light[1] is LIGHT_PARALLEL", scene.lights[1].type, LIGHT_PARALLEL);

    // Removing all lights is allowed
    RemoveLight(&scene, 1);
    RemoveLight(&scene, 0);
    EXPECT_INT("RemoveLight all: count == 0", arrlen(scene.lights), 0);

    arrfree(scene.lights);
}

static void TestColorConversions(void) {
    Color c = {255, 128, 0, 255};
    Vec4 v = V4FromColor(c);
    EXPECT_FLOAT("V4FromColor.r", v.r, 1.0f);
    EXPECT_FLOAT("V4FromColor.g", v.g, 128.0f / 255.0f);
    EXPECT_FLOAT("V4FromColor.b", v.b, 0.0f);
    EXPECT_FLOAT("V4FromColor.a", v.a, 1.0f);

    Color roundTrip = ColorFromV4((Vec4){1.0f, 0.0f, 1.0f, 1.0f});
    EXPECT_INT("ColorFromV4.r == 255", roundTrip.r, 255);
    EXPECT_INT("ColorFromV4.g == 0", roundTrip.g, 0);
    EXPECT_INT("ColorFromV4.b == 255", roundTrip.b, 255);
    EXPECT_INT("ColorFromV4.a == 255", roundTrip.a, 255);
}

static void TestFocusCameraAndTransformDelta(void) {
    Camera cam = MakeDefaultCamera();
    cam.Position = (Vec3){0.0f, 0.0f, 3.0f};
    cam.rotation = (Vec3){0.5f, -0.5f, 0.2f};

    // Focusing from (0, 0, 3) onto (0, 0, 0) looks straight down -Z -> rotation (0, 0, 0), target (0, 0, 0), up (0, 1, 0)
    FocusCameraOnPoint(&cam, (Vec3){0.0f, 0.0f, 0.0f});
    EXPECT_VEC3("FocusCameraOnPoint along -Z gives rotation (0,0,0)", cam.rotation, ((Vec3){0.0f, 0.0f, 0.0f}));
    EXPECT_VEC3("FocusCameraOnPoint sets cam.target", cam.target, ((Vec3){0.0f, 0.0f, 0.0f}));
    EXPECT_VEC3("FocusCameraOnPoint along -Z sets cam.up == (0,1,0)", cam.up, ((Vec3){0.0f, 1.0f, 0.0f}));

    // Focusing onto same position as camera should be a no-op (no NaN)
    cam.rotation = (Vec3){0.1f, 0.2f, 0.3f};
    FocusCameraOnPoint(&cam, cam.Position);
    EXPECT_VEC3("FocusCameraOnPoint on camera's own position is a safe no-op", cam.rotation,
                ((Vec3){0.1f, 0.2f, 0.3f}));

    // Focusing from (0, 0, 3) onto (0, 3, 3) looks straight up +Y -> pitch = +pi/2
    FocusCameraOnPoint(&cam, (Vec3){0.0f, 3.0f, 3.0f});
    EXPECT_FLOAT("FocusCameraOnPoint along +Y gives pitch +pi/2", cam.rotation.x, PI_F / 2.0f);

    // TransformDeltaByCamera: world mode vs camera-relative mode
    Vec3 delta = {1.0f, 2.0f, -3.0f};
    cam.rotation = (Vec3){0.7f, -1.2f, 0.4f};
    EXPECT_VEC3("TransformDeltaByCamera (relativeToCamera=false) preserves world delta",
                TransformDeltaByCamera(delta, &cam, false), delta);

    cam.rotation = (Vec3){0.0f, 0.0f, 0.0f};
    EXPECT_VEC3("TransformDeltaByCamera (identity camera) preserves delta", TransformDeltaByCamera(delta, &cam, true),
                delta);

    cam.rotation = (Vec3){0.0f, PI_F / 2.0f, 0.0f};
    Vec3 rotated = TransformDeltaByCamera((Vec3){1.0f, 0.0f, 0.0f}, &cam, true);
    EXPECT_FLOAT("TransformDeltaByCamera preserves vector length", V3Length(rotated), 1.0f);

    // Camera-relative forward (-Z) when yawed +90 deg around Y points along -X
    Vec3 forwardYawed = TransformDeltaByCamera((Vec3){0.0f, 0.0f, -1.0f}, &cam, true);
    EXPECT_VEC3("TransformDeltaByCamera forward (-Z) yawed +90 deg points along -X", forwardYawed,
                ((Vec3){-1.0f, 0.0f, 0.0f}));

    // TransformDeltaByRotation: pitched +90 deg around X turns forward (-Z) into +Y
    Vec3 pitchedForward = TransformDeltaByRotation((Vec3){0.0f, 0.0f, -1.0f}, (Vec3){PI_F / 2.0f, 0.0f, 0.0f}, true);
    EXPECT_VEC3("TransformDeltaByRotation forward (-Z) pitched +90 deg points along +Y", pitchedForward,
                ((Vec3){0.0f, 1.0f, 0.0f}));
    EXPECT_VEC3("TransformDeltaByRotation (localSpace=false) preserves world delta",
                TransformDeltaByRotation(delta, (Vec3){PI_F / 2.0f, PI_F / 2.0f, 0.0f}, false), delta);
}

static void TestFreeScene(void) {
    Scene scene = {};
    AddModel(&scene, MakePrimativeCube());
    AddCamera(&scene, MakeDefaultCamera());
    AddLight(&scene, MakeDefaultLight(LIGHT_POINT));
    scene.activeModelIndex = 1;
    scene.activeCameraIndex = 1;
    scene.activeLightIndex = 1;

    FreeScene(&scene);
    EXPECT_TRUE("FreeScene frees models array", scene.models == NULL);
    EXPECT_TRUE("FreeScene frees cameras array", scene.cameras == NULL);
    EXPECT_TRUE("FreeScene frees lights array", scene.lights == NULL);
    EXPECT_INT("FreeScene resets activeModelIndex", scene.activeModelIndex, 0);
}

int main(void) {
    SetTraceLogLevel(LOG_ERROR);
    PrintSuiteHeader("Running Scene, RenderSettings & UI Helper Unit Tests");

    TestSceneModelManagement();
    TestSceneCameraManagement();
    TestSceneLightManagement();
    TestColorConversions();
    TestFocusCameraAndTransformDelta();
    TestFreeScene();

    return TestSummary();
}
