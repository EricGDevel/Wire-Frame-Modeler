#include "interface.h"

#include <stdio.h>
#include <string.h>
#include <stb_ds.h>

#define RAYGUI_IMPLEMENTATION
#include <raygui.h>

#define GUI_WINDOW_FILE_DIALOG_IMPLEMENTATION
#include <gui_window_file_dialog.h> // For file dialogs

typedef enum FileDialogOperation {
    FILE_DIALOG_LOAD_MODEL = 1,
} FileDialogOperation;

// Shared per-frame UI layout and interaction state passed to section helpers.
typedef struct UiContext {
    RenderSettings *settings;
    Scene *scene;

    int margin;
    int uiLeft;
    int uiTop;
    int uiWidth;
    int iconButtonSize;
    Rectangle uiRect;

    int *activeBoxId;
    int boxCounter;
    bool activateBox;
    const char *tooltip;

    Vec4 **colorPickerValue;
    Vec3 **colorPickerValue3;
    int *colorPickerX;
    int *colorPickerY;

    GuiWindowFileDialogState *fileDialogState;
    FileDialogOperation *fileDialogOperation;

    bool *showInterface;
    bool *controlActiveModel;
    bool *relativeToCamera;
} UiContext;

typedef struct ScrollListState {
    Rectangle contentRect;
    int scrollTop;
    int rowHeight;
    bool lockedOutside;
} ScrollListState;

// ============================================================================
// Low-level numeric edit boxes & tooltip helpers
// ============================================================================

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
    } else if (IsKeyPressed(KEY_BACKSPACE) && (IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL))) {
        memset(textValue, '\0', textValueCap);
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
    } else if (IsKeyPressed(KEY_BACKSPACE) && (IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL))) {
        memset(textValue, '\0', textValueCap);
    }

    GuiValueBoxFloat(rect, NULL, textValue, textValueCap, value, *editMode);
    return rect;
}

// Macros keep per-widget static dragging/text buffers unique to each call site.
#define BOX_VALUE(ui, boxFn, x, left, top, tip)                                                                        \
    do {                                                                                                               \
        int boxId = (ui)->boxCounter++;                                                                                \
        static bool dragging = false;                                                                                  \
        bool editMode = (boxId == *(ui)->activeBoxId);                                                                 \
        if ((ui)->activateBox && editMode) {                                                                           \
            (ui)->activateBox = false;                                                                                 \
        }                                                                                                              \
        bool guiLocked = editMode && GuiIsLocked();                                                                    \
        if (guiLocked) {                                                                                               \
            GuiUnlock();                                                                                               \
        }                                                                                                              \
        static char textValue[RAYGUI_VALUEBOX_MAX_CHARS + 1] = {0};                                                    \
        Rectangle rect = boxFn((x), &editMode, &dragging, textValue, sizeof(textValue), (left), (top));                \
        if (editMode) {                                                                                                \
            *(ui)->activeBoxId = boxId;                                                                                \
            GuiLock();                                                                                                 \
        } else if (boxId == *(ui)->activeBoxId) {                                                                      \
            *(ui)->activeBoxId = -1;                                                                                   \
        }                                                                                                              \
        if (!GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), rect)) {                                      \
            (ui)->tooltip = (tip);                                                                                     \
        }                                                                                                              \
        if (guiLocked) {                                                                                               \
            GuiLock();                                                                                                 \
        }                                                                                                              \
    } while (0)

#define BOX_FLOAT(ui, x, left, top, tip) BOX_VALUE(ui, FloatBox, x, left, top, tip)

#define BOX_FLOAT_CLAMP0(ui, x, left, top, tip)                                                                        \
    do {                                                                                                               \
        BOX_FLOAT(ui, x, left, top, tip);                                                                              \
        *(x) = MAX(*(x), 0.f);                                                                                         \
    } while (0)

#define BOX_INT(ui, x, left, top, tip) BOX_VALUE(ui, IntBox, x, left, top, tip)

#define BOX_INT_CLAMP(ui, x, minVal, maxVal, left, top, tip)                                                           \
    do {                                                                                                               \
        BOX_INT(ui, x, left, top, tip);                                                                                \
        *(x) = CLAMP(*(x), (minVal), (maxVal));                                                                        \
    } while (0)

#define BOX_VEC3(ui, vecPtr, left, top, tipX, tipY, tipZ)                                                              \
    do {                                                                                                               \
        BOX_FLOAT(ui, &(vecPtr)->x, left, top, tipX);                                                                  \
        BOX_FLOAT(ui, &(vecPtr)->y, left, top, tipY);                                                                  \
        BOX_FLOAT(ui, &(vecPtr)->z, left, top, tipZ);                                                                  \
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

// ============================================================================
// Camera & movement math helpers (exported via interface.h)
// ============================================================================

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

    cam->rotation.x = asinf(CLAMP(dir.y, -1.0f, 1.0f));
    cam->rotation.y = atan2f(-dir.x, -dir.z);
    cam->rotation.z = 0.0f;

    Mat3 basis = GetRotationM3(cam->rotation);
    cam->up = V3Normalize(M3MulV3(basis, (Vec3){0.0f, 1.0f, 0.0f}));
}

Vec3 TransformDeltaByCamera(Vec3 localDelta, const Camera *cam, bool relativeToCamera) {
    if (!relativeToCamera || !cam) {
        return localDelta;
    }
    Mat3 camBasis = GetRotationM3(cam->rotation);
    return M3MulV3(camBasis, localDelta);
}

// ============================================================================
// Reusable UI layout & widget helpers
// ============================================================================

static void InitGuiTheme(void) {
    static bool initialized = false;
    if (initialized) {
        return;
    }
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
    initialized = true;
}

static void SetTooltipIfHovered(UiContext *ui, Rectangle rect, const char *tip) {
    if (tip != NULL && !GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), rect)) {
        ui->tooltip = tip;
    }
}

static bool DrawSectionHeader(UiContext *ui, const char *title, bool *expanded) {
    Rectangle checkRect = (Rectangle){ui->uiLeft - ui->margin / 2, ui->uiTop + ui->margin / 2, ui->margin, ui->margin};
    GuiCheckBox(checkRect, NULL, expanded);
    GuiLine((Rectangle){ui->uiLeft + ui->margin, ui->uiTop + ui->margin, ui->uiWidth - ui->margin * 2, 0}, title);
    ui->uiTop += 2 * ui->margin;
    return *expanded;
}

static void DrawRowLabel(float *left, float top, float width, const char *text) {
    Rectangle rect = (Rectangle){*left, top, width, 16};
    GuiDrawText(text, rect, TEXT_ALIGN_LEFT, GetColor(GuiGetStyle(DEFAULT, TEXT)));
    *left += width + 2;
}

static void DrawColorSwatchV4(UiContext *ui, Rectangle rect, int inset, Vec4 *color, const char *tip) {
    SetTooltipIfHovered(ui, rect, tip);
    if (GuiButton(rect, NULL)) {
        *ui->colorPickerValue = color;
        *ui->colorPickerValue3 = NULL;
        *ui->colorPickerX = (int)(rect.x + rect.width) + 8;
        *ui->colorPickerY = (int)rect.y + 8;
    }
    GuiDrawRectangle((Rectangle){rect.x + inset, rect.y + inset, rect.width - 2 * inset, rect.height - 2 * inset}, 1,
                     GetColor(GuiGetStyle(BORDER, BORDER_COLOR_NORMAL)), ColorFromV4(*color));
}

static void DrawColorSwatchV3(UiContext *ui, Rectangle rect, int inset, Vec3 *color, const char *tip, bool clickable) {
    SetTooltipIfHovered(ui, rect, tip);
    if (GuiButton(rect, NULL) && clickable) {
        *ui->colorPickerValue = NULL;
        *ui->colorPickerValue3 = color;
        *ui->colorPickerX = (int)(rect.x + rect.width) + 8;
        *ui->colorPickerY = (int)rect.y + 8;
    }
    Vec4 preview = {color->r, color->g, color->b, 1.0f};
    GuiDrawRectangle((Rectangle){rect.x + inset, rect.y + inset, rect.width - 2 * inset, rect.height - 2 * inset}, 1,
                     GetColor(GuiGetStyle(BORDER, BORDER_COLOR_NORMAL)), ColorFromV4(preview));
}

static void DrawDisabledOverlay(UiContext *ui, float controlTop, const char *message) {
    Rectangle rect = (Rectangle){ui->uiLeft - ui->margin, controlTop - ui->margin / 2, ui->uiWidth,
                                 ui->uiTop - controlTop + ui->margin / 2};
    int prevAlign = GuiGetStyle(DEFAULT, TEXT_ALIGNMENT_VERTICAL);
    GuiSetStyle(DEFAULT, TEXT_ALIGNMENT_VERTICAL, TEXT_ALIGN_MIDDLE);

    Color backColor = GetColor(GuiGetStyle(DEFAULT, BASE_COLOR_DISABLED));
    backColor.a = 230;
    GuiDrawRectangle(rect, 2, GetColor(GuiGetStyle(BORDER, BORDER_COLOR_DISABLED)), backColor);
    GuiDrawText(message, rect, TEXT_ALIGN_CENTER, GetColor(GuiGetStyle(DEFAULT, TEXT_COLOR_DISABLED)));

    GuiSetStyle(DEFAULT, TEXT_ALIGNMENT_VERTICAL, prevAlign);
}

static ScrollListState BeginScrollList(UiContext *ui, int itemCount, int visibleRows, int rowHeight, int bottomPad,
                                       Vector2 *scroll, Rectangle *panelView) {
    Rectangle scrollRect =
        (Rectangle){ui->uiLeft - 1, ui->uiTop - 1, ui->uiWidth - 2 * ui->margin + 2, visibleRows * (rowHeight + 2)};
    Rectangle contentRect = scrollRect;
    contentRect.x += 1;
    contentRect.y += 1;
    int scrollBarWidth = GuiGetStyle(LISTVIEW, SCROLLBAR_WIDTH) + 2 * GuiGetStyle(DEFAULT, BORDER_WIDTH);
    contentRect.width -= scrollBarWidth + 2;
    contentRect.height = itemCount * (rowHeight + 2);

    GuiScrollPanel(scrollRect, NULL, contentRect, scroll, panelView);

    if (contentRect.height < scrollRect.height) {
        GuiDrawRectangle((Rectangle){scrollRect.x + scrollRect.width - scrollBarWidth, scrollRect.y + 1,
                                     scrollBarWidth - 1, scrollRect.height - 2},
                         0, WHITE, GetColor(GuiGetStyle(DEFAULT, BASE_COLOR_NORMAL)));
    }

    ui->uiTop += (int)scrollRect.height + bottomPad;

    bool lockOutside = !CheckCollisionPointRec(GetMousePosition(), scrollRect) && !GuiIsLocked();
    if (lockOutside) {
        GuiLock();
    }
    BeginScissorMode(panelView->x, panelView->y, panelView->width, panelView->height);

    return (ScrollListState){
        .contentRect = contentRect,
        .scrollTop = (int)(contentRect.y + scroll->y),
        .rowHeight = rowHeight,
        .lockedOutside = lockOutside,
    };
}

static void EndScrollList(const ScrollListState *list) {
    EndScissorMode();
    if (list->lockedOutside) {
        GuiUnlock();
    }
}

static bool DrawSelectableListItem(Rectangle rect, const char *label, bool active) {
    bool hovered = !GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), rect);
    bool clicked = hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);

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
    return clicked;
}

static Model *GetActiveModel(Scene *scene) {
    if (arrlen(scene->models) > 0 && scene->activeModelIndex >= 0 && scene->activeModelIndex < arrlen(scene->models)) {
        return &scene->models[scene->activeModelIndex];
    }
    return NULL;
}

static Camera *GetActiveCamera(Scene *scene) {
    if (arrlen(scene->cameras) > 0 && scene->activeCameraIndex >= 0 &&
        scene->activeCameraIndex < arrlen(scene->cameras)) {
        return &scene->cameras[scene->activeCameraIndex];
    }
    return NULL;
}

static LightSource *GetActiveLight(Scene *scene) {
    if (arrlen(scene->lights) > 0 && scene->activeLightIndex >= 0 && scene->activeLightIndex < arrlen(scene->lights)) {
        return &scene->lights[scene->activeLightIndex];
    }
    return NULL;
}

// ============================================================================
// Keyboard & mouse viewport input handling
// ============================================================================

static void ApplyTranslationDelta(Vec3 *targetPos, Camera *activeCam, bool controlActiveModel, Vec3 localDelta,
                                  bool relativeToCamera) {
    Vec3 worldDelta = TransformDeltaByCamera(localDelta, activeCam, relativeToCamera);
    *targetPos = V3Add(*targetPos, worldDelta);
    if (!controlActiveModel && activeCam != NULL) {
        activeCam->target = V3Add(activeCam->target, worldDelta);
    }
}

static void ApplyRotationDelta(Vec3 *targetRot, Camera *activeCam, bool controlActiveModel, Vec3 localDelta,
                               bool relativeToCamera) {
    Vec3 worldRotDelta = TransformDeltaByCamera(localDelta, activeCam, relativeToCamera);
    *targetRot = V3Add(*targetRot, worldRotDelta);
    if (!controlActiveModel && activeCam != NULL) {
        SyncCameraVectorsFromRotation(activeCam);
    }
}

static void HandleSceneInput(UiContext *ui) {
    if (GuiIsLocked()) {
        return;
    }

    if (IsKeyPressed(KEY_TAB)) {
        ui->activateBox = true;
        *ui->activeBoxId += (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)) ? -1 : 1;
    }
    if (IsKeyPressed(KEY_ESCAPE)) {
        *ui->activeBoxId = -1;
        ui->activateBox = false;
    }
    if (*ui->activeBoxId != -1) {
        GuiLock();
        return;
    }

    Scene *scene = ui->scene;
    if (IsKeyPressed(KEY_GRAVE)) {
        *ui->showInterface = !(*ui->showInterface);
    }
    if (IsKeyPressed(KEY_M)) {
        *ui->controlActiveModel = !(*ui->controlActiveModel);
    }
    if (IsKeyPressed(KEY_G)) {
        *ui->relativeToCamera = !(*ui->relativeToCamera);
    }

    Camera *activeCam = GetActiveCamera(scene);
    Model *activeMod = GetActiveModel(scene);
    bool controlMod = *ui->controlActiveModel;
    bool relCam = *ui->relativeToCamera;

    if (IsKeyPressed(KEY_F) && activeCam != NULL && activeMod != NULL) {
        FocusCameraOnPoint(activeCam, activeMod->position);
    }

    Vec3 *targetPos = NULL;
    Vec3 *targetRot = NULL;
    if (controlMod && activeMod != NULL) {
        targetPos = &activeMod->position;
        targetRot = &activeMod->rotation;
    } else if (!controlMod && activeCam != NULL) {
        targetPos = &activeCam->Position;
        targetRot = &activeCam->rotation;
    }
    if (targetPos == NULL || targetRot == NULL) {
        return;
    }

    Vec3 prevModPos = activeMod ? activeMod->position : (Vec3){0};
    Vec3 prevModRot = activeMod ? activeMod->rotation : (Vec3){0};
    Vec3 prevModScale = activeMod ? activeMod->scale : (Vec3){0};

    float dt = GetFrameTime();
    if (dt <= 0.0f) {
        dt = 1.0f / 60.0f;
    }
    float stepScale = (scene->step > 0.0f) ? scene->step : 1.0f;
    float speedMult = (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)) ? 3.0f : 1.0f;
    float step = stepScale * speedMult * dt;

    // Keyboard translation: WASD + Space (up) + Ctrl (down)
    Vec3 moveDelta = {0.0f, 0.0f, 0.0f};
    if (IsKeyDown(KEY_D)) {
        moveDelta.x += step;
    }
    if (IsKeyDown(KEY_A)) {
        moveDelta.x -= step;
    }
    if (IsKeyDown(KEY_SPACE)) {
        moveDelta.y += step;
    }
    if (IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL)) {
        moveDelta.y -= step;
    }
    if (IsKeyDown(KEY_W)) {
        moveDelta.z -= step;
    }
    if (IsKeyDown(KEY_S)) {
        moveDelta.z += step;
    }
    if (V3LengthSquared(moveDelta) > EPSILON) {
        ApplyTranslationDelta(targetPos, activeCam, controlMod, moveDelta, relCam);
    }

    // Keyboard rotation: Arrows (pitch/yaw) + Q/E (roll)
    Vec3 rotDelta = {0.0f, 0.0f, 0.0f};
    if (IsKeyDown(KEY_UP)) {
        rotDelta.x -= step;
    }
    if (IsKeyDown(KEY_DOWN)) {
        rotDelta.x += step;
    }
    if (IsKeyDown(KEY_LEFT)) {
        rotDelta.y += step;
    }
    if (IsKeyDown(KEY_RIGHT)) {
        rotDelta.y -= step;
    }
    if (IsKeyDown(KEY_Q)) {
        rotDelta.z += step;
    }
    if (IsKeyDown(KEY_E)) {
        rotDelta.z -= step;
    }
    if (V3LengthSquared(rotDelta) > EPSILON) {
        ApplyRotationDelta(targetRot, activeCam, controlMod, rotDelta, relCam);
    }

    // Zoom: '+' and '-'
    bool zoomIn = IsKeyDown(KEY_EQUAL) || IsKeyDown(KEY_KP_ADD);
    bool zoomOut = IsKeyDown(KEY_MINUS) || IsKeyDown(KEY_KP_SUBTRACT);
    if (zoomIn || zoomOut) {
        float zoomFactor = MAX(0.01f, 1.0f + (zoomIn ? 1.0f : -1.0f) * step);
        if (controlMod && activeMod != NULL) {
            activeMod->scale = V3MulS(activeMod->scale, zoomFactor);
        } else if (!controlMod && activeCam != NULL) {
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

    // Mouse viewport controls (outside UI panel)
    bool mouseInUi = (*ui->showInterface) && CheckCollisionPointRec(GetMousePosition(), ui->uiRect);
    bool mouseInToggle = CheckCollisionPointRec(GetMousePosition(), (Rectangle){0, 0, 20, 20});
    if (!mouseInUi && !mouseInToggle) {
        Vector2 mouseDelta = GetMouseDelta();
        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT) && (mouseDelta.x != 0.0f || mouseDelta.y != 0.0f)) {
            Vec3 dragMove = {mouseDelta.x * 0.01f * stepScale, -mouseDelta.y * 0.01f * stepScale, 0.0f};
            ApplyTranslationDelta(targetPos, activeCam, controlMod, dragMove, relCam);
        }
        if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT) && (mouseDelta.x != 0.0f || mouseDelta.y != 0.0f)) {
            Vec3 dragRot = {-mouseDelta.y * 0.01f, -mouseDelta.x * 0.01f, 0.0f};
            ApplyRotationDelta(targetRot, activeCam, controlMod, dragRot, relCam);
        }
        float wheel = GetMouseWheelMove();
        if (wheel != 0.0f) {
            Vec3 wheelMove = {0.0f, 0.0f, -wheel * 0.25f * stepScale};
            ApplyTranslationDelta(targetPos, activeCam, controlMod, wheelMove, relCam);
        }
    }

    if (controlMod && activeMod != NULL &&
        (!V3Eq(prevModPos, activeMod->position) || !V3Eq(prevModRot, activeMod->rotation) ||
         !V3Eq(prevModScale, activeMod->scale))) {
        activeMod->modelTransform = CalcModelTransform(activeMod);
    }
}

// ============================================================================
// UI Sections
// ============================================================================

static void DrawTopToolbar(UiContext *ui) {
    RenderSettings *settings = ui->settings;
    Scene *scene = ui->scene;
    int sz = ui->iconButtonSize;
    float left = (float)ui->uiLeft;

    { // Play/Pause time
        Rectangle rect = (Rectangle){left, ui->uiTop, sz, sz};
        left += sz + 2;
        SetTooltipIfHovered(ui, rect, "Advance time");
        if (GuiButton(rect, GuiIconText(scene->advanceTime ? ICON_PLAYER_PAUSE : ICON_PLAYER_PLAY, NULL))) {
            scene->advanceTime = !scene->advanceTime;
        }
    }
    { // Rendering method cycle
        static const int methodIcons[RENDERING_METHOD_COUNT] = {
            [RENDERING_METHOD_SOFTWARE] = ICON_PENCIL_BIG,
            [RENDERING_METHOD_OPENGL] = ICON_CPU,
            [RENDERING_METHOD_RAYTRACING] = ICON_LASER,
        };
        static const char *methodTips[RENDERING_METHOD_COUNT] = {
            [RENDERING_METHOD_SOFTWARE] = "Switch to OpenGL rendering",
            [RENDERING_METHOD_OPENGL] = "Switch to raytracing",
            [RENDERING_METHOD_RAYTRACING] = "Switch to software rendering",
        };
        int method = (settings->renderingMethod >= 0 && settings->renderingMethod < RENDERING_METHOD_COUNT)
            ? settings->renderingMethod
            : 0;
        Rectangle rect = (Rectangle){left, ui->uiTop, sz, sz};
        left += sz + 2;
        SetTooltipIfHovered(ui, rect, methodTips[method]);
        if (GuiButton(rect, GuiIconText(methodIcons[method], NULL))) {
            settings->renderingMethod = (RenderingMethod)((method + 1) % RENDERING_METHOD_COUNT);
        }
    }
    { // Background color quick button
        Rectangle rect = (Rectangle){left, ui->uiTop, sz, sz};
        left += sz + 2;
        SetTooltipIfHovered(ui, rect, "Background color");
        if (GuiButton(rect, GuiIconText(ICON_COLOR_BUCKET, NULL))) {
            *ui->colorPickerValue = &settings->backgroundColor;
            *ui->colorPickerValue3 = NULL;
            *ui->colorPickerX = (int)left + 8;
            *ui->colorPickerY = ui->uiTop + 8;
        }
        GuiDrawRectangle(rect, 3, ColorFromV4(settings->backgroundColor), BLANK);
    }
    { // Wireframe color quick button
        Rectangle rect = (Rectangle){left, ui->uiTop, sz, sz};
        left += sz + 2;
        SetTooltipIfHovered(ui, rect, "Wireframe color");
        if (GuiButton(rect, GuiIconText(ICON_BRUSH_CLASSIC, NULL))) {
            *ui->colorPickerValue = &settings->wireframeColor;
            *ui->colorPickerValue3 = NULL;
            *ui->colorPickerX = (int)left + 8;
            *ui->colorPickerY = ui->uiTop + 8;
        }
        GuiDrawRectangle(rect, 3, ColorFromV4(settings->wireframeColor), BLANK);
    }
    { // Debug layer toggle
        Rectangle rect = (Rectangle){left, ui->uiTop, sz, sz};
        left += sz + 2;
        SetTooltipIfHovered(ui, rect, settings->showDebugLayer ? "Hide debug layer" : "Show debug layer");
        GuiToggle(rect, GuiIconText(ICON_LAYERS2, NULL), &settings->showDebugLayer);
    }
    { // World vs. camera-relative movement toggle
        Rectangle rect = (Rectangle){left, ui->uiTop, sz, sz};
        left += sz + 2;
        SetTooltipIfHovered(ui, rect,
                            *ui->relativeToCamera ? "Movement: Relative to Active Camera (Shortcut: G)"
                                                  : "Movement: World Coordinates (Shortcut: G)");
        GuiToggle(rect, GuiIconText(*ui->relativeToCamera ? ICON_CAMERA : ICON_BOX_GRID, NULL), ui->relativeToCamera);
    }

    BOX_FLOAT(ui, &scene->step, &left, ui->uiTop + 4, "Set the step size when moving with WASD");
    GuiCheckBox((Rectangle){left, ui->uiTop + 4, 14, 14}, "Show Problem Pixel", &settings->showProblem);
    left += 128;
    if (settings->showProblem) {
        BOX_INT(ui, &settings->problemX, &left, ui->uiTop + 4, "Problem Pixel X");
        BOX_INT(ui, &settings->problemY, &left, ui->uiTop + 4, "Problem Pixel Y");
    }

    ui->uiTop += sz + ui->margin;
}

static void DrawModelControlsSection(UiContext *ui) {
    static bool showModelControls = true;
    if (!DrawSectionHeader(ui, "Model Controls", &showModelControls)) {
        return;
    }

    Scene *scene = ui->scene;
    int m = ui->margin;

    { // Action row: Open OBJ, Add Cube, Add Sphere, Control Active Model toggle
        float left = (float)(ui->uiLeft + m);
        int right = (int)(ui->uiRect.x + ui->uiRect.width) - m;

        const char *openLabel = GuiIconText(ICON_FOLDER_FILE_OPEN, "Open OBJ");
        Rectangle openRect = (Rectangle){left, ui->uiTop, m + GuiGetTextWidth(openLabel), 2 * m};
        left += openRect.width + 2;
        if (GuiButton(openRect, openLabel)) {
            const char *modelDir = TextFormat("%s" PATH_SEPERATOR "models", GetApplicationDirectory());
            *ui->fileDialogState = InitGuiWindowFileDialog(modelDir);
            ui->fileDialogState->windowActive = true;
            strcpy(ui->fileDialogState->filterExt, "obj");
            *ui->fileDialogOperation = FILE_DIALOG_LOAD_MODEL;
        }

        Rectangle ctrlRect = (Rectangle){right - ui->iconButtonSize, ui->uiTop, ui->iconButtonSize, ui->iconButtonSize};
        SetTooltipIfHovered(ui, ctrlRect, "Control active model (Shortcut: M) - WASD/Space/Ctrl, QE/Arrows, Drag");
        GuiToggle(ctrlRect, GuiIconText(ICON_PLAYER, NULL), ui->controlActiveModel);

        Rectangle cubeRect = (Rectangle){left, ui->uiTop, 2 * m, 2 * m};
        left += cubeRect.width + 2;
        SetTooltipIfHovered(ui, cubeRect, "Add Cube");
        if (GuiButton(cubeRect, GuiIconText(ICON_CUBE, NULL))) {
            AddModel(scene, MakePrimativeCube());
            scene->activeModelIndex = (int)arrlen(scene->models) - 1;
        }

        Rectangle sphereRect = (Rectangle){left, ui->uiTop, 2 * m, 2 * m};
        SetTooltipIfHovered(ui, sphereRect, "Add Sphere");
        if (GuiButton(sphereRect, GuiIconText(ICON_SPHERE, NULL))) {
            AddModel(scene, MakePrimativeSphere());
            scene->activeModelIndex = (int)arrlen(scene->models) - 1;
        }
    }
    ui->uiTop += 2 * m + m / 2;

    { // Active model inspector (transform, shading, material)
        Model dummyModel = {.scale = {1.0f, 1.0f, 1.0f}};
        Model *activeModel = GetActiveModel(scene);
        bool locked = false;
        if (activeModel == NULL) {
            activeModel = &dummyModel;
            locked = !GuiIsLocked();
            if (locked) {
                GuiLock();
            }
        }

        const float rowHeight = 18.0f;
        float controlTop = (float)ui->uiTop;
        Vec3 prevPos = activeModel->position;
        Vec3 prevRot = activeModel->rotation;
        Vec3 prevScale = activeModel->scale;

        { // Position
            float left = (float)(ui->uiLeft + m);
            DrawRowLabel(&left, ui->uiTop, 80, "position: ");
            BOX_VEC3(ui, &activeModel->position, &left, ui->uiTop, "Model Position X", "Model Position Y",
                     "Model Position Z");
            ui->uiTop += (int)rowHeight;
        }
        { // Rotation
            float left = (float)(ui->uiLeft + m);
            DrawRowLabel(&left, ui->uiTop, 80, "rotation: ");
            BOX_VEC3(ui, &activeModel->rotation, &left, ui->uiTop, "Model Rotation X (rad)", "Model Rotation Y (rad)",
                     "Model Rotation Z (rad)");
            ui->uiTop += (int)rowHeight;
        }
        { // Scale + Uniform lock
            static bool uniformScale = false;
            float left = (float)(ui->uiLeft + m);
            DrawRowLabel(&left, ui->uiTop, 80, "scale: ");
            BOX_VEC3(ui, &activeModel->scale, &left, ui->uiTop, "Model Scale X", "Model Scale Y", "Model Scale Z");
            left += 6;
            GuiCheckBox((Rectangle){left, ui->uiTop + 1, 14, 14}, "Uniform", &uniformScale);

            if (uniformScale) {
                if (activeModel->scale.x != prevScale.x) {
                    activeModel->scale.y = activeModel->scale.z = activeModel->scale.x;
                } else if (activeModel->scale.y != prevScale.y) {
                    activeModel->scale.x = activeModel->scale.z = activeModel->scale.y;
                } else if (activeModel->scale.z != prevScale.z) {
                    activeModel->scale.x = activeModel->scale.y = activeModel->scale.z;
                }
            }
            ui->uiTop += (int)rowHeight;
        }
        { // Shading mode toggles
            float left = (float)(ui->uiLeft + m);
            DrawRowLabel(&left, ui->uiTop, 80, "shading: ");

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
            for (int mode = 0; mode < SHADING_MODE_COUNT; ++mode) {
                Rectangle modeRect = (Rectangle){left, ui->uiTop, 64, 16};
                bool isSelected = (activeModel->shadingMode == (ShadingMode)mode);
                bool toggled = isSelected;
                SetTooltipIfHovered(ui, modeRect, shadingTips[mode]);
                GuiToggle(modeRect, shadingNames[mode], &toggled);
                if (toggled && !isSelected) {
                    activeModel->shadingMode = (ShadingMode)mode;
                }
                left += modeRect.width + 4;
            }
            ui->uiTop += (int)rowHeight;
        }
        { // Material colors & shininess
            float left = (float)(ui->uiLeft + m);
            DrawRowLabel(&left, ui->uiTop, 80, "material: ");

            Vec3 *matColors[4] = {
                &activeModel->material.ambientColor,
                &activeModel->material.emissiveColor,
                &activeModel->material.diffuseColor,
                &activeModel->material.specularColor,
            };
            const char *matLabels[4] = {"A", "E", "D", "S"};
            const char *matTips[4] = {
                "Material Ambient Color",
                "Material Emissive Color",
                "Material Diffuse Color",
                "Material Specular Color",
            };
            for (int i = 0; i < 4; ++i) {
                Rectangle lblRect = (Rectangle){left, ui->uiTop, 10, 16};
                GuiDrawText(matLabels[i], lblRect, TEXT_ALIGN_LEFT, GetColor(GuiGetStyle(DEFAULT, TEXT)));
                left += lblRect.width + 1;

                Rectangle swatchRect = (Rectangle){left, ui->uiTop, 18, 16};
                left += swatchRect.width + 6;
                DrawColorSwatchV3(ui, swatchRect, 2, matColors[i], matTips[i], activeModel != &dummyModel);
            }

            DrawRowLabel(&left, ui->uiTop, 38, "shine:");
            BOX_FLOAT_CLAMP0(ui, &activeModel->material.shininess, &left, ui->uiTop,
                             "Material Shininess (Phong specular exponent, >= 1)");
            if (activeModel->material.shininess < 1.0f) {
                activeModel->material.shininess = 1.0f;
            }
            ui->uiTop += (int)rowHeight;
        }

        if (activeModel != &dummyModel &&
            (!V3Eq(prevPos, activeModel->position) || !V3Eq(prevRot, activeModel->rotation) ||
             !V3Eq(prevScale, activeModel->scale))) {
            activeModel->modelTransform = CalcModelTransform(activeModel);
        }
        if (activeModel == &dummyModel) {
            DrawDisabledOverlay(ui, controlTop, "No model selected");
        }
        ui->uiTop += m / 2;

        if (locked) {
            GuiUnlock();
        }
    }

    { // Scrollable model list
        static Rectangle modelPanelView = {0};
        static Vector2 panelScroll = {0, 0};
        int modelCount = (int)arrlen(scene->models);
        ScrollListState list = BeginScrollList(ui, modelCount, 4, 2 * m, 4, &panelScroll, &modelPanelView);

        for (int i = 0; i < modelCount; ++i) {
            Model *model = &scene->models[i];
            int left = (int)list.contentRect.x;
            int right = (int)(list.contentRect.x + list.contentRect.width);
            int rh = list.rowHeight;

            Rectangle eyeRect = (Rectangle){left, list.scrollTop, rh, rh};
            left += rh + 2;
            SetTooltipIfHovered(ui, eyeRect, "Hide/Show Model");
            GuiToggle(eyeRect, GuiIconText(model->hidden ? ICON_EYE_OFF : ICON_EYE_ON, NULL), &model->hidden);

            Rectangle delRect = (Rectangle){right - rh, list.scrollTop, rh, rh};
            right -= rh + 2;
            SetTooltipIfHovered(ui, delRect, "Delete Model");
            if (GuiButton(delRect, GuiIconText(ICON_BIN, NULL))) {
                RemoveModel(scene, i);
                if (scene->activeModelIndex >= i) {
                    scene->activeModelIndex -= 1;
                }
                break;
            }

            Rectangle focusRect = (Rectangle){right - rh, list.scrollTop, rh, rh};
            right -= rh + 2;
            SetTooltipIfHovered(ui, focusRect, "Focus Active Camera on Model");
            if (GuiButton(focusRect, GuiIconText(ICON_TARGET, NULL))) {
                Camera *cam = GetActiveCamera(scene);
                if (cam != NULL) {
                    FocusCameraOnPoint(cam, model->position);
                }
            }

            Rectangle bboxRect = (Rectangle){right - rh, list.scrollTop, rh, rh};
            right -= rh + 2;
            SetTooltipIfHovered(ui, bboxRect, "Toggle Bounding Box");
            GuiToggle(bboxRect, GuiIconText(ICON_BOX_CORNERS_SMALL, NULL), &model->showBoundingBox);

            Rectangle itemRect = (Rectangle){left, list.scrollTop, right - left, rh};
            if (DrawSelectableListItem(itemRect, TextFormat(" Model %3d", i), i == scene->activeModelIndex)) {
                scene->activeModelIndex = (scene->activeModelIndex != i) ? i : -1;
            }
            list.scrollTop += rh + 2;
        }
        EndScrollList(&list);
    }
}

static void DrawCameraControlsSection(UiContext *ui) {
    static bool showCameraControls = true;
    if (!DrawSectionHeader(ui, "Camera Controls", &showCameraControls)) {
        return;
    }

    Scene *scene = ui->scene;
    int m = ui->margin;

    { // Action row: Add Camera, Focus Model, Control Active Camera toggle
        float left = (float)(ui->uiLeft + m);
        int right = (int)(ui->uiRect.x + ui->uiRect.width) - m;

        const char *addLabel = GuiIconText(ICON_CAMERA, "Add Camera");
        Rectangle addRect = (Rectangle){left, ui->uiTop, m + GuiGetTextWidth(addLabel), 2 * m};
        left += addRect.width + 2;
        SetTooltipIfHovered(ui, addRect, "Add a new camera to the scene");
        if (GuiButton(addRect, addLabel)) {
            AddCamera(scene, MakeDefaultCamera());
            scene->activeCameraIndex = (int)arrlen(scene->cameras) - 1;
        }

        const char *focusLabel = GuiIconText(ICON_TARGET, "Focus Model");
        Rectangle focusRect = (Rectangle){left, ui->uiTop, m + GuiGetTextWidth(focusLabel), 2 * m};
        SetTooltipIfHovered(ui, focusRect, "Focus active camera on active model (Shortcut: F)");
        if (GuiButton(focusRect, focusLabel)) {
            Camera *cam = GetActiveCamera(scene);
            Model *mod = GetActiveModel(scene);
            if (cam != NULL && mod != NULL) {
                FocusCameraOnPoint(cam, mod->position);
            }
        }

        Rectangle ctrlRect = (Rectangle){right - ui->iconButtonSize, ui->uiTop, ui->iconButtonSize, ui->iconButtonSize};
        SetTooltipIfHovered(ui, ctrlRect,
                            "Control active camera (Default, Shortcut: M) - WASD/Space/Ctrl, QE/Arrows, Drag");
        bool controlCamera = !(*ui->controlActiveModel);
        GuiToggle(ctrlRect, GuiIconText(ICON_PLAYER, NULL), &controlCamera);
        *ui->controlActiveModel = !controlCamera;
    }
    ui->uiTop += 2 * m + m / 2;

    { // Active camera inspector
        Camera dummyCam = MakeDefaultCamera();
        Camera *activeCamera = GetActiveCamera(scene);
        if (activeCamera == NULL) {
            activeCamera = &dummyCam;
        }
        const int rowHeight = 18;

        { // Position
            float left = (float)(ui->uiLeft + m);
            DrawRowLabel(&left, ui->uiTop, 80, "position: ");
            BOX_VEC3(ui, &activeCamera->Position, &left, ui->uiTop, "Camera Position X", "Camera Position Y",
                     "Camera Position Z");
            ui->uiTop += rowHeight;
        }
        { // Rotation
            float left = (float)(ui->uiLeft + m);
            DrawRowLabel(&left, ui->uiTop, 80, "rotation: ");
            Vec3 prevRot = activeCamera->rotation;
            BOX_VEC3(ui, &activeCamera->rotation, &left, ui->uiTop, "Camera Pitch / Rotation X (rad)",
                     "Camera Yaw / Rotation Y (rad)", "Camera Roll / Rotation Z (rad)");
            if (!V3Eq(prevRot, activeCamera->rotation)) {
                SyncCameraVectorsFromRotation(activeCamera);
            }
            ui->uiTop += rowHeight;
        }
        { // Target
            float left = (float)(ui->uiLeft + m);
            DrawRowLabel(&left, ui->uiTop, 80, "target: ");
            BOX_VEC3(ui, &activeCamera->target, &left, ui->uiTop, "Camera Target X", "Camera Target Y",
                     "Camera Target Z");
            ui->uiTop += rowHeight;
        }
        { // Up vector
            float left = (float)(ui->uiLeft + m);
            DrawRowLabel(&left, ui->uiTop, 80, "up: ");
            BOX_VEC3(ui, &activeCamera->up, &left, ui->uiTop, "Camera Up Vector X", "Camera Up Vector Y",
                     "Camera Up Vector Z");
            ui->uiTop += rowHeight;
        }
        { // Projection type & zNear / zFar
            float left = (float)(ui->uiLeft + m);
            DrawRowLabel(&left, ui->uiTop, 80, "proj / z: ");

            const char *projLabel = (activeCamera->pType == PTPerspective) ? "Perspective" : "Orthographic";
            Rectangle projRect = (Rectangle){left, ui->uiTop, 84, 16};
            left += projRect.width + 4;
            SetTooltipIfHovered(ui, projRect, "Click to toggle Perspective / Orthographic projection");
            if (GuiButton(projRect, projLabel)) {
                activeCamera->pType = (activeCamera->pType == PTPerspective) ? PTOrthographic : PTPerspective;
            }

            BOX_FLOAT_CLAMP0(ui, &activeCamera->zNear, &left, ui->uiTop, "Near clipping plane (zNear)");
            BOX_FLOAT_CLAMP0(ui, &activeCamera->zFar, &left, ui->uiTop, "Far clipping plane (zFar)");
            ui->uiTop += rowHeight;
        }
        { // FoV (Perspective) or L/R/B/T (Orthographic)
            float left = (float)(ui->uiLeft + m);
            if (activeCamera->pType == PTPerspective) {
                DrawRowLabel(&left, ui->uiTop, 80, "fov (rad): ");
                BOX_FLOAT_CLAMP0(ui, &activeCamera->fov, &left, ui->uiTop, "Field of View in radians");
            } else {
                DrawRowLabel(&left, ui->uiTop, 80, "L/R/B/T: ");
                BOX_FLOAT(ui, &activeCamera->left, &left, ui->uiTop, "Ortho Left");
                BOX_FLOAT(ui, &activeCamera->right, &left, ui->uiTop, "Ortho Right");
                BOX_FLOAT(ui, &activeCamera->bottom, &left, ui->uiTop, "Ortho Bottom");
                BOX_FLOAT(ui, &activeCamera->top, &left, ui->uiTop, "Ortho Top");
            }
            ui->uiTop += rowHeight + m / 2;
        }
    }

    { // Scrollable camera list
        static Rectangle camPanelView = {0};
        static Vector2 camPanelScroll = {0, 0};
        int cameraCount = (int)arrlen(scene->cameras);
        ScrollListState list = BeginScrollList(ui, cameraCount, 3, 2 * m, 2, &camPanelScroll, &camPanelView);

        for (int i = 0; i < cameraCount; ++i) {
            int left = (int)list.contentRect.x;
            int right = (int)(list.contentRect.x + list.contentRect.width);
            int rh = list.rowHeight;

            Rectangle delRect = (Rectangle){right - rh, list.scrollTop, rh, rh};
            right -= rh + 2;
            SetTooltipIfHovered(ui, delRect, (cameraCount > 1) ? "Delete Camera" : "Cannot delete the only camera");
            if (GuiButton(delRect, GuiIconText(ICON_BIN, NULL)) && cameraCount > 1) {
                RemoveCamera(scene, i);
                if (scene->activeCameraIndex >= arrlen(scene->cameras)) {
                    scene->activeCameraIndex = (int)arrlen(scene->cameras) - 1;
                }
                break;
            }

            const char *projTag = (scene->cameras[i].pType == PTPerspective) ? "Persp" : "Ortho";
            Rectangle itemRect = (Rectangle){left, list.scrollTop, right - left, rh};
            if (DrawSelectableListItem(itemRect, TextFormat(" Camera %2d (%s)", i, projTag),
                                       i == scene->activeCameraIndex)) {
                scene->activeCameraIndex = i;
            }
            list.scrollTop += rh + 2;
        }
        EndScrollList(&list);
    }
}

static void DrawOverlaysSection(UiContext *ui) {
    static bool showOverlays = true;
    if (!DrawSectionHeader(ui, "Overlays", &showOverlays)) {
        return;
    }

    RenderSettings *settings = ui->settings;
    int m = ui->margin;
    const int rowHeight = 18;

    { // Scene overlays row
        float left = (float)(ui->uiLeft + m);
        GuiCheckBox((Rectangle){left, ui->uiTop + 1, 14, 14}, "Cameras", &settings->showCameras);
        left += 78;
        GuiCheckBox((Rectangle){left, ui->uiTop + 1, 14, 14}, "Axes", &settings->showWorldAxes);
        left += 56;
        GuiCheckBox((Rectangle){left, ui->uiTop + 1, 14, 14}, "Stats", &settings->showStats);
        left += 58;
        GuiCheckBox((Rectangle){left, ui->uiTop + 1, 14, 14}, "Wireframe", &settings->showWireframe);
        left += 86;
        GuiCheckBox((Rectangle){left, ui->uiTop + 1, 14, 14}, "All BBox", &settings->showBoundingBox);
        ui->uiTop += rowHeight;
    }
    { // Active model overlays row
        Model dummyModel = {};
        Model *activeModel = GetActiveModel(ui->scene);
        bool locked = false;
        if (activeModel == NULL) {
            activeModel = &dummyModel;
            locked = !GuiIsLocked();
            if (locked) {
                GuiLock();
            }
        }

        float left = (float)(ui->uiLeft + m);
        GuiCheckBox((Rectangle){left, ui->uiTop + 1, 14, 14}, "BBox", &activeModel->showBoundingBox);
        left += 60;
        GuiCheckBox((Rectangle){left, ui->uiTop + 1, 14, 14}, "V-Norm", &activeModel->showVertexNormals);
        left += 72;
        GuiCheckBox((Rectangle){left, ui->uiTop + 1, 14, 14}, "F-Norm", &activeModel->showFaceNormals);
        left += 74;

        if (locked) {
            GuiUnlock();
        }

        DrawRowLabel(&left, ui->uiTop, 56, "normLen: ");
        BOX_FLOAT_CLAMP0(ui, &settings->normalLength, &left, ui->uiTop, "Drawn normal vector length");
        ui->uiTop += rowHeight + m / 2;
    }
}

static void DrawRenderSettingsSection(UiContext *ui) {
    static bool showRenderSettings = true;
    if (!DrawSectionHeader(ui, "Render Settings", &showRenderSettings)) {
        return;
    }

    RenderSettings *settings = ui->settings;
    int m = ui->margin;
    const int rowHeight = 18;

    { // Color swatches row
        float left = (float)(ui->uiLeft + m);
        DrawRowLabel(&left, ui->uiTop + 4, 52, "colors: ");

        Vec4 *colorPtrs[] = {
            &settings->backgroundColor,  &settings->wireframeColor,    &settings->activeModelColor,
            &settings->boundingBoxColor, &settings->vertexNormalColor, &settings->faceNormalColor,
        };
        const char *colorTips[] = {
            "Background Color",   "Wireframe Color",     "Active Model Color",
            "Bounding Box Color", "Vertex Normal Color", "Face Normal Color",
        };
        int colorCount = (int)(sizeof(colorPtrs) / sizeof(colorPtrs[0]));
        for (int i = 0; i < colorCount; ++i) {
            Rectangle rect = (Rectangle){left, ui->uiTop, ui->iconButtonSize, ui->iconButtonSize};
            left += ui->iconButtonSize + 4;
            DrawColorSwatchV4(ui, rect, 3, colorPtrs[i], colorTips[i]);
        }
        ui->uiTop += ui->iconButtonSize + 4;
    }
    { // Viewport scale row
        float left = (float)(ui->uiLeft + m);
        GuiCheckBox((Rectangle){left, ui->uiTop + 1, 14, 14}, "Scale Win", &settings->scaleWithWindow);
        left += 96;
        DrawRowLabel(&left, ui->uiTop, 52, "px/unit: ");
        BOX_FLOAT_CLAMP0(ui, &settings->pixelsPerUnit, &left, ui->uiTop, "Pixels per NDC unit (fixed scale mode)");
        ui->uiTop += rowHeight;
    }
    { // Fog row
        float left = (float)(ui->uiLeft + m);
        GuiCheckBox((Rectangle){left, ui->uiTop + 1, 14, 14}, "Fog", &settings->enableFog);
        left += 54;

        Rectangle fogColorRect = (Rectangle){left, ui->uiTop, 18, 16};
        left += fogColorRect.width + 6;
        DrawColorSwatchV4(ui, fogColorRect, 2, &settings->fogColor, "Fog Color");

        DrawRowLabel(&left, ui->uiTop, 36, "near:");
        BOX_FLOAT_CLAMP0(ui, &settings->fogNear, &left, ui->uiTop, "Fog near distance");
        left += 4;
        DrawRowLabel(&left, ui->uiTop, 28, "far:");
        BOX_FLOAT_CLAMP0(ui, &settings->fogFar, &left, ui->uiTop, "Fog far distance");
        ui->uiTop += rowHeight;
    }
    { // Backface cull & SSAA row
        float left = (float)(ui->uiLeft + m);
        GuiCheckBox((Rectangle){left, ui->uiTop + 1, 14, 14}, "Backface Cull", &settings->backfaceCulling);
        left += 112;
        GuiCheckBox((Rectangle){left, ui->uiTop + 1, 14, 14}, "SSAA", &settings->enableSSAA);
        left += 60;
        BOX_INT_CLAMP(ui, &settings->ssaaFactor, 2, 4, &left, ui->uiTop, "Supersampling anti-aliasing factor (2x-4x)");
        ui->uiTop += rowHeight;
    }
    { // Solid / Z-Buffer / Clip Lines row
        float left = (float)(ui->uiLeft + m);
        GuiCheckBox((Rectangle){left, ui->uiTop + 1, 14, 14}, "Solid (Z-Buf)", &settings->showSolid);
        left += 112;
        GuiCheckBox((Rectangle){left, ui->uiTop + 1, 14, 14}, "Z-Buffer View", &settings->showZBuffer);
        left += 116;
        GuiCheckBox((Rectangle){left, ui->uiTop + 1, 14, 14}, "Clip Lines", &settings->enableLineClipping);
        ui->uiTop += rowHeight + m / 2;
    }
}

static void DrawLightControlsSection(UiContext *ui) {
    static bool showLightControls = true;
    if (!DrawSectionHeader(ui, "Light Controls", &showLightControls)) {
        return;
    }

    Scene *scene = ui->scene;
    int m = ui->margin;
    static const char *lightTypeNames[LIGHT_TYPE_COUNT] = {
        [LIGHT_AMBIENT] = "Ambient",
        [LIGHT_POINT] = "Point",
        [LIGHT_PARALLEL] = "Parallel",
    };

    { // Add light buttons
        float left = (float)(ui->uiLeft + m);
        static const char *addLightLabels[LIGHT_TYPE_COUNT] = {
            [LIGHT_AMBIENT] = "+ Ambient",
            [LIGHT_POINT] = "+ Point",
            [LIGHT_PARALLEL] = "+ Parallel",
        };
        for (int t = 0; t < LIGHT_TYPE_COUNT; ++t) {
            Rectangle rect = (Rectangle){left, ui->uiTop, m + GuiGetTextWidth(addLightLabels[t]), 20};
            left += rect.width + 4;
            if (GuiButton(rect, addLightLabels[t])) {
                AddLight(scene, MakeDefaultLight((LightType)t));
                scene->activeLightIndex = (int)arrlen(scene->lights) - 1;
            }
        }
    }
    ui->uiTop += 24;

    { // Active light inspector
        LightSource dummyLight = MakeDefaultLight(LIGHT_POINT);
        LightSource *activeLight = GetActiveLight(scene);
        bool locked = false;
        if (activeLight == NULL) {
            activeLight = &dummyLight;
            locked = !GuiIsLocked();
            if (locked) {
                GuiLock();
            }
        }

        const int rowHeight = 18;
        { // Type, enabled, color, intensity
            float left = (float)(ui->uiLeft + m);
            int lt = (activeLight->type >= 0 && activeLight->type < LIGHT_TYPE_COUNT) ? activeLight->type : 0;
            Rectangle typeRect = (Rectangle){left, ui->uiTop, 64, 16};
            left += typeRect.width + 4;
            SetTooltipIfHovered(ui, typeRect, "Click to cycle Ambient / Point / Parallel light");
            if (GuiButton(typeRect, lightTypeNames[lt])) {
                activeLight->type = (LightType)((lt + 1) % LIGHT_TYPE_COUNT);
            }

            GuiCheckBox((Rectangle){left, ui->uiTop + 1, 14, 14}, "On", &activeLight->enabled);
            left += 42;

            Rectangle colRect = (Rectangle){left, ui->uiTop, 18, 16};
            left += colRect.width + 6;
            DrawColorSwatchV4(ui, colRect, 2, &activeLight->color, "Light Color");

            DrawRowLabel(&left, ui->uiTop, 56, "intensity:");
            BOX_FLOAT_CLAMP0(ui, &activeLight->intensity, &left, ui->uiTop, "Light intensity");
            ui->uiTop += rowHeight;
        }

        if (activeLight->type == LIGHT_POINT) {
            float left = (float)(ui->uiLeft + m);
            DrawRowLabel(&left, ui->uiTop, 80, "position: ");
            BOX_VEC3(ui, &activeLight->position, &left, ui->uiTop, "Light Position X", "Light Position Y",
                     "Light Position Z");
            ui->uiTop += rowHeight;
        } else if (activeLight->type == LIGHT_PARALLEL) {
            float left = (float)(ui->uiLeft + m);
            DrawRowLabel(&left, ui->uiTop, 80, "direction: ");
            BOX_VEC3(ui, &activeLight->direction, &left, ui->uiTop, "Light Direction X", "Light Direction Y",
                     "Light Direction Z");
            ui->uiTop += rowHeight;
        }

        if (locked) {
            GuiUnlock();
        }
    }

    { // Scrollable light list
        static Rectangle lightPanelView = {0};
        static Vector2 lightPanelScroll = {0, 0};
        int lightCount = (int)arrlen(scene->lights);
        ScrollListState list = BeginScrollList(ui, lightCount, 2, 20, 2, &lightPanelScroll, &lightPanelView);

        for (int i = 0; i < lightCount; ++i) {
            LightSource *light = &scene->lights[i];
            int left = (int)list.contentRect.x;
            int right = (int)(list.contentRect.x + list.contentRect.width);
            int rh = list.rowHeight;

            Rectangle eyeRect = (Rectangle){left, list.scrollTop, rh, rh};
            left += rh + 2;
            SetTooltipIfHovered(ui, eyeRect, "Enable/Disable Light");
            GuiToggle(eyeRect, GuiIconText(light->enabled ? ICON_EYE_ON : ICON_EYE_OFF, NULL), &light->enabled);

            Rectangle delRect = (Rectangle){right - rh, list.scrollTop, rh, rh};
            right -= rh + 2;
            SetTooltipIfHovered(ui, delRect, "Delete Light");
            if (GuiButton(delRect, GuiIconText(ICON_BIN, NULL))) {
                RemoveLight(scene, i);
                if (scene->activeLightIndex >= (int)arrlen(scene->lights)) {
                    scene->activeLightIndex = (int)arrlen(scene->lights) - 1;
                }
                break;
            }

            int lt = (light->type >= 0 && light->type < LIGHT_TYPE_COUNT) ? light->type : 0;
            Rectangle itemRect = (Rectangle){left, list.scrollTop, right - left, rh};
            if (DrawSelectableListItem(itemRect, TextFormat(" Light %2d (%s)", i, lightTypeNames[lt]),
                                       i == scene->activeLightIndex)) {
                scene->activeLightIndex = i;
            }
            list.scrollTop += rh + 2;
        }
        EndScrollList(&list);
    }
}

static void DrawColorPickerPopup(UiContext *ui) {
    Vec4 *val4 = *ui->colorPickerValue;
    Vec3 *val3 = *ui->colorPickerValue3;
    if (val4 == NULL && val3 == NULL) {
        return;
    }

    int padding = GuiGetStyle(COLORPICKER, HUEBAR_PADDING) + GuiGetStyle(COLORPICKER, HUEBAR_WIDTH);
    int size = 100;
    int extraH = (val4 != NULL) ? padding : 0;
    int x = MIN(MAX(0, *ui->colorPickerX - size / 2), ui->settings->width - size - padding);
    int y = MIN(MAX(0, *ui->colorPickerY - size / 2), ui->settings->height - size - extraH);
    Rectangle rect = (Rectangle){x, y, size, size};
    Rectangle bounds = (Rectangle){x, y, size + padding, size + extraH};

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !CheckCollisionPointRec(GetMousePosition(), bounds)) {
        *ui->colorPickerValue = NULL;
        *ui->colorPickerValue3 = NULL;
        return;
    }

    GuiDrawRectangle(bounds, 1, GetColor(GuiGetStyle(BORDER, BORDER_COLOR_NORMAL)),
                     GetColor(GuiGetStyle(DEFAULT, BASE_COLOR_NORMAL)));

    static float hue = 0.f;
    Vec3 curRgb = (val4 != NULL) ? val4->rgb : *val3;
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

    if (val4 != NULL) {
        Rectangle rectAlpha = {rect.x, rect.y + rect.height + GuiGetStyle(COLORPICKER, HUEBAR_PADDING), rect.width,
                               GuiGetStyle(COLORPICKER, HUEBAR_WIDTH)};
        GuiColorBarAlpha(rectAlpha, NULL, &val4->a);
    }

    Vector3 rgb = ConvertHSVtoRGB(hsv);
    if (val4 != NULL) {
        val4->rgb = (Vec3){rgb.x, rgb.y, rgb.z};
    } else {
        *val3 = (Vec3){rgb.x, rgb.y, rgb.z};
    }
}

static void HandleFileDialog(UiContext *ui) {
    GuiWindowFileDialogState *dlg = ui->fileDialogState;
    if (IsKeyPressed(KEY_ESCAPE)) {
        dlg->windowActive = false;
    }
    GuiWindowFileDialog(dlg);

    if (dlg->SelectFilePressed) {
        if (*ui->fileDialogOperation == FILE_DIALOG_LOAD_MODEL) {
            const char *fullPath = TextFormat("%s" PATH_SEPERATOR "%s", dlg->dirPathText, dlg->fileNameText);
            TraceLog(LOG_INFO, "Selected file: %s", fullPath);
            if (FileExists(fullPath)) {
                AddModel(ui->scene, LoadModelFromObjFile(fullPath));
                ui->scene->activeModelIndex = (int)arrlen(ui->scene->models) - 1;
            }
        }
        dlg->SelectFilePressed = false;
    }
}

// ============================================================================
// Top-level GUI entry point
// ============================================================================

void CreateInterface(RenderSettings *settings, Scene *scene) {
    InitGuiTheme();

    static bool showInterface = true;
    static bool controlActiveModel = false;
    static bool relativeToCamera = false;
    static GuiWindowFileDialogState fileDialogState = {};
    static FileDialogOperation fileDialogOperation = (FileDialogOperation)0;
    static Vec4 *colorPickerValue = NULL;
    static Vec3 *colorPickerValue3 = NULL;
    static int colorPickerX = 0, colorPickerY = 0;
    static int activeBoxId = -1;

    // Ensure at least one camera and one model exist
    if (arrlen(scene->cameras) == 0) {
        AddCamera(scene, MakeDefaultCamera());
        scene->activeCameraIndex = 0;
    }
    if (scene->activeCameraIndex < 0 || scene->activeCameraIndex >= arrlen(scene->cameras)) {
        scene->activeCameraIndex = 0;
    }
    if (arrlen(scene->models) == 0) {
        AddModel(scene, MakePrimativeCube());
    }
    if (scene->activeModelIndex < 0 || scene->activeModelIndex >= arrlen(scene->models)) {
        scene->activeModelIndex = 0;
    }

    int margin = 12;
    int uiWidth = 400;
    Rectangle uiRect = (Rectangle){margin, margin, uiWidth, settings->height - 2 * margin};

    UiContext ui = {
        .settings = settings,
        .scene = scene,
        .margin = margin,
        .uiLeft = margin,
        .uiTop = margin,
        .uiWidth = uiWidth,
        .iconButtonSize = 24,
        .uiRect = uiRect,
        .activeBoxId = &activeBoxId,
        .colorPickerValue = &colorPickerValue,
        .colorPickerValue3 = &colorPickerValue3,
        .colorPickerX = &colorPickerX,
        .colorPickerY = &colorPickerY,
        .fileDialogState = &fileDialogState,
        .fileDialogOperation = &fileDialogOperation,
        .showInterface = &showInterface,
        .controlActiveModel = &controlActiveModel,
        .relativeToCamera = &relativeToCamera,
    };

    if (fileDialogState.windowActive || colorPickerValue != NULL || colorPickerValue3 != NULL) {
        GuiLock();
    }

    HandleSceneInput(&ui);

    const char *toggleLabel = GuiIconText(showInterface ? ICON_EYE_ON : ICON_EYE_OFF, NULL);
    GuiToggle((Rectangle){0, 0, 20, 20}, toggleLabel, &showInterface);
    if (!showInterface) {
        return;
    }

    {
        Color background = GetColor(GuiGetStyle(DEFAULT, BACKGROUND_COLOR));
        background.a = 235;
        DrawRectangleRec(uiRect, background);
        GuiGroupBox(uiRect, "Controls");
        ui.uiLeft += margin;
        ui.uiTop += margin;
    }

    DrawTopToolbar(&ui);
    DrawModelControlsSection(&ui);
    DrawCameraControlsSection(&ui);
    DrawOverlaysSection(&ui);
    DrawRenderSettingsSection(&ui);
    DrawLightControlsSection(&ui);

    // Global overlays (tooltips, color picker, file dialog) always render unlocked on top
    GuiUnlock();
    if (ui.tooltip != NULL) {
        Vector2 mouse = GetMousePosition();
        Tooltip(ui.tooltip, (int)mouse.x, (int)mouse.y);
    }
    DrawColorPickerPopup(&ui);
    HandleFileDialog(&ui);
}
