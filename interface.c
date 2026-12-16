#include "interface.h"

#include <stdio.h>
#include <string.h>
#include <stb_ds.h>

#define RAYGUI_IMPLEMENTATION
#include <raygui.h>

#define GUI_WINDOW_FILE_DIALOG_IMPLEMENTATION
#include <gui_window_file_dialog.h> // For file dialogs

// enums
typedef enum FileDialogOperaion {
    FILE_DIALOG_LOAD_MODEL = 1,
} FileDialogOperaion;

//
// Provided helper functions
//
static Rectangle IntBox(int *value, bool *editMode, bool *dragging, char *textValue, int textValueCap, float *left,
                        int uiTop) {
    Rectangle rect = (Rectangle){*left, uiTop, 40, 16};
    *left += rect.width + 2;

    bool mouseInRect = CheckCollisionPointRec(GetMousePosition(), rect);

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        *editMode = !GuiIsLocked() && mouseInRect;
        *dragging = *editMode;
    }
    if (IsKeyReleased(KEY_ENTER)) {
        *editMode = false;
    }

    if (*dragging) {
        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            Vector2 delta = GetMouseDelta();

            if (IsKeyDown(KEY_LEFT_SHIFT)) {
                delta.y *= 10;
            }
            *value -= (int)(delta.y / 2.f);

            snprintf(textValue, textValueCap, "%i", *value);
        } else {
            *dragging = false;
            if (!mouseInRect) {
                *editMode = false;
            }
        }
    }

    if (!(*editMode)) {
        snprintf(textValue, textValueCap, "%i", *value);
    } else {
        if (IsKeyPressed(KEY_BACKSPACE) && (IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL))) {
            memset(textValue, '\0', textValueCap);
        }
    }

    GuiValueBoxInt(rect, NULL, textValue, textValueCap, value, *editMode);

    return rect;
}

static Rectangle FloatBox(float *value, bool *editMode, bool *dragging, char *textValue, int textValueCap, float *left,
                          float uiTop) {
    Rectangle rect = (Rectangle){*left, uiTop, 40, 16};
    *left += rect.width + 2;

    bool mouseInRect = CheckCollisionPointRec(GetMousePosition(), rect);

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        *editMode = !GuiIsLocked() && mouseInRect;
        *dragging = *editMode;
    }
    if (IsKeyReleased(KEY_ENTER)) {
        *editMode = false;
    }

    if (*dragging) {
        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            Vector2 delta = GetMouseDelta();

            if (IsKeyDown(KEY_LEFT_SHIFT)) {
                delta.y *= 10;
            }
            *value -= delta.y * 0.01f;

            snprintf(textValue, textValueCap, "%2.2f", *value);
        } else {
            *dragging = false;
            if (!mouseInRect) {
                *editMode = false;
            }
        }
    }

    if (!(*editMode)) {
        snprintf(textValue, textValueCap, "%2.2f", *value);
    } else {
        if (IsKeyPressed(KEY_BACKSPACE) && (IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL))) {
            memset(textValue, '\0', textValueCap);
        }
    }
    GuiValueBoxFloat(rect, NULL, textValue, textValueCap, value, *editMode);

    return rect;
}

// Macros for adding float/int edit boxes that can be changed by dragging up/down with the mouse,
// or manually with the keyboard. The 'left' parameter is automatically incremented with the box width.
// The reason those are macros and not functions, is that the statet of the box needs to stay persistant,
// and the macros are copied into place by the preprocessors so each static variable here has it's own
// place in memory and not collide with other boxes data.
#define BOX_FLOAT(x, left, top, tip)                                                                                   \
    do {                                                                                                               \
        float *value = x;                                                                                              \
        int boxId = boxCounter++;                                                                                      \
        static bool dragging = false;                                                                                  \
        bool editMode = (boxId == activeBoxId);                                                                        \
        if (activateBox && editMode) {                                                                                 \
            activateBox = false;                                                                                       \
        }                                                                                                              \
        bool guiLocked = editMode && GuiIsLocked();                                                                    \
        if (guiLocked)                                                                                                 \
            GuiUnlock();                                                                                               \
                                                                                                                       \
        static char textValue[RAYGUI_VALUEBOX_MAX_CHARS + 1] = {0};                                                    \
        Rectangle rect = FloatBox(value, &editMode, &dragging, textValue, sizeof(textValue), left, top);               \
        if (editMode) {                                                                                                \
            activeBoxId = boxId;                                                                                       \
            GuiLock();                                                                                                 \
        } else if (boxId == activeBoxId) {                                                                             \
            activeBoxId = -1;                                                                                          \
        }                                                                                                              \
        if (!GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), rect)) {                                      \
            tooltip = tip;                                                                                             \
        }                                                                                                              \
        if (guiLocked)                                                                                                 \
            GuiLock();                                                                                                 \
    } while (0)

#define BOX_FLOAT_CLAMP0(x, left, top, tip)                                                                            \
    do {                                                                                                               \
        BOX_FLOAT(x, left, top, tip);                                                                                  \
        *x = MAX(*x, 0.f);                                                                                             \
    } while (0)

#define BOX_FLOAT_CLAMP01(x, left, top, tip)                                                                           \
    do {                                                                                                               \
        BOX_FLOAT(x, left, top, tip);                                                                                  \
        *x = CLAMP(*x, 0.f, 1.f);                                                                                      \
    } while (0)

#define BOX_INT(x, left, top, tip)                                                                                     \
    do {                                                                                                               \
        int *value = x;                                                                                                \
        int boxId = boxCounter++;                                                                                      \
        static bool dragging = false;                                                                                  \
        bool editMode = (boxId == activeBoxId);                                                                        \
        if (activateBox && editMode) {                                                                                 \
            activateBox = false;                                                                                       \
        }                                                                                                              \
        bool guiLocked = editMode && GuiIsLocked();                                                                    \
        if (guiLocked)                                                                                                 \
            GuiUnlock();                                                                                               \
                                                                                                                       \
        static char textValue[RAYGUI_VALUEBOX_MAX_CHARS + 1] = {0};                                                    \
        Rectangle rect = IntBox(value, &editMode, &dragging, textValue, sizeof(textValue), left, top);                 \
        if (editMode) {                                                                                                \
            activeBoxId = boxId;                                                                                       \
            GuiLock();                                                                                                 \
        } else if (boxId == activeBoxId) {                                                                             \
            activeBoxId = -1;                                                                                          \
        }                                                                                                              \
        if (!GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), rect)) {                                      \
            tooltip = tip;                                                                                             \
        }                                                                                                              \
        if (guiLocked)                                                                                                 \
            GuiLock();                                                                                                 \
    } while (0)

#define BOX_INT_CLAMP(x, min, max, left, top, tip)                                                                     \
    do {                                                                                                               \
        BOX_INT(x, left, top, tip);                                                                                    \
        *x = CLAMP(*x, min, max);                                                                                      \
    } while (0)

static void Tooltip(const char *label, int x, int y) {
    GuiSetTooltip(label);
    GuiEnableTooltip();
    int width = GuiGetTextWidth(label);
    int height = GuiGetStyle(DEFAULT, TEXT_SIZE);
    int textAlign = GuiGetStyle(DEFAULT, TEXT_ALIGNMENT_VERTICAL);

    GuiSetStyle(DEFAULT, TEXT_ALIGNMENT_VERTICAL, TEXT_ALIGN_CENTER);
    GuiTooltip((Rectangle){x, y, width, height});
    GuiSetStyle(DEFAULT, TEXT_ALIGNMENT_VERTICAL, textAlign);
    GuiDisableTooltip();
}

// Helper: Recompute camera target and up vectors from Position and Euler rotation
static void SyncCameraVectorsFromRotation(Camera *cam) {
    if (!cam) {
        return;
    }
    float dist = V3Length(V3Sub(cam->target, cam->Position));
    if (dist < EPSILON) {
        dist = 3.0f;
    }
    Mat3 basis = GetRotationM3(cam->rotation);
    Vec3 forward = M3MulV3(basis, (Vec3){0.0f, 0.0f, -1.0f});
    Vec3 up = M3MulV3(basis, (Vec3){0.0f, 1.0f, 0.0f});
    cam->target = V3Add(cam->Position, V3MulS(forward, dist));
    cam->up = V3Normalize(up);
}

// Helper: Aim camera target, up, and Euler angles (pitch = rotation.x, yaw = rotation.y) at targetPos
void FocusCameraOnPoint(Camera *cam, Vec3 targetPos) {
    if (!cam) {
        return;
    }
    Vec3 dir = V3Sub(targetPos, cam->Position);
    float dist = V3Length(dir);
    if (dist < EPSILON) {
        return;
    }
    cam->target = targetPos;
    dir = V3DivS(dir, dist);

    // Standard camera looking down -Z at rotation (0, 0, 0):
    // yaw around Y, pitch around X
    cam->rotation.x = asinf(CLAMP(dir.y, -1.0f, 1.0f));
    cam->rotation.y = atan2f(-dir.x, -dir.z);
    cam->rotation.z = 0.0f;

    Mat3 basis = GetRotationM3(cam->rotation);
    cam->up = V3Normalize(M3MulV3(basis, (Vec3){0.0f, 1.0f, 0.0f}));
}

// Helper: Transform a local movement delta into camera-relative world axes if relativeToCamera is enabled
Vec3 TransformDeltaByCamera(Vec3 localDelta, const Camera *cam, bool relativeToCamera) {
    if (!relativeToCamera || !cam) {
        return localDelta;
    }
    Mat3 camBasis = GetRotationM3(cam->rotation);
    return M3MulV3(camBasis, localDelta);
}
// Helper functions end

//
// Handling controls and creating the GUI
//
void CreateInterface(RenderSettings *settings, Scene *scene) {
    static bool styleInitialized = false;
    if (!styleInitialized) {
        GuiSetStyle(DEFAULT, BACKGROUND_COLOR, 0xf2f4f7ff);
        GuiSetStyle(DEFAULT, BASE_COLOR_NORMAL, 0xe4e8eeff);
        GuiSetStyle(DEFAULT, BORDER_COLOR_NORMAL, 0xb8c2ceff);
        GuiSetStyle(DEFAULT, TEXT_COLOR_NORMAL, 0x2e3440ff);
        GuiSetStyle(DEFAULT, BASE_COLOR_FOCUSED, 0xd4e2ecff);
        GuiSetStyle(DEFAULT, BORDER_COLOR_FOCUSED, 0x7b9bb8ff);
        GuiSetStyle(DEFAULT, TEXT_COLOR_FOCUSED, 0x243447ff);
        GuiSetStyle(DEFAULT, BASE_COLOR_PRESSED, 0xb8d4c8ff);
        GuiSetStyle(DEFAULT, BORDER_COLOR_PRESSED, 0x6b9a87ff);
        GuiSetStyle(DEFAULT, TEXT_COLOR_PRESSED, 0x1e332bff);
        GuiSetStyle(DEFAULT, LINE_COLOR, 0x7c8a99ff);
        styleInitialized = true;
    }

    static bool showInterface = true;
    static bool controlActiveModel = false; // false = control active camera (default), true = control active model
    static bool relativeToCamera = false; // false = World coordinates, true = Relative to active camera

    // Ensure at least one camera exists
    if (arrlen(scene->cameras) == 0) {
        AddCamera(scene, MakeDefaultCamera());
        scene->activeCameraIndex = 0;
    }
    if (scene->activeCameraIndex < 0 || scene->activeCameraIndex >= arrlen(scene->cameras)) {
        scene->activeCameraIndex = 0;
    }

    // Ensure at least one model exists
    if (arrlen(scene->models) == 0) {
        AddModel(scene, MakePrimativeCube());
    }
    if (scene->activeModelIndex < 0 || scene->activeModelIndex >= arrlen(scene->models)) {
        scene->activeModelIndex = 0;
    }

    // File dialog should lock all other UI elements if it's active, so we need to initialize it first
    static GuiWindowFileDialogState fileDialogState = {};
    static FileDialogOperaion fileDialogOperation = -1;

    static Vec4 *colorPickerValue = NULL;
    static Vec3 *colorPickerValue3 = NULL;
    static int colorPickerX = 0, colorPickerY = 0;

    static int activeBoxId = -1;
    int boxCounter = 0;
    bool activateBox = false;

    int margin = 12;
    int uiLeft = margin, uiTop = margin;
    int uiWidth = 400, uiHeight = settings->height - 2 * margin;
    int iconButtonSize = 24;
    Rectangle uiRect = (Rectangle){uiLeft, uiTop, uiWidth, uiHeight};

    if (fileDialogState.windowActive || colorPickerValue != NULL || colorPickerValue3 != NULL) {
        GuiLock();
    }
    if (!GuiIsLocked()) { // General keyboard & mouse controls
        if (IsKeyPressed(KEY_TAB)) {
            activateBox = true;
            if (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)) {
                activeBoxId -= 1;
            } else {
                activeBoxId += 1;
            }
        }

        if (IsKeyPressed(KEY_ESCAPE)) {
            activeBoxId = -1;
            activateBox = false;
        }

        if (activeBoxId == -1) {
            // Not currently editing a UI box, handle scene related key bindings
            if (IsKeyPressed(KEY_GRAVE)) {
                showInterface = !showInterface;
            }
            if (IsKeyPressed(KEY_M)) {
                controlActiveModel = !controlActiveModel;
            }
            if (IsKeyPressed(KEY_G)) {
                relativeToCamera = !relativeToCamera;
            }

            Camera *activeCam = (arrlen(scene->cameras) > 0) ? &scene->cameras[scene->activeCameraIndex] : NULL;
            Model *activeMod = (arrlen(scene->models) > 0 && scene->activeModelIndex >= 0 &&
                                scene->activeModelIndex < arrlen(scene->models))
                ? &scene->models[scene->activeModelIndex]
                : NULL;

            Vec3 *targetPos = NULL;
            Vec3 *targetRot = NULL;
            if (controlActiveModel && activeMod != NULL) {
                targetPos = &activeMod->position;
                targetRot = &activeMod->rotation;
            } else if (!controlActiveModel && activeCam != NULL) {
                targetPos = &activeCam->Position;
                targetRot = &activeCam->rotation;
            }

            // Focus shortcut (F key)
            if (IsKeyPressed(KEY_F) && activeCam != NULL && activeMod != NULL) {
                FocusCameraOnPoint(activeCam, activeMod->position);
            }

            if (targetPos != NULL && targetRot != NULL) {
                Vec3 prevModPos = activeMod ? activeMod->position : (Vec3){0};
                Vec3 prevModRot = activeMod ? activeMod->rotation : (Vec3){0};
                Vec3 prevModScale = activeMod ? activeMod->scale : (Vec3){0};

                float dt = GetFrameTime();
                if (dt <= 0.0f) {
                    dt = 1.0f / 60.0f;
                }
                float speedMult = (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)) ? 3.0f : 1.0f;
                float moveStep = (scene->step > 0.0f ? scene->step : 1.0f) * speedMult * dt;
                float rotStep = (scene->step > 0.0f ? scene->step : 1.0f) * speedMult * dt;

                // Keyboard translation: WASD + Space (up) + Ctrl (down)
                Vec3 moveDelta = {0.0f, 0.0f, 0.0f};
                if (IsKeyDown(KEY_D)) {
                    moveDelta.x += moveStep;
                }
                if (IsKeyDown(KEY_A)) {
                    moveDelta.x -= moveStep;
                }
                if (IsKeyDown(KEY_SPACE)) {
                    moveDelta.y += moveStep;
                }
                if (IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL)) {
                    moveDelta.y -= moveStep;
                }
                if (IsKeyDown(KEY_W)) {
                    moveDelta.z -= moveStep;
                }
                if (IsKeyDown(KEY_S)) {
                    moveDelta.z += moveStep;
                }

                if (V3LengthSquared(moveDelta) > EPSILON) {
                    Vec3 worldDelta = TransformDeltaByCamera(moveDelta, activeCam, relativeToCamera);
                    *targetPos = V3Add(*targetPos, worldDelta);
                    if (!controlActiveModel && activeCam != NULL) {
                        activeCam->target = V3Add(activeCam->target, worldDelta);
                    }
                }

                // Q = rotate anticlockwise, E = rotate clockwise
                // Left/Right arrows = yaw left/right
                Vec3 rotDelta = {0.0f, 0.0f, 0.0f};
                if (IsKeyDown(KEY_UP)) {
                    rotDelta.x -= rotStep;
                }
                if (IsKeyDown(KEY_DOWN)) {
                    rotDelta.x += rotStep;
                }
                if (IsKeyDown(KEY_LEFT)) {
                    rotDelta.y += rotStep;
                }
                if (IsKeyDown(KEY_RIGHT)) {
                    rotDelta.y -= rotStep;
                }
                if (IsKeyDown(KEY_Q)) {
                    rotDelta.z += rotStep; // Anticlockwise
                }
                if (IsKeyDown(KEY_E)) {
                    rotDelta.z -= rotStep; // Clockwise
                }

                if (V3LengthSquared(rotDelta) > EPSILON) {
                    Vec3 worldRotDelta = TransformDeltaByCamera(rotDelta, activeCam, relativeToCamera);
                    *targetRot = V3Add(*targetRot, worldRotDelta);
                    if (!controlActiveModel && activeCam != NULL) {
                        SyncCameraVectorsFromRotation(activeCam);
                    }
                }

                // Zoom: '+' (KEY_EQUAL / KEY_KP_ADD) and '-' (KEY_MINUS / KEY_KP_SUBTRACT)
                bool zoomIn = IsKeyDown(KEY_EQUAL) || IsKeyDown(KEY_KP_ADD);
                bool zoomOut = IsKeyDown(KEY_MINUS) || IsKeyDown(KEY_KP_SUBTRACT);
                if (zoomIn || zoomOut) {
                    float zoomDir = zoomIn ? 1.0f : -1.0f;
                    float zoomFactor = 1.0f + zoomDir * moveStep;
                    if (zoomFactor < 0.01f) {
                        zoomFactor = 0.01f;
                    }

                    if (controlActiveModel && activeMod != NULL) {
                        activeMod->scale = V3MulS(activeMod->scale, zoomFactor);
                    } else if (!controlActiveModel && activeCam != NULL) {
                        if (activeCam->pType == PTPerspective) {
                            activeCam->fov = CLAMP(activeCam->fov / zoomFactor, 0.05f, 3.0f);
                        } else {
                            activeCam->left /= zoomFactor;
                            activeCam->right /= zoomFactor;
                            activeCam->bottom /= zoomFactor;
                            activeCam->top /= zoomFactor;
                        }
                    }
                }

                // Mouse viewport controls (when cursor is outside the UI panel)
                bool mouseInUi = showInterface && CheckCollisionPointRec(GetMousePosition(), uiRect);
                bool mouseInToggle = CheckCollisionPointRec(GetMousePosition(), (Rectangle){0, 0, 20, 20});
                if (!mouseInUi && !mouseInToggle) {
                    Vector2 mouseDelta = GetMouseDelta();
                    float stepScale = (scene->step > 0.0f ? scene->step : 1.0f);
                    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT) && (mouseDelta.x != 0.0f || mouseDelta.y != 0.0f)) {
                        Vec3 dragMove = {mouseDelta.x * 0.01f * stepScale, -mouseDelta.y * 0.01f * stepScale, 0.0f};
                        Vec3 worldDelta = TransformDeltaByCamera(dragMove, activeCam, relativeToCamera);
                        *targetPos = V3Add(*targetPos, worldDelta);
                        if (!controlActiveModel && activeCam != NULL) {
                            activeCam->target = V3Add(activeCam->target, worldDelta);
                        }
                    }
                    if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT) && (mouseDelta.x != 0.0f || mouseDelta.y != 0.0f)) {
                        Vec3 dragRot = {-mouseDelta.y * 0.01f, -mouseDelta.x * 0.01f, 0.0f};
                        *targetRot = V3Add(*targetRot, TransformDeltaByCamera(dragRot, activeCam, relativeToCamera));
                        if (!controlActiveModel && activeCam != NULL) {
                            SyncCameraVectorsFromRotation(activeCam);
                        }
                    }
                    float wheel = GetMouseWheelMove();
                    if (wheel != 0.0f) {
                        Vec3 wheelMove = {0.0f, 0.0f, -wheel * 0.25f * stepScale};
                        Vec3 worldDelta = TransformDeltaByCamera(wheelMove, activeCam, relativeToCamera);
                        *targetPos = V3Add(*targetPos, worldDelta);
                        if (!controlActiveModel && activeCam != NULL) {
                            activeCam->target = V3Add(activeCam->target, worldDelta);
                        }
                    }
                }

                if (controlActiveModel && activeMod != NULL &&
                    (!V3Eq(prevModPos, activeMod->position) || !V3Eq(prevModRot, activeMod->rotation) ||
                     !V3Eq(prevModScale, activeMod->scale))) {
                    activeMod->modelTransform = CalcModelTransform(activeMod);
                }
            }
        } else {
            GuiLock();
        }
    }

    // See raygui.h, specifically GuiIconName enum to see what icons are available
    const char *label = GuiIconText(showInterface ? ICON_EYE_ON : ICON_EYE_OFF, NULL);
    GuiToggle((Rectangle){0, 0, 20, 20}, label, &showInterface);

    if (!showInterface) {
        return;
    }

    const char *tooltip = NULL;
    {
        Color background = GetColor(GuiGetStyle(DEFAULT, BACKGROUND_COLOR));
        background.a = 235;
        DrawRectangleRec(uiRect, background);
        GuiGroupBox(uiRect, "Controls");
        uiLeft += margin;
        uiTop += margin;
    }


    //
    // Start the actual GUI
    //
    {
        float left = uiLeft;
        {
            const char *label = GuiIconText(scene->advanceTime ? ICON_PLAYER_PAUSE : ICON_PLAYER_PLAY, NULL);
            Rectangle rect = (Rectangle){left, uiTop, iconButtonSize, iconButtonSize};
            left += iconButtonSize + 2;

            if (!GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), rect)) {
                tooltip = "Advance time";
            }

            if (GuiButton(rect, label)) {
                scene->advanceTime = !scene->advanceTime;
            }
        }
        {
            const char *label = NULL;
            switch (settings->renderingMethod) {
                case RENDERING_METHOD_SOFTWARE: {
                    label = GuiIconText(ICON_PENCIL_BIG, NULL);
                } break;
                case RENDERING_METHOD_OPENGL: {
                    label = GuiIconText(ICON_CPU, NULL);
                } break;
                case RENDERING_METHOD_RAYTRACING: {
                    label = GuiIconText(ICON_LASER, NULL);
                } break;
                case RENDERING_METHOD_COUNT: { /* this case is here only to disable a compiler warning */
                } break;
            }
            Rectangle rect = (Rectangle){left, uiTop, iconButtonSize, iconButtonSize};
            left += iconButtonSize + 2;

            if (!GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), rect)) {
                switch (settings->renderingMethod) {
                    case RENDERING_METHOD_SOFTWARE: {
                        tooltip = "Switch to OpenGL rendering";
                    } break;
                    case RENDERING_METHOD_OPENGL: {
                        tooltip = "Switch to raytracing";
                    } break;
                    case RENDERING_METHOD_RAYTRACING: {
                        tooltip = "Switch to software rendering";
                    } break;
                    case RENDERING_METHOD_COUNT: { /* this case is here only to disable a compiler warning */
                    } break;
                }
            }

            if (GuiButton(rect, label)) {
                settings->renderingMethod += 1;
                settings->renderingMethod %= RENDERING_METHOD_COUNT;
            }
        }
        {
            Rectangle rect = (Rectangle){left, uiTop, iconButtonSize, iconButtonSize};
            left += iconButtonSize + 2;

            if (!GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), rect)) {
                tooltip = "Background color";
            }

            if (GuiButton(rect, GuiIconText(ICON_COLOR_BUCKET, NULL))) {
                colorPickerValue = &settings->backgroundColor;
                colorPickerValue3 = NULL;
                colorPickerX = left + 8;
                colorPickerY = uiTop + 8;
            }
            GuiDrawRectangle(rect, 3, ColorFromV4(settings->backgroundColor), BLANK);
        }
        {
            Rectangle rect = (Rectangle){left, uiTop, iconButtonSize, iconButtonSize};
            left += iconButtonSize + 2;

            if (!GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), rect)) {
                tooltip = "Wireframe color";
            }

            if (GuiButton(rect, GuiIconText(ICON_BRUSH_CLASSIC, NULL))) {
                colorPickerValue = &settings->wireframeColor;
                colorPickerValue3 = NULL;
                colorPickerX = left + 8;
                colorPickerY = uiTop + 8;
            }
            GuiDrawRectangle(rect, 3, ColorFromV4(settings->wireframeColor), BLANK);
        }
        {
            Rectangle rect = (Rectangle){left, uiTop, iconButtonSize, iconButtonSize};
            left += iconButtonSize + 2;

            if (!GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), rect)) {
                tooltip = settings->showDebugLayer ? "Hide debug layer" : "Show debug layer";
            }

            GuiToggle(rect, GuiIconText(ICON_LAYERS2, NULL), &settings->showDebugLayer);
        }
        {
            Rectangle rect = (Rectangle){left, uiTop, iconButtonSize, iconButtonSize};
            left += iconButtonSize + 2;

            if (!GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), rect)) {
                tooltip = relativeToCamera ? "Movement: Relative to Active Camera (Shortcut: G)"
                                           : "Movement: World Coordinates (Shortcut: G)";
            }

            GuiToggle(rect, GuiIconText(relativeToCamera ? ICON_CAMERA : ICON_BOX_GRID, NULL), &relativeToCamera);
        }

        BOX_FLOAT(&scene->step, &left, uiTop + 4, "Set the step size when moving with WASD");
        {
            Rectangle ppRect = (Rectangle){left, uiTop + 4, 14, 14};
            GuiCheckBox(ppRect, "Show Problem Pixel", &settings->showProblem);
            left += 128;
        }
        if (settings->showProblem) {
            BOX_INT(&settings->problemX, &left, uiTop + 4, "Problem Pixel X");
            BOX_INT(&settings->problemY, &left, uiTop + 4, "Problem Pixel Y");
        }
    }
    uiTop += iconButtonSize + margin;

    // ========================================================================
    // MODEL CONTROLS
    // ========================================================================
    static bool showModelControls = true;
    {
        Rectangle rect = (Rectangle){uiLeft - margin / 2, uiTop + margin / 2, margin, margin};
        GuiCheckBox(rect, NULL, &showModelControls);

        GuiLine((Rectangle){uiLeft + margin, uiTop + margin, uiWidth - margin * 2, 0}, "Model Controls");
        uiTop += 2 * margin;
    }

    if (showModelControls) {
        {
            float left = uiLeft + margin;
            int right = uiRect.x + uiRect.width - margin;
            {
                const char *label = GuiIconText(ICON_FOLDER_FILE_OPEN, "Open OBJ");
                Rectangle rect = (Rectangle){left, uiTop, margin + GuiGetTextWidth(label), 2 * margin};
                left += rect.width + 2;

                if (GuiButton(rect, label)) {
                    const char *modelDir = TextFormat("%s" PATH_SEPERATOR "models", GetApplicationDirectory());
                    fileDialogState = InitGuiWindowFileDialog(modelDir);
                    fileDialogState.windowActive = true;
                    strcpy(fileDialogState.filterExt, "obj");

                    fileDialogOperation = FILE_DIALOG_LOAD_MODEL;
                }
            }
            {
                Rectangle rect = (Rectangle){right - iconButtonSize, uiTop, iconButtonSize, iconButtonSize};
                right -= iconButtonSize + 2;

                if (!GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), rect)) {
                    tooltip = "Control active model (Shortcut: M) - WASD/Space/Ctrl, QE/Arrows, Drag";
                }

                GuiToggle(rect, GuiIconText(ICON_PLAYER, NULL), &controlActiveModel);
            }

            // Primitives
            {
                Rectangle rect = (Rectangle){left, uiTop, 2 * margin, 2 * margin};
                left += rect.width + 2;

                if (!GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), rect)) {
                    tooltip = "Add Cube";
                }
                if (GuiButton(rect, GuiIconText(ICON_CUBE, NULL))) {
                    Model primitive = MakePrimativeCube();
                    AddModel(scene, primitive);
                    scene->activeModelIndex = arrlen(scene->models) - 1;
                }
            }
            {
                Rectangle rect = (Rectangle){left, uiTop, 2 * margin, 2 * margin};
                left += rect.width + 2;

                if (!GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), rect)) {
                    tooltip = "Add Sphere";
                }
                if (GuiButton(rect, GuiIconText(ICON_SPHERE, NULL))) {
                    Model primitive = MakePrimativeSphere();
                    AddModel(scene, primitive);
                    scene->activeModelIndex = arrlen(scene->models) - 1;
                }
            }
        }
        uiTop += 2 * margin + margin / 2;

        { // Transform controls for the active model
            Model dummyModel = {};
            dummyModel.scale = (Vec3){1.0f, 1.0f, 1.0f};
            Model *activeModel = NULL;
            static bool lock = false;

            if (0 < arrlen(scene->models) && 0 <= scene->activeModelIndex &&
                scene->activeModelIndex < arrlen(scene->models)) {
                activeModel = &scene->models[scene->activeModelIndex];
                lock = false;
            } else {
                activeModel = &dummyModel;
                lock = !GuiIsLocked();
            }
            if (lock) {
                GuiLock();
            }

            float rowHeight = 18;
            float controlTop = uiTop;
            Vec3 prevModPos = activeModel->position;
            Vec3 prevModRot = activeModel->rotation;
            Vec3 prevModScale = activeModel->scale;

            { // Position row
                float left = uiLeft + margin;
                const char *label = "position: ";
                Rectangle rect = (Rectangle){left, uiTop, 80, 16};
                GuiDrawText(label, rect, TEXT_ALIGN_LEFT, GetColor(GuiGetStyle(DEFAULT, TEXT)));
                left += rect.width + 2;

                BOX_FLOAT(&activeModel->position.x, &left, uiTop, "Model Position X");
                BOX_FLOAT(&activeModel->position.y, &left, uiTop, "Model Position Y");
                BOX_FLOAT(&activeModel->position.z, &left, uiTop, "Model Position Z");
                uiTop += rowHeight;
            }
            { // Rotation row
                float left = uiLeft + margin;
                const char *label = "rotation: ";
                Rectangle rect = (Rectangle){left, uiTop, 80, 16};
                GuiDrawText(label, rect, TEXT_ALIGN_LEFT, GetColor(GuiGetStyle(DEFAULT, TEXT)));
                left += rect.width + 2;

                BOX_FLOAT(&activeModel->rotation.x, &left, uiTop, "Model Rotation X (rad)");
                BOX_FLOAT(&activeModel->rotation.y, &left, uiTop, "Model Rotation Y (rad)");
                BOX_FLOAT(&activeModel->rotation.z, &left, uiTop, "Model Rotation Z (rad)");
                uiTop += rowHeight;
            }
            { // Scale row (with Uniform Scale lock)
                static bool uniformScale = false;
                float left = uiLeft + margin;
                const char *label = "scale: ";
                Rectangle rect = (Rectangle){left, uiTop, 80, 16};
                GuiDrawText(label, rect, TEXT_ALIGN_LEFT, GetColor(GuiGetStyle(DEFAULT, TEXT)));
                left += rect.width + 2;

                BOX_FLOAT(&activeModel->scale.x, &left, uiTop, "Model Scale X");
                BOX_FLOAT(&activeModel->scale.y, &left, uiTop, "Model Scale Y");
                BOX_FLOAT(&activeModel->scale.z, &left, uiTop, "Model Scale Z");

                left += 6;
                GuiCheckBox((Rectangle){left, uiTop + 1, 14, 14}, "Uniform", &uniformScale);

                if (uniformScale) {
                    if (activeModel->scale.x != prevModScale.x) {
                        activeModel->scale.y = activeModel->scale.z = activeModel->scale.x;
                    } else if (activeModel->scale.y != prevModScale.y) {
                        activeModel->scale.x = activeModel->scale.z = activeModel->scale.y;
                    } else if (activeModel->scale.z != prevModScale.z) {
                        activeModel->scale.x = activeModel->scale.y = activeModel->scale.z;
                    }
                }
                uiTop += rowHeight;
            }
            { // Shading mode row
                float left = uiLeft + margin;
                Rectangle rect = (Rectangle){left, uiTop, 80, 16};
                GuiDrawText("shading: ", rect, TEXT_ALIGN_LEFT, GetColor(GuiGetStyle(DEFAULT, TEXT)));
                left += rect.width + 2;

                static const char *shadingNames[SHADING_MODE_COUNT] = {
                    [SHADING_FLAT] = "Flat",
                    [SHADING_GOURAUD] = "Gouraud",
                    [SHADING_PHONG] = "Phong",
                };
                static const char *shadingTips[SHADING_MODE_COUNT] = {
                    [SHADING_FLAT] = "Flat shading (per-face lighting)",
                    [SHADING_GOURAUD] = "Gouraud shading (per-vertex lighting)",
                    [SHADING_PHONG] = "Phong shading (per-pixel lighting)",
                };
                for (int m = 0; m < SHADING_MODE_COUNT; ++m) {
                    Rectangle modeRect = (Rectangle){left, uiTop, 64, 16};
                    bool isSelected = (activeModel->shadingMode == (ShadingMode)m);
                    bool toggled = isSelected;
                    if (!GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), modeRect)) {
                        tooltip = shadingTips[m];
                    }
                    GuiToggle(modeRect, shadingNames[m], &toggled);
                    if (toggled && !isSelected) {
                        activeModel->shadingMode = (ShadingMode)m;
                    }
                    left += modeRect.width + 4;
                }
                uiTop += rowHeight;
            }
            { // Material colors & shininess row
                float left = uiLeft + margin;
                Rectangle rect = (Rectangle){left, uiTop, 80, 16};
                GuiDrawText("material: ", rect, TEXT_ALIGN_LEFT, GetColor(GuiGetStyle(DEFAULT, TEXT)));
                left += rect.width + 2;

                Vec3 *matColors[] = {
                    &activeModel->material.ambientColor,
                    &activeModel->material.emissiveColor,
                    &activeModel->material.diffuseColor,
                    &activeModel->material.specularColor,
                };
                const char *matLabels[] = {"A", "E", "D", "S"};
                const char *matTips[] = {
                    "Material Ambient Color",
                    "Material Emissive Color",
                    "Material Diffuse Color",
                    "Material Specular Color",
                };
                for (int i = 0; i < 4; ++i) {
                    Rectangle lblRect = (Rectangle){left, uiTop, 10, 16};
                    GuiDrawText(matLabels[i], lblRect, TEXT_ALIGN_LEFT, GetColor(GuiGetStyle(DEFAULT, TEXT)));
                    left += lblRect.width + 1;

                    Rectangle swatchRect = (Rectangle){left, uiTop, 18, 16};
                    left += swatchRect.width + 6;
                    if (!GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), swatchRect)) {
                        tooltip = matTips[i];
                    }
                    if (GuiButton(swatchRect, NULL) && activeModel != &dummyModel) {
                        colorPickerValue = NULL;
                        colorPickerValue3 = matColors[i];
                        colorPickerX = (int)left + 8;
                        colorPickerY = uiTop + 8;
                    }
                    Vec4 preview = {matColors[i]->r, matColors[i]->g, matColors[i]->b, 1.0f};
                    GuiDrawRectangle((Rectangle){swatchRect.x + 2, swatchRect.y + 2, swatchRect.width - 4,
                                                 swatchRect.height - 4},
                                     1, GetColor(GuiGetStyle(BORDER, BORDER_COLOR_NORMAL)), ColorFromV4(preview));
                }

                Rectangle shineLabel = (Rectangle){left, uiTop, 38, 16};
                GuiDrawText("shine:", shineLabel, TEXT_ALIGN_LEFT, GetColor(GuiGetStyle(DEFAULT, TEXT)));
                left += shineLabel.width + 2;
                BOX_FLOAT_CLAMP0(&activeModel->material.shininess, &left, uiTop,
                                 "Material Shininess (Phong specular exponent, >= 1)");
                if (activeModel->material.shininess < 1.0f) {
                    activeModel->material.shininess = 1.0f;
                }
                uiTop += rowHeight;
            }
            if (activeModel != &dummyModel &&
                (!V3Eq(prevModPos, activeModel->position) || !V3Eq(prevModRot, activeModel->rotation) ||
                 !V3Eq(prevModScale, activeModel->scale))) {
                activeModel->modelTransform = CalcModelTransform(activeModel);
            }

            if (activeModel == &dummyModel) {
                Rectangle rect =
                    (Rectangle){uiLeft - margin, controlTop - margin / 2, uiWidth, uiTop - controlTop + margin / 2};
                int textAlignStyle = GuiGetStyle(DEFAULT, TEXT_ALIGNMENT_VERTICAL);

                GuiSetStyle(DEFAULT, TEXT_ALIGNMENT_VERTICAL, TEXT_ALIGN_MIDDLE);

                Color backcolor = GetColor(GuiGetStyle(DEFAULT, BASE_COLOR_DISABLED));
                backcolor.a = 230;
                GuiDrawRectangle(rect, 2, GetColor(GuiGetStyle(BORDER, BORDER_COLOR_DISABLED)), backcolor);
                GuiDrawText("No model selected", rect, TEXT_ALIGN_CENTER,
                            GetColor(GuiGetStyle(DEFAULT, TEXT_COLOR_DISABLED)));

                GuiSetStyle(DEFAULT, TEXT_ALIGNMENT_VERTICAL, textAlignStyle);
            }
            uiTop += margin / 2;

            if (lock) {
                GuiUnlock();
            }
        }

        { // Model list controls
            int rowHeight = 2 * margin;
            int itemCount = 4;
            int modelCount = arrlen(scene->models);

            static Rectangle modelPanelView = {0};
            Rectangle scrollRect =
                (Rectangle){uiLeft - 1, uiTop - 1, uiWidth - 2 * margin + 2, itemCount * (rowHeight + 2)};
            Rectangle contentRect = scrollRect;
            contentRect.x += 1;
            contentRect.y += 1;
            int scrollBarWidth = GuiGetStyle(LISTVIEW, SCROLLBAR_WIDTH) + 2 * GuiGetStyle(DEFAULT, BORDER_WIDTH);
            contentRect.width -= scrollBarWidth + 2;
            contentRect.height = modelCount * (rowHeight + 2);
            static Vector2 panelScroll = {0, 0};
            GuiScrollPanel(scrollRect, NULL, contentRect, &panelScroll, &modelPanelView);
            int scrollTop = contentRect.y + panelScroll.y;

            if (contentRect.height < scrollRect.height) {
                GuiDrawRectangle((Rectangle){scrollRect.x + scrollRect.width - scrollBarWidth, scrollRect.y + 1,
                                             scrollBarWidth - 1, scrollRect.height - 2},
                                 0, WHITE, GetColor(GuiGetStyle(DEFAULT, BASE_COLOR_NORMAL)));
            }

            uiTop += scrollRect.height + 4;
            bool lock = !CheckCollisionPointRec(GetMousePosition(), scrollRect) && !GuiIsLocked();
            if (lock) {
                GuiLock();
            }

            BeginScissorMode(modelPanelView.x, modelPanelView.y, modelPanelView.width, modelPanelView.height);

            for (int modelIndex = 0; modelIndex < modelCount; ++modelIndex) {
                Model *model = &scene->models[modelIndex];

                int left = contentRect.x;
                int right = contentRect.x + contentRect.width;

                {
                    Rectangle rect = (Rectangle){left, scrollTop, 2 * margin, 2 * margin};
                    left += rect.width + 2;
                    if (!GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), rect)) {
                        tooltip = "Hide/Show Model";
                    }

                    GuiToggle(rect, GuiIconText(model->hidden ? ICON_EYE_OFF : ICON_EYE_ON, NULL), &model->hidden);
                }
                {
                    Rectangle rect = (Rectangle){right - 2 * margin, scrollTop, 2 * margin, 2 * margin};
                    right -= rect.width + 2;

                    if (!GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), rect)) {
                        tooltip = "Delete Model";
                    }

                    if (GuiButton(rect, GuiIconText(ICON_BIN, NULL))) {
                        RemoveModel(scene, modelIndex);
                        if (scene->activeModelIndex >= modelIndex) {
                            scene->activeModelIndex -= 1;
                        }
                        modelCount = arrlen(scene->models);
                        break;
                    }
                }
                {
                    Rectangle rect = (Rectangle){right - 2 * margin, scrollTop, 2 * margin, 2 * margin};
                    right -= rect.width + 2;

                    if (!GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), rect)) {
                        tooltip = "Focus Active Camera on Model";
                    }

                    if (GuiButton(rect, GuiIconText(ICON_TARGET, NULL))) {
                        if (arrlen(scene->cameras) > 0) {
                            FocusCameraOnPoint(&scene->cameras[scene->activeCameraIndex], model->position);
                        }
                    }
                }
                {
                    Rectangle rect = (Rectangle){right - 2 * margin, scrollTop, 2 * margin, 2 * margin};
                    right -= rect.width + 2;

                    if (!GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), rect)) {
                        tooltip = "Toggle Bounding Box";
                    }

                    GuiToggle(rect, GuiIconText(ICON_BOX_CORNERS_SMALL, NULL), &model->showBoundingBox);
                }

                {
                    const char *label = TextFormat(" Model %3d", modelIndex);
                    Rectangle rect = (Rectangle){left, scrollTop, right - left, 2 * margin};

                    bool hovered = false;
                    if (!GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), rect)) {
                        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                            if (scene->activeModelIndex != modelIndex) {
                                scene->activeModelIndex = modelIndex;
                            } else {
                                scene->activeModelIndex = -1;
                            }
                        }

                        hovered = true;
                    }

                    bool active = modelIndex == scene->activeModelIndex;

                    Color backColor = GetColor(GuiGetStyle(DEFAULT, BACKGROUND_COLOR));
                    Color textColor = GetColor(GuiGetStyle(DEFAULT, TEXT));
                    int border = 0;
                    if (active) {
                        backColor = GetColor(GuiGetStyle(DEFAULT, BASE_COLOR_PRESSED));
                        textColor = GetColor(GuiGetStyle(DEFAULT, TEXT_COLOR_PRESSED));
                    } else if (hovered) {
                        backColor = GetColor(GuiGetStyle(DEFAULT, BASE_COLOR_FOCUSED));
                        textColor = GetColor(GuiGetStyle(DEFAULT, TEXT_COLOR_FOCUSED));
                    }
                    if (hovered) {
                        border = 2;
                    }

                    GuiDrawRectangle(rect, border, GetColor(GuiGetStyle(DEFAULT, BORDER_COLOR_FOCUSED)), backColor);
                    GuiDrawText(label, rect, TEXT_ALIGN_LEFT, textColor);
                }

                scrollTop += rowHeight + 2;
            }
            EndScissorMode();

            if (lock) {
                GuiUnlock();
            }
        }
    }

    // ========================================================================
    // CAMERA CONTROLS
    // ========================================================================
    static bool showCameraControls = true;
    {
        Rectangle rect = (Rectangle){uiLeft - margin / 2, uiTop + margin / 2, margin, margin};
        GuiCheckBox(rect, NULL, &showCameraControls);

        GuiLine((Rectangle){uiLeft + margin, uiTop + margin, uiWidth - margin * 2, 0}, "Camera Controls");
        uiTop += 2 * margin;
    }

    if (showCameraControls) {
        {
            float left = uiLeft + margin;
            int right = uiRect.x + uiRect.width - margin;
            {
                const char *label = GuiIconText(ICON_CAMERA, "Add Camera");
                Rectangle rect = (Rectangle){left, uiTop, margin + GuiGetTextWidth(label), 2 * margin};
                left += rect.width + 2;

                if (!GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), rect)) {
                    tooltip = "Add a new camera to the scene";
                }
                if (GuiButton(rect, label)) {
                    AddCamera(scene, MakeDefaultCamera());
                    scene->activeCameraIndex = arrlen(scene->cameras) - 1;
                }
            }
            {
                const char *label = GuiIconText(ICON_TARGET, "Focus Model");
                Rectangle rect = (Rectangle){left, uiTop, margin + GuiGetTextWidth(label), 2 * margin};
                left += rect.width + 2;

                if (!GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), rect)) {
                    tooltip = "Focus active camera on active model (Shortcut: F)";
                }
                if (GuiButton(rect, label)) {
                    if (arrlen(scene->cameras) > 0 && arrlen(scene->models) > 0 && scene->activeModelIndex >= 0 &&
                        scene->activeModelIndex < arrlen(scene->models)) {
                        FocusCameraOnPoint(&scene->cameras[scene->activeCameraIndex],
                                           scene->models[scene->activeModelIndex].position);
                    }
                }
            }
            {
                Rectangle rect = (Rectangle){right - iconButtonSize, uiTop, iconButtonSize, iconButtonSize};
                right -= iconButtonSize + 2;

                if (!GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), rect)) {
                    tooltip = "Control active camera (Default, Shortcut: M) - WASD/Space/Ctrl, QE/Arrows, Drag";
                }

                bool controlCamera = !controlActiveModel;
                GuiToggle(rect, GuiIconText(ICON_PLAYER, NULL), &controlCamera);
                controlActiveModel = !controlCamera;
            }
        }
        uiTop += 2 * margin + margin / 2;

        { // Transform & projection controls for the active camera
            Camera dummyCam = MakeDefaultCamera();
            Camera *activeCamera = &dummyCam;
            if (arrlen(scene->cameras) > 0 && scene->activeCameraIndex >= 0 &&
                scene->activeCameraIndex < arrlen(scene->cameras)) {
                activeCamera = &scene->cameras[scene->activeCameraIndex];
            }

            float rowHeight = 18;
            { // Position row
                float left = uiLeft + margin;
                Rectangle rect = (Rectangle){left, uiTop, 80, 16};
                GuiDrawText("position: ", rect, TEXT_ALIGN_LEFT, GetColor(GuiGetStyle(DEFAULT, TEXT)));
                left += rect.width + 2;

                BOX_FLOAT(&activeCamera->Position.x, &left, uiTop, "Camera Position X");
                BOX_FLOAT(&activeCamera->Position.y, &left, uiTop, "Camera Position Y");
                BOX_FLOAT(&activeCamera->Position.z, &left, uiTop, "Camera Position Z");
                uiTop += rowHeight;
            }
            { // Rotation row
                float left = uiLeft + margin;
                Rectangle rect = (Rectangle){left, uiTop, 80, 16};
                GuiDrawText("rotation: ", rect, TEXT_ALIGN_LEFT, GetColor(GuiGetStyle(DEFAULT, TEXT)));
                left += rect.width + 2;

                Vec3 prevRot = activeCamera->rotation;
                BOX_FLOAT(&activeCamera->rotation.x, &left, uiTop, "Camera Pitch / Rotation X (rad)");
                BOX_FLOAT(&activeCamera->rotation.y, &left, uiTop, "Camera Yaw / Rotation Y (rad)");
                BOX_FLOAT(&activeCamera->rotation.z, &left, uiTop, "Camera Roll / Rotation Z (rad)");
                if (!V3Eq(prevRot, activeCamera->rotation)) {
                    SyncCameraVectorsFromRotation(activeCamera);
                }
                uiTop += rowHeight;
            }
            { // Target row
                float left = uiLeft + margin;
                Rectangle rect = (Rectangle){left, uiTop, 80, 16};
                GuiDrawText("target: ", rect, TEXT_ALIGN_LEFT, GetColor(GuiGetStyle(DEFAULT, TEXT)));
                left += rect.width + 2;

                BOX_FLOAT(&activeCamera->target.x, &left, uiTop, "Camera Target X");
                BOX_FLOAT(&activeCamera->target.y, &left, uiTop, "Camera Target Y");
                BOX_FLOAT(&activeCamera->target.z, &left, uiTop, "Camera Target Z");
                uiTop += rowHeight;
            }
            { // Up vector row
                float left = uiLeft + margin;
                Rectangle rect = (Rectangle){left, uiTop, 80, 16};
                GuiDrawText("up: ", rect, TEXT_ALIGN_LEFT, GetColor(GuiGetStyle(DEFAULT, TEXT)));
                left += rect.width + 2;

                BOX_FLOAT(&activeCamera->up.x, &left, uiTop, "Camera Up Vector X");
                BOX_FLOAT(&activeCamera->up.y, &left, uiTop, "Camera Up Vector Y");
                BOX_FLOAT(&activeCamera->up.z, &left, uiTop, "Camera Up Vector Z");
                uiTop += rowHeight;
            }
            { // Projection type & zNear / zFar row
                float left = uiLeft + margin;
                Rectangle rect = (Rectangle){left, uiTop, 80, 16};
                GuiDrawText("proj / z: ", rect, TEXT_ALIGN_LEFT, GetColor(GuiGetStyle(DEFAULT, TEXT)));
                left += rect.width + 2;

                const char *projLabel = (activeCamera->pType == PTPerspective) ? "Perspective" : "Orthographic";
                Rectangle projRect = (Rectangle){left, uiTop, 84, 16};
                left += projRect.width + 4;
                if (!GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), projRect)) {
                    tooltip = "Click to toggle Perspective / Orthographic projection";
                }
                if (GuiButton(projRect, projLabel)) {
                    activeCamera->pType = (activeCamera->pType == PTPerspective) ? PTOrthographic : PTPerspective;
                }

                BOX_FLOAT_CLAMP0(&activeCamera->zNear, &left, uiTop, "Near clipping plane (zNear)");
                BOX_FLOAT_CLAMP0(&activeCamera->zFar, &left, uiTop, "Far clipping plane (zFar)");
                uiTop += rowHeight;
            }
            { // Projection parameters row (FoV for Perspective, Left/Right/Bottom/Top for Orthographic)
                float left = uiLeft + margin;
                if (activeCamera->pType == PTPerspective) {
                    Rectangle rect = (Rectangle){left, uiTop, 80, 16};
                    GuiDrawText("fov (rad): ", rect, TEXT_ALIGN_LEFT, GetColor(GuiGetStyle(DEFAULT, TEXT)));
                    left += rect.width + 2;

                    BOX_FLOAT_CLAMP0(&activeCamera->fov, &left, uiTop, "Field of View in radians");
                } else {
                    Rectangle rect = (Rectangle){left, uiTop, 80, 16};
                    GuiDrawText("L/R/B/T: ", rect, TEXT_ALIGN_LEFT, GetColor(GuiGetStyle(DEFAULT, TEXT)));
                    left += rect.width + 2;

                    BOX_FLOAT(&activeCamera->left, &left, uiTop, "Ortho Left");
                    BOX_FLOAT(&activeCamera->right, &left, uiTop, "Ortho Right");
                    BOX_FLOAT(&activeCamera->bottom, &left, uiTop, "Ortho Bottom");
                    BOX_FLOAT(&activeCamera->top, &left, uiTop, "Ortho Top");
                }
                uiTop += rowHeight + margin / 2;
            }
        }

        { // Camera list controls
            int rowHeight = 2 * margin;
            int itemCount = 3;
            int cameraCount = arrlen(scene->cameras);

            static Rectangle camPanelView = {0};
            Rectangle scrollRect =
                (Rectangle){uiLeft - 1, uiTop - 1, uiWidth - 2 * margin + 2, itemCount * (rowHeight + 2)};
            Rectangle contentRect = scrollRect;
            contentRect.x += 1;
            contentRect.y += 1;
            int scrollBarWidth = GuiGetStyle(LISTVIEW, SCROLLBAR_WIDTH) + 2 * GuiGetStyle(DEFAULT, BORDER_WIDTH);
            contentRect.width -= scrollBarWidth + 2;
            contentRect.height = cameraCount * (rowHeight + 2);
            static Vector2 camPanelScroll = {0, 0};
            GuiScrollPanel(scrollRect, NULL, contentRect, &camPanelScroll, &camPanelView);
            int scrollTop = contentRect.y + camPanelScroll.y;

            if (contentRect.height < scrollRect.height) {
                GuiDrawRectangle((Rectangle){scrollRect.x + scrollRect.width - scrollBarWidth, scrollRect.y + 1,
                                             scrollBarWidth - 1, scrollRect.height - 2},
                                 0, WHITE, GetColor(GuiGetStyle(DEFAULT, BASE_COLOR_NORMAL)));
            }

            uiTop += scrollRect.height + 2;
            bool lock = !CheckCollisionPointRec(GetMousePosition(), scrollRect) && !GuiIsLocked();
            if (lock) {
                GuiLock();
            }

            BeginScissorMode(camPanelView.x, camPanelView.y, camPanelView.width, camPanelView.height);

            for (int camIndex = 0; camIndex < cameraCount; ++camIndex) {
                int left = contentRect.x;
                int right = contentRect.x + contentRect.width;

                {
                    Rectangle rect = (Rectangle){right - 2 * margin, scrollTop, 2 * margin, 2 * margin};
                    right -= rect.width + 2;

                    if (!GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), rect)) {
                        tooltip = (cameraCount > 1) ? "Delete Camera" : "Cannot delete the only camera";
                    }

                    if (GuiButton(rect, GuiIconText(ICON_BIN, NULL)) && cameraCount > 1) {
                        RemoveCamera(scene, camIndex);
                        if (scene->activeCameraIndex >= arrlen(scene->cameras)) {
                            scene->activeCameraIndex = arrlen(scene->cameras) - 1;
                        }
                        cameraCount = arrlen(scene->cameras);
                        break;
                    }
                }

                {
                    const char *projTag = (scene->cameras[camIndex].pType == PTPerspective) ? "Persp" : "Ortho";
                    const char *label = TextFormat(" Camera %2d (%s)", camIndex, projTag);
                    Rectangle rect = (Rectangle){left, scrollTop, right - left, 2 * margin};

                    bool hovered = false;
                    if (!GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), rect)) {
                        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                            scene->activeCameraIndex = camIndex;
                        }
                        hovered = true;
                    }

                    bool active = (camIndex == scene->activeCameraIndex);

                    Color backColor = GetColor(GuiGetStyle(DEFAULT, BACKGROUND_COLOR));
                    Color textColor = GetColor(GuiGetStyle(DEFAULT, TEXT));
                    int border = 0;
                    if (active) {
                        backColor = GetColor(GuiGetStyle(DEFAULT, BASE_COLOR_PRESSED));
                        textColor = GetColor(GuiGetStyle(DEFAULT, TEXT_COLOR_PRESSED));
                    } else if (hovered) {
                        backColor = GetColor(GuiGetStyle(DEFAULT, BASE_COLOR_FOCUSED));
                        textColor = GetColor(GuiGetStyle(DEFAULT, TEXT_COLOR_FOCUSED));
                    }
                    if (hovered) {
                        border = 2;
                    }

                    GuiDrawRectangle(rect, border, GetColor(GuiGetStyle(DEFAULT, BORDER_COLOR_FOCUSED)), backColor);
                    GuiDrawText(label, rect, TEXT_ALIGN_LEFT, textColor);
                }

                scrollTop += rowHeight + 2;
            }
            EndScissorMode();

            if (lock) {
                GuiUnlock();
            }
        }
    }

    // ========================================================================
    // OVERLAYS
    // ========================================================================
    static bool showOverlays = true;
    {
        Rectangle rect = (Rectangle){uiLeft - margin / 2, uiTop + margin / 2, margin, margin};
        GuiCheckBox(rect, NULL, &showOverlays);

        GuiLine((Rectangle){uiLeft + margin, uiTop + margin, uiWidth - margin * 2, 0}, "Overlays");
        uiTop += 2 * margin;
    }

    if (showOverlays) {
        float rowHeight = 18;
        { // Scene overlays row
            float left = uiLeft + margin;
            GuiCheckBox((Rectangle){left, uiTop + 1, 14, 14}, "Cameras", &settings->showCameras);
            left += 78;
            GuiCheckBox((Rectangle){left, uiTop + 1, 14, 14}, "Axes", &settings->showWorldAxes);
            left += 56;
            GuiCheckBox((Rectangle){left, uiTop + 1, 14, 14}, "Stats", &settings->showStats);
            left += 58;
            GuiCheckBox((Rectangle){left, uiTop + 1, 14, 14}, "Wireframe", &settings->showWireframe);
            left += 86;
            GuiCheckBox((Rectangle){left, uiTop + 1, 14, 14}, "All BBox", &settings->showBoundingBox);
            uiTop += rowHeight;
        }
        { // Active model overlays row
            Model dummyModel = {};
            Model *activeModel = &dummyModel;
            bool lock = false;
            if (arrlen(scene->models) > 0 && scene->activeModelIndex >= 0 &&
                scene->activeModelIndex < arrlen(scene->models)) {
                activeModel = &scene->models[scene->activeModelIndex];
            } else {
                lock = !GuiIsLocked();
            }
            if (lock) {
                GuiLock();
            }

            float left = uiLeft + margin;
            GuiCheckBox((Rectangle){left, uiTop + 1, 14, 14}, "BBox", &activeModel->showBoundingBox);
            left += 60;
            GuiCheckBox((Rectangle){left, uiTop + 1, 14, 14}, "V-Norm", &activeModel->showVertexNormals);
            left += 72;
            GuiCheckBox((Rectangle){left, uiTop + 1, 14, 14}, "F-Norm", &activeModel->showFaceNormals);
            left += 74;

            if (lock) {
                GuiUnlock();
            }

            Rectangle labelRect = (Rectangle){left, uiTop, 56, 16};
            GuiDrawText("normLen: ", labelRect, TEXT_ALIGN_LEFT, GetColor(GuiGetStyle(DEFAULT, TEXT)));
            left += labelRect.width + 2;
            BOX_FLOAT_CLAMP0(&settings->normalLength, &left, uiTop, "Drawn normal vector length");
            uiTop += rowHeight + margin / 2;
        }
    }

    // ========================================================================
    // RENDER SETTINGS
    // ========================================================================
    static bool showRenderSettings = true;
    {
        Rectangle rect = (Rectangle){uiLeft - margin / 2, uiTop + margin / 2, margin, margin};
        GuiCheckBox(rect, NULL, &showRenderSettings);

        GuiLine((Rectangle){uiLeft + margin, uiTop + margin, uiWidth - margin * 2, 0}, "Render Settings");
        uiTop += 2 * margin;
    }

    if (showRenderSettings) {
        float rowHeight = 18;
        { // Color swatches row
            float left = uiLeft + margin;
            Rectangle labelRect = (Rectangle){left, uiTop + 4, 52, 16};
            GuiDrawText("colors: ", labelRect, TEXT_ALIGN_LEFT, GetColor(GuiGetStyle(DEFAULT, TEXT)));
            left += labelRect.width + 2;

            Vec4 *colorPtrs[] = {
                &settings->backgroundColor,  &settings->wireframeColor,    &settings->activeModelColor,
                &settings->boundingBoxColor, &settings->vertexNormalColor, &settings->faceNormalColor,
            };
            const char *colorTips[] = {
                "Background Color",    "Wireframe Color",   "Active Model Color",
                "Bounding Box Color",  "Vertex Normal Color", "Face Normal Color",
            };
            int colorCount = (int)(sizeof(colorPtrs) / sizeof(colorPtrs[0]));
            for (int i = 0; i < colorCount; ++i) {
                Rectangle rect = (Rectangle){left, uiTop, iconButtonSize, iconButtonSize};
                left += iconButtonSize + 4;
                if (!GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), rect)) {
                    tooltip = colorTips[i];
                }
                if (GuiButton(rect, NULL)) {
                    colorPickerValue = colorPtrs[i];
                    colorPickerValue3 = NULL;
                    colorPickerX = (int)left + 8;
                    colorPickerY = uiTop + 8;
                }
                GuiDrawRectangle((Rectangle){rect.x + 3, rect.y + 3, rect.width - 6, rect.height - 6}, 1,
                                 GetColor(GuiGetStyle(BORDER, BORDER_COLOR_NORMAL)), ColorFromV4(*colorPtrs[i]));
            }
            uiTop += iconButtonSize + 4;
        }
        { // Viewport row
            float left = uiLeft + margin;
            GuiCheckBox((Rectangle){left, uiTop + 1, 14, 14}, "Scale Win", &settings->scaleWithWindow);
            left += 96;
            Rectangle ppuLabel = (Rectangle){left, uiTop, 52, 16};
            GuiDrawText("px/unit: ", ppuLabel, TEXT_ALIGN_LEFT, GetColor(GuiGetStyle(DEFAULT, TEXT)));
            left += ppuLabel.width + 2;
            BOX_FLOAT_CLAMP0(&settings->pixelsPerUnit, &left, uiTop, "Pixels per NDC unit (fixed scale mode)");
            uiTop += rowHeight;
        }
        { // Fog row
            float left = uiLeft + margin;
            GuiCheckBox((Rectangle){left, uiTop + 1, 14, 14}, "Fog", &settings->enableFog);
            left += 54;

            Rectangle fogColorRect = (Rectangle){left, uiTop, 18, 16};
            left += fogColorRect.width + 6;
            if (!GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), fogColorRect)) {
                tooltip = "Fog Color";
            }
            if (GuiButton(fogColorRect, NULL)) {
                colorPickerValue = &settings->fogColor;
                colorPickerValue3 = NULL;
                colorPickerX = (int)left + 8;
                colorPickerY = uiTop + 8;
            }
            GuiDrawRectangle((Rectangle){fogColorRect.x + 2, fogColorRect.y + 2, fogColorRect.width - 4,
                                         fogColorRect.height - 4},
                             1, GetColor(GuiGetStyle(BORDER, BORDER_COLOR_NORMAL)), ColorFromV4(settings->fogColor));

            Rectangle nearLabel = (Rectangle){left, uiTop, 36, 16};
            GuiDrawText("near:", nearLabel, TEXT_ALIGN_LEFT, GetColor(GuiGetStyle(DEFAULT, TEXT)));
            left += nearLabel.width + 2;
            BOX_FLOAT_CLAMP0(&settings->fogNear, &left, uiTop, "Fog near distance");

            left += 4;
            Rectangle farLabel = (Rectangle){left, uiTop, 28, 16};
            GuiDrawText("far:", farLabel, TEXT_ALIGN_LEFT, GetColor(GuiGetStyle(DEFAULT, TEXT)));
            left += farLabel.width + 2;
            BOX_FLOAT_CLAMP0(&settings->fogFar, &left, uiTop, "Fog far distance");
            uiTop += rowHeight;
        }
        { // HW2-ready toggles row
            float left = uiLeft + margin;
            GuiCheckBox((Rectangle){left, uiTop + 1, 14, 14}, "Backface Cull", &settings->backfaceCulling);
            left += 112;
            GuiCheckBox((Rectangle){left, uiTop + 1, 14, 14}, "SSAA", &settings->enableSSAA);
            left += 60;
            BOX_INT_CLAMP(&settings->ssaaFactor, 2, 4, &left, uiTop, "Supersampling anti-aliasing factor (2x-4x)");
            uiTop += rowHeight;
        }
        { // Z-buffer toggles row
            float left = uiLeft + margin;
            GuiCheckBox((Rectangle){left, uiTop + 1, 14, 14}, "Solid (Z-Buf)", &settings->showSolid);
            left += 112;
            GuiCheckBox((Rectangle){left, uiTop + 1, 14, 14}, "Z-Buffer View", &settings->showZBuffer);
            left += 116;
            GuiCheckBox((Rectangle){left, uiTop + 1, 14, 14}, "Clip Lines", &settings->enableLineClipping);
            uiTop += rowHeight + margin / 2;
        }
    }

    // ========================================================================
    // LIGHT CONTROLS
    // ========================================================================
    static bool showLightControls = true;
    {
        Rectangle rect = (Rectangle){uiLeft - margin / 2, uiTop + margin / 2, margin, margin};
        GuiCheckBox(rect, NULL, &showLightControls);

        GuiLine((Rectangle){uiLeft + margin, uiTop + margin, uiWidth - margin * 2, 0}, "Light Controls");
        uiTop += 2 * margin;
    }

    if (showLightControls) {
        { // Add light buttons
            float left = uiLeft + margin;
            static const char *addLightLabels[LIGHT_TYPE_COUNT] = {
                [LIGHT_AMBIENT] = "+ Ambient",
                [LIGHT_POINT] = "+ Point",
                [LIGHT_PARALLEL] = "+ Parallel",
            };
            for (int t = 0; t < LIGHT_TYPE_COUNT; ++t) {
                Rectangle rect = (Rectangle){left, uiTop, margin + GuiGetTextWidth(addLightLabels[t]), 20};
                left += rect.width + 4;
                if (GuiButton(rect, addLightLabels[t])) {
                    AddLight(scene, MakeDefaultLight((LightType)t));
                    scene->activeLightIndex = (int)arrlen(scene->lights) - 1;
                }
            }
        }
        uiTop += 24;

        { // Active light inspector
            LightSource dummyLight = MakeDefaultLight(LIGHT_POINT);
            LightSource *activeLight = &dummyLight;
            bool lock = false;
            if (arrlen(scene->lights) > 0 && scene->activeLightIndex >= 0 &&
                scene->activeLightIndex < arrlen(scene->lights)) {
                activeLight = &scene->lights[scene->activeLightIndex];
            } else {
                lock = !GuiIsLocked();
            }
            if (lock) {
                GuiLock();
            }

            float rowHeight = 18;
            static const char *lightTypeNames[LIGHT_TYPE_COUNT] = {
                [LIGHT_AMBIENT] = "Ambient",
                [LIGHT_POINT] = "Point",
                [LIGHT_PARALLEL] = "Parallel",
            };

            { // Type, enabled, color, intensity row
                float left = uiLeft + margin;
                int lt = (activeLight->type >= 0 && activeLight->type < LIGHT_TYPE_COUNT) ? activeLight->type : 0;
                Rectangle typeRect = (Rectangle){left, uiTop, 64, 16};
                left += typeRect.width + 4;
                if (!GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), typeRect)) {
                    tooltip = "Click to cycle Ambient / Point / Parallel light";
                }
                if (GuiButton(typeRect, lightTypeNames[lt])) {
                    activeLight->type = (LightType)((lt + 1) % LIGHT_TYPE_COUNT);
                }

                GuiCheckBox((Rectangle){left, uiTop + 1, 14, 14}, "On", &activeLight->enabled);
                left += 42;

                Rectangle colRect = (Rectangle){left, uiTop, 18, 16};
                left += colRect.width + 6;
                if (!GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), colRect)) {
                    tooltip = "Light Color";
                }
                if (GuiButton(colRect, NULL)) {
                    colorPickerValue = &activeLight->color;
                    colorPickerValue3 = NULL;
                    colorPickerX = (int)left + 8;
                    colorPickerY = uiTop + 8;
                }
                GuiDrawRectangle((Rectangle){colRect.x + 2, colRect.y + 2, colRect.width - 4, colRect.height - 4}, 1,
                                 GetColor(GuiGetStyle(BORDER, BORDER_COLOR_NORMAL)), ColorFromV4(activeLight->color));

                Rectangle intLabel = (Rectangle){left, uiTop, 56, 16};
                GuiDrawText("intensity:", intLabel, TEXT_ALIGN_LEFT, GetColor(GuiGetStyle(DEFAULT, TEXT)));
                left += intLabel.width + 2;
                BOX_FLOAT_CLAMP0(&activeLight->intensity, &left, uiTop, "Light intensity");
                uiTop += rowHeight;
            }

            if (activeLight->type == LIGHT_POINT) {
                float left = uiLeft + margin;
                Rectangle rect = (Rectangle){left, uiTop, 80, 16};
                GuiDrawText("position: ", rect, TEXT_ALIGN_LEFT, GetColor(GuiGetStyle(DEFAULT, TEXT)));
                left += rect.width + 2;
                BOX_FLOAT(&activeLight->position.x, &left, uiTop, "Light Position X");
                BOX_FLOAT(&activeLight->position.y, &left, uiTop, "Light Position Y");
                BOX_FLOAT(&activeLight->position.z, &left, uiTop, "Light Position Z");
                uiTop += rowHeight;
            } else if (activeLight->type == LIGHT_PARALLEL) {
                float left = uiLeft + margin;
                Rectangle rect = (Rectangle){left, uiTop, 80, 16};
                GuiDrawText("direction: ", rect, TEXT_ALIGN_LEFT, GetColor(GuiGetStyle(DEFAULT, TEXT)));
                left += rect.width + 2;
                BOX_FLOAT(&activeLight->direction.x, &left, uiTop, "Light Direction X");
                BOX_FLOAT(&activeLight->direction.y, &left, uiTop, "Light Direction Y");
                BOX_FLOAT(&activeLight->direction.z, &left, uiTop, "Light Direction Z");
                uiTop += rowHeight;
            }

            if (lock) {
                GuiUnlock();
            }
        }

        { // Light list controls
            int rowHeight = 20;
            int itemCount = 2;
            int lightCount = (int)arrlen(scene->lights);

            static Rectangle lightPanelView = {0};
            Rectangle scrollRect =
                (Rectangle){uiLeft - 1, uiTop - 1, uiWidth - 2 * margin + 2, itemCount * (rowHeight + 2)};
            Rectangle contentRect = scrollRect;
            contentRect.x += 1;
            contentRect.y += 1;
            int scrollBarWidth = GuiGetStyle(LISTVIEW, SCROLLBAR_WIDTH) + 2 * GuiGetStyle(DEFAULT, BORDER_WIDTH);
            contentRect.width -= scrollBarWidth + 2;
            contentRect.height = lightCount * (rowHeight + 2);
            static Vector2 lightPanelScroll = {0, 0};
            GuiScrollPanel(scrollRect, NULL, contentRect, &lightPanelScroll, &lightPanelView);
            int scrollTop = (int)(contentRect.y + lightPanelScroll.y);

            if (contentRect.height < scrollRect.height) {
                GuiDrawRectangle((Rectangle){scrollRect.x + scrollRect.width - scrollBarWidth, scrollRect.y + 1,
                                             scrollBarWidth - 1, scrollRect.height - 2},
                                 0, WHITE, GetColor(GuiGetStyle(DEFAULT, BASE_COLOR_NORMAL)));
            }

            uiTop += (int)scrollRect.height + 2;
            bool lock = !CheckCollisionPointRec(GetMousePosition(), scrollRect) && !GuiIsLocked();
            if (lock) {
                GuiLock();
            }

            BeginScissorMode(lightPanelView.x, lightPanelView.y, lightPanelView.width, lightPanelView.height);
            static const char *lightTags[LIGHT_TYPE_COUNT] = {
                [LIGHT_AMBIENT] = "Ambient",
                [LIGHT_POINT] = "Point",
                [LIGHT_PARALLEL] = "Parallel",
            };
            for (int lightIndex = 0; lightIndex < lightCount; ++lightIndex) {
                LightSource *light = &scene->lights[lightIndex];
                int left = (int)contentRect.x;
                int right = (int)(contentRect.x + contentRect.width);

                {
                    Rectangle rect = (Rectangle){left, scrollTop, rowHeight, rowHeight};
                    left += rowHeight + 2;
                    if (!GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), rect)) {
                        tooltip = "Enable/Disable Light";
                    }
                    GuiToggle(rect, GuiIconText(light->enabled ? ICON_EYE_ON : ICON_EYE_OFF, NULL), &light->enabled);
                }
                {
                    Rectangle rect = (Rectangle){right - rowHeight, scrollTop, rowHeight, rowHeight};
                    right -= rowHeight + 2;
                    if (!GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), rect)) {
                        tooltip = "Delete Light";
                    }
                    if (GuiButton(rect, GuiIconText(ICON_BIN, NULL))) {
                        RemoveLight(scene, lightIndex);
                        if (scene->activeLightIndex >= (int)arrlen(scene->lights)) {
                            scene->activeLightIndex = (int)arrlen(scene->lights) - 1;
                        }
                        break;
                    }
                }
                {
                    int lt = (light->type >= 0 && light->type < LIGHT_TYPE_COUNT) ? light->type : 0;
                    const char *label = TextFormat(" Light %2d (%s)", lightIndex, lightTags[lt]);
                    Rectangle rect = (Rectangle){left, scrollTop, right - left, rowHeight};

                    bool hovered = false;
                    if (!GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), rect)) {
                        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                            scene->activeLightIndex = lightIndex;
                        }
                        hovered = true;
                    }

                    bool active = (lightIndex == scene->activeLightIndex);
                    Color backColor = GetColor(GuiGetStyle(DEFAULT, BACKGROUND_COLOR));
                    Color textColor = GetColor(GuiGetStyle(DEFAULT, TEXT));
                    int border = hovered ? 2 : 0;
                    if (active) {
                        backColor = GetColor(GuiGetStyle(DEFAULT, BASE_COLOR_PRESSED));
                        textColor = GetColor(GuiGetStyle(DEFAULT, TEXT_COLOR_PRESSED));
                    } else if (hovered) {
                        backColor = GetColor(GuiGetStyle(DEFAULT, BASE_COLOR_FOCUSED));
                        textColor = GetColor(GuiGetStyle(DEFAULT, TEXT_COLOR_FOCUSED));
                    }

                    GuiDrawRectangle(rect, border, GetColor(GuiGetStyle(DEFAULT, BORDER_COLOR_FOCUSED)), backColor);
                    GuiDrawText(label, rect, TEXT_ALIGN_LEFT, textColor);
                }
                scrollTop += rowHeight + 2;
            }
            EndScissorMode();

            if (lock) {
                GuiUnlock();
            }
        }
    }

    // Global GUI elements that are drawn after all the other stuff (and maybe on top of it).
    // Those elements should also be always responsive, so we always unlock before drawing it.
    GuiUnlock();
    if (tooltip != NULL) {
        Vector2 mouse = GetMousePosition();
        Tooltip(tooltip, mouse.x, mouse.y);
    }

    if (colorPickerValue != NULL || colorPickerValue3 != NULL) {
        int padding = GuiGetStyle(COLORPICKER, HUEBAR_PADDING) + GuiGetStyle(COLORPICKER, HUEBAR_WIDTH);
        int size = 100;
        int extraH = (colorPickerValue != NULL) ? padding : 0;
        int x = MIN(MAX(0, colorPickerX - size / 2), settings->width - size - padding);
        int y = MIN(MAX(0, colorPickerY - size / 2), settings->height - size - extraH);
        Rectangle rect = (Rectangle){x, y, size, size};
        Rectangle bounds = (Rectangle){x, y, size + padding, size + extraH};
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !CheckCollisionPointRec(GetMousePosition(), bounds)) {
            colorPickerValue = NULL;
            colorPickerValue3 = NULL;
        } else {
            GuiDrawRectangle(bounds, 1, GetColor(GuiGetStyle(BORDER, BORDER_COLOR_NORMAL)),
                             GetColor(GuiGetStyle(DEFAULT, BASE_COLOR_NORMAL)));
            static float hue = 0.f;
            Vec3 curRgb = (colorPickerValue != NULL) ? colorPickerValue->rgb : *colorPickerValue3;
            Vector3 hsv = ConvertRGBtoHSV((Vector3){curRgb.r, curRgb.g, curRgb.b});
            GuiColorPanelHSV(rect, NULL, &hsv);
            if (hsv.y > 0.f && hsv.z > 0.f) {
                hue = hsv.y;
            } else {
                hsv.y = hue;
            }

            Rectangle rectHue = {(float)rect.x + rect.width + GuiGetStyle(COLORPICKER, HUEBAR_PADDING), (float)rect.y,
                                 (float)GuiGetStyle(COLORPICKER, HUEBAR_WIDTH), (float)rect.height};
            GuiColorBarHue(rectHue, NULL, &hsv.x);

            if (colorPickerValue != NULL) {
                Rectangle rectAlpha = {rect.x, rect.y + rect.height + GuiGetStyle(COLORPICKER, HUEBAR_PADDING),
                                       rect.width, GuiGetStyle(COLORPICKER, HUEBAR_WIDTH)};
                GuiColorBarAlpha(rectAlpha, NULL, &colorPickerValue->a);
            }

            Vector3 rgb = ConvertHSVtoRGB(hsv);
            if (colorPickerValue != NULL) {
                colorPickerValue->rgb = (Vec3){rgb.x, rgb.y, rgb.z};
            } else {
                *colorPickerValue3 = (Vec3){rgb.x, rgb.y, rgb.z};
            }
        }
    }

    {
        if (IsKeyPressed(KEY_ESCAPE)) {
            fileDialogState.windowActive = false;
        }
        GuiWindowFileDialog(&fileDialogState);

        if (fileDialogState.SelectFilePressed) {
            switch (fileDialogOperation) {
                case FILE_DIALOG_LOAD_MODEL: {
                    const char *fullPath =
                        TextFormat("%s" PATH_SEPERATOR "%s", fileDialogState.dirPathText, fileDialogState.fileNameText);
                    TraceLog(LOG_INFO, "Selected file: %s", fullPath);
                    if (FileExists(fullPath)) {
                        AddModel(scene, LoadModelFromObjFile(fullPath));
                        scene->activeModelIndex = arrlen(scene->models) - 1;
                    }
                } break;
            }
            fileDialogState.SelectFilePressed = false;
        }
    }
}
