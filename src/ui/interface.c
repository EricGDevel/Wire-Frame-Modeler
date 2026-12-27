#include "ui/interface.h"

#include <math.h>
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

typedef enum UiTab {
    UI_TAB_MODELS = 0,
    UI_TAB_CAMERA = 1,
    UI_TAB_LIGHTS = 2,
    UI_TAB_RENDER = 3,

    UI_TAB_COUNT,
} UiTab;

// Palette: Pastel White + Pastel Sage Accent + High-Contrast Active Toggles
static const Color COL_PANEL_BG = {0xf7, 0xf4, 0xee, 0xf5};
static const Color COL_PANEL_BORDER = {0xa5, 0xa0, 0x96, 0xff};
static const Color COL_WELL_BG = {0xe8, 0xe4, 0xdb, 0xff};
static const Color COL_INPUT_BG = {0xfc, 0xfb, 0xf8, 0xff};
static const Color COL_BORDER = {0xd2, 0xcd, 0xc2, 0xff};
static const Color COL_BORDER_DARK = {0xb3, 0xad, 0xa1, 0xff};
static const Color COL_INK = {0x29, 0x30, 0x38, 0xff};
static const Color COL_INK_MUTED = {0x6d, 0x6b, 0x65, 0xff};

static const Color COL_SAGE_SOFT = {0xdd, 0xec, 0xe4, 0xff};
static const Color COL_SAGE_BG = {0xbd, 0xd9, 0xca, 0xff};
static const Color COL_SAGE_ACTIVE = {0x5e, 0x91, 0x79, 0xff};
static const Color COL_SAGE_BORDER = {0x48, 0x75, 0x60, 0xff};
static const Color COL_SAGE_INK = {0x19, 0x35, 0x29, 0xff};
static const Color COL_DARK_ACTIVE = {0x2c, 0x33, 0x40, 0xff};
static const Color COL_LIGHT_INK = {0xfb, 0xfc, 0xf9, 0xff};

static const Color COL_AXIS_X = {0xd4, 0x8a, 0x82, 0xff};
static const Color COL_AXIS_Y = {0x79, 0xab, 0x93, 0xff};
static const Color COL_AXIS_Z = {0x82, 0xa9, 0xc9, 0xff};
static const Color COL_DEL_HOVER_BG = {0xef, 0xd8, 0xd5, 0xff};
static const Color COL_DEL_HOVER_BD = {0xbd, 0x76, 0x6e, 0xff};
static const Color COL_DEL_HOVER_FG = {0x7a, 0x2d, 0x25, 0xff};

// Shared per-frame UI layout and interaction state passed to section helpers.
typedef struct UiContext {
    RenderSettings *settings;
    Scene *scene;

    float scale;
    int pad;
    int contentX;
    int contentW;
    int uiTop;
    int rowHeight;
    int controlHeight;
    int labelWidth;
    int checkSize;
    int textSize;
    Rectangle uiRect;
    Rectangle panelClip;
    Rectangle toggleRect;
    Rectangle helpRect;
    bool mouseInInnerScroll;
    bool wantResizeCursor;
    bool openedPickerThisFrame;
    bool openedHelpThisFrame;

    int *activeBoxId;
    int boxCounter;
    bool activateBox;

    int *activeSliderId;
    int sliderCounter;

    const char *tooltip;

    Vec4 **colorPickerValue;
    Vec3 **colorPickerValue3;
    const char **colorPickerTitle;
    int *colorPickerX;
    int *colorPickerY;

    GuiWindowFileDialogState *fileDialogState;
    FileDialogOperation *fileDialogOperation;

    bool *showInterface;
    bool *showHelp;
    bool *controlActiveModel;
    bool *relativeToCamera;
    UiTab *activeTab;
} UiContext;

static inline int UiPx(const UiContext *ui, float base) { return (int)roundf(base * ui->scale); }

static Rectangle IntersectRects(Rectangle a, Rectangle b) {
    float x0 = MAX(a.x, b.x);
    float y0 = MAX(a.y, b.y);
    float x1 = MIN(a.x + a.width, b.x + b.width);
    float y1 = MIN(a.y + a.height, b.y + b.height);
    return (Rectangle){x0, y0, MAX(0.0f, x1 - x0), MAX(0.0f, y1 - y0)};
}

typedef struct ScrollListState {
    Rectangle contentRect;
    int scrollTop;
    int rowHeight;
    bool lockedOutside;
    Rectangle parentClip;
} ScrollListState;

static inline bool BeginConditionalLock(bool shouldDisable) {
    if (shouldDisable && !GuiIsLocked()) {
        GuiLock();
        return true;
    }
    return false;
}

static inline void EndConditionalLock(bool didLock) {
    if (didLock) {
        GuiUnlock();
    }
}

static void SetTooltipIfHovered(UiContext *ui, Rectangle rect, const char *tip) {
    if (tip != NULL && !GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), rect)) {
        ui->tooltip = tip;
    }
}

// ============================================================================
// Low-level numeric edit boxes (horizontal scrub + double-click reset) & sliders
// ============================================================================

static Rectangle IntBox(UiContext *ui, int *value, int defaultVal, bool *editMode, bool *dragging, bool *didScrub,
                        double *lastClickTime, char *textValue, int textValueCap, Rectangle rect) {
    bool locked = GuiIsLocked();
    bool mouseInRect = !locked && CheckCollisionPointRec(GetMousePosition(), rect);
    if (mouseInRect || *dragging) {
        ui->wantResizeCursor = true;
    }

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        if (mouseInRect) {
            double now = GetTime();
            if ((now - *lastClickTime) < 0.30) {
                *value = defaultVal;
                snprintf(textValue, (size_t)textValueCap, "%i", *value);
                *editMode = false;
                *dragging = false;
                *didScrub = false;
                *lastClickTime = -1.0;
            } else {
                *lastClickTime = now;
                *editMode = true;
                *dragging = true;
                *didScrub = false;
            }
        } else {
            *editMode = false;
            *dragging = false;
        }
    }
    if (IsKeyReleased(KEY_ENTER)) {
        *editMode = false;
    }

    if (*dragging) {
        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            Vector2 delta = GetMouseDelta();
            if (fabsf(delta.x) > 0.5f) {
                *didScrub = true;
                float mult = (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)) ? 5.0f : 1.0f;
                *value += (int)roundf(delta.x * 0.5f * mult);
                snprintf(textValue, (size_t)textValueCap, "%i", *value);
            }
        } else {
            *dragging = false;
            if (*didScrub || !mouseInRect) {
                *editMode = false;
            }
        }
    }

    if (!(*editMode)) {
        snprintf(textValue, (size_t)textValueCap, "%i", *value);
    } else if (IsKeyPressed(KEY_BACKSPACE) && (IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL))) {
        memset(textValue, '\0', (size_t)textValueCap);
    }

    GuiValueBoxInt(rect, NULL, textValue, textValueCap, value, *editMode);
    return rect;
}

static Rectangle FloatBox(UiContext *ui, float *value, float defaultVal, float scrubStep, const char *fmt,
                          Color axisColor, bool hasAxis, bool *editMode, bool *dragging, bool *didScrub,
                          double *lastClickTime, char *textValue, int textValueCap, Rectangle rect) {
    bool locked = GuiIsLocked();
    bool mouseInRect = !locked && CheckCollisionPointRec(GetMousePosition(), rect);
    if (mouseInRect || *dragging) {
        ui->wantResizeCursor = true;
    }

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        if (mouseInRect) {
            double now = GetTime();
            if ((now - *lastClickTime) < 0.30) {
                *value = defaultVal;
                snprintf(textValue, (size_t)textValueCap, fmt, *value);
                *editMode = false;
                *dragging = false;
                *didScrub = false;
                *lastClickTime = -1.0;
            } else {
                *lastClickTime = now;
                *editMode = true;
                *dragging = true;
                *didScrub = false;
            }
        } else {
            *editMode = false;
            *dragging = false;
        }
    }
    if (IsKeyReleased(KEY_ENTER)) {
        *editMode = false;
    }

    if (*dragging) {
        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            Vector2 delta = GetMouseDelta();
            if (fabsf(delta.x) > 0.5f) {
                *didScrub = true;
                float mult = 1.0f;
                if (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)) {
                    mult = 10.0f;
                } else if (IsKeyDown(KEY_LEFT_ALT) || IsKeyDown(KEY_RIGHT_ALT)) {
                    mult = 0.1f;
                }
                *value += delta.x * scrubStep * mult;
                snprintf(textValue, (size_t)textValueCap, fmt, *value);
            }
        } else {
            *dragging = false;
            if (*didScrub || !mouseInRect) {
                *editMode = false;
            }
        }
    }

    if (!(*editMode)) {
        snprintf(textValue, (size_t)textValueCap, fmt, *value);
    } else if (IsKeyPressed(KEY_BACKSPACE) && (IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL))) {
        memset(textValue, '\0', (size_t)textValueCap);
    }

    GuiValueBoxFloat(rect, NULL, textValue, textValueCap, value, *editMode);

    if (hasAxis) {
        Color barCol = locked ? COL_BORDER : axisColor;
        DrawRectangle((int)rect.x + 1, (int)rect.y + 1, MAX(2, UiPx(ui, 3)), (int)rect.height - 2, barCol);
    }
    return rect;
}

// Macros keep per-widget static interaction/text buffers unique to each call site.
#define FLOAT_BOX_EX(ui, valPtr, defVal, step, fmt, axisCol, useAxis, rect, tip)                                       \
    do {                                                                                                               \
        int _boxId = (ui)->boxCounter++;                                                                               \
        static bool _dragging = false;                                                                                 \
        static bool _didScrub = false;                                                                                 \
        static double _lastClick = -1.0;                                                                               \
        bool _editMode = (_boxId == *(ui)->activeBoxId);                                                               \
        if ((ui)->activateBox && _editMode) {                                                                          \
            (ui)->activateBox = false;                                                                                 \
        }                                                                                                              \
        bool _wasLocked = _editMode && GuiIsLocked();                                                                  \
        if (_wasLocked) {                                                                                              \
            GuiUnlock();                                                                                               \
        }                                                                                                              \
        static char _textBuf[RAYGUI_VALUEBOX_MAX_CHARS + 1] = {0};                                                     \
        Rectangle _r = FloatBox((ui), (valPtr), (defVal), (step), (fmt), (axisCol), (useAxis), &_editMode, &_dragging, \
                                &_didScrub, &_lastClick, _textBuf, (int)sizeof(_textBuf), (rect));                     \
        if (_editMode) {                                                                                               \
            *(ui)->activeBoxId = _boxId;                                                                               \
            GuiLock();                                                                                                 \
        } else if (_boxId == *(ui)->activeBoxId) {                                                                     \
            *(ui)->activeBoxId = -1;                                                                                   \
        }                                                                                                              \
        SetTooltipIfHovered((ui), _r, (tip));                                                                          \
        if (_wasLocked) {                                                                                              \
            GuiLock();                                                                                                 \
        }                                                                                                              \
    } while (0)

#define INT_BOX_EX(ui, valPtr, defVal, rect, tip)                                                                      \
    do {                                                                                                               \
        int _boxId = (ui)->boxCounter++;                                                                               \
        static bool _dragging = false;                                                                                 \
        static bool _didScrub = false;                                                                                 \
        static double _lastClick = -1.0;                                                                               \
        bool _editMode = (_boxId == *(ui)->activeBoxId);                                                               \
        if ((ui)->activateBox && _editMode) {                                                                          \
            (ui)->activateBox = false;                                                                                 \
        }                                                                                                              \
        bool _wasLocked = _editMode && GuiIsLocked();                                                                  \
        if (_wasLocked) {                                                                                              \
            GuiUnlock();                                                                                               \
        }                                                                                                              \
        static char _textBuf[RAYGUI_VALUEBOX_MAX_CHARS + 1] = {0};                                                     \
        Rectangle _r = IntBox((ui), (valPtr), (defVal), &_editMode, &_dragging, &_didScrub, &_lastClick, _textBuf,     \
                              (int)sizeof(_textBuf), (rect));                                                          \
        if (_editMode) {                                                                                               \
            *(ui)->activeBoxId = _boxId;                                                                               \
            GuiLock();                                                                                                 \
        } else if (_boxId == *(ui)->activeBoxId) {                                                                     \
            *(ui)->activeBoxId = -1;                                                                                   \
        }                                                                                                              \
        SetTooltipIfHovered((ui), _r, (tip));                                                                          \
        if (_wasLocked) {                                                                                              \
            GuiLock();                                                                                                 \
        }                                                                                                              \
    } while (0)

#define VEC3_ROW(ui, label, vecPtr, defVal, step, fmt, tipX, tipY, tipZ)                                               \
    do {                                                                                                               \
        DrawRowLabelFixed((ui), (ui)->contentX, (ui)->uiTop, (ui)->labelWidth, (label));                               \
        int _bx = (ui)->contentX + (ui)->labelWidth;                                                                   \
        int _gap = UiPx((ui), 5);                                                                                      \
        int _bw = ((ui)->contentW - (ui)->labelWidth - 2 * _gap) / 3;                                                  \
        FLOAT_BOX_EX((ui), &(vecPtr)->x, (defVal), (step), (fmt), COL_AXIS_X, true,                                    \
                     ((Rectangle){(float)_bx, (float)(ui)->uiTop, (float)_bw, (float)(ui)->controlHeight}), (tipX));   \
        FLOAT_BOX_EX(                                                                                                  \
            (ui), &(vecPtr)->y, (defVal), (step), (fmt), COL_AXIS_Y, true,                                             \
            ((Rectangle){(float)(_bx + _bw + _gap), (float)(ui)->uiTop, (float)_bw, (float)(ui)->controlHeight}),      \
            (tipY));                                                                                                   \
        int _bx2 = _bx + 2 * (_bw + _gap);                                                                             \
        int _bw2 = (ui)->contentX + (ui)->contentW - _bx2;                                                             \
        FLOAT_BOX_EX((ui), &(vecPtr)->z, (defVal), (step), (fmt), COL_AXIS_Z, true,                                    \
                     ((Rectangle){(float)_bx2, (float)(ui)->uiTop, (float)_bw2, (float)(ui)->controlHeight}), (tipZ)); \
        (ui)->uiTop += (ui)->rowHeight;                                                                                \
    } while (0)

#define VEC3_DEG_ROW(ui, label, radVecPtr, tipX, tipY, tipZ)                                                           \
    do {                                                                                                               \
        Vec3 _deg = {                                                                                                  \
            (radVecPtr)->x * RAD2DEG,                                                                                  \
            (radVecPtr)->y * RAD2DEG,                                                                                  \
            (radVecPtr)->z * RAD2DEG,                                                                                  \
        };                                                                                                             \
        Vec3 _orig = _deg;                                                                                             \
        VEC3_ROW((ui), (label), &_deg, 0.0f, 0.5f, "%.1f", (tipX), (tipY), (tipZ));                                    \
        if (_deg.x != _orig.x) {                                                                                       \
            (radVecPtr)->x = _deg.x * DEG2RAD;                                                                         \
        }                                                                                                              \
        if (_deg.y != _orig.y) {                                                                                       \
            (radVecPtr)->y = _deg.y * DEG2RAD;                                                                         \
        }                                                                                                              \
        if (_deg.z != _orig.z) {                                                                                       \
            (radVecPtr)->z = _deg.z * DEG2RAD;                                                                         \
        }                                                                                                              \
    } while (0)

// Crisp Raygui-styled horizontal slider with pastel sage fill and active drag tracking.
static bool DrawCrispSlider(UiContext *ui, Rectangle rect, float *value, float minVal, float maxVal, const char *tip) {
    int sliderId = ui->sliderCounter++;
    bool locked = GuiIsLocked();
    Vector2 mouse = GetMousePosition();
    bool hovered = !locked && CheckCollisionPointRec(mouse, rect);
    bool dragging = (*(ui->activeSliderId) == sliderId);

    if (hovered || dragging) {
        ui->wantResizeCursor = true;
    }
    SetTooltipIfHovered(ui, rect, tip);

    bool changed = false;
    if (!locked && hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        *(ui->activeSliderId) = sliderId;
        dragging = true;
    }
    if (dragging) {
        if (IsMouseButtonDown(MOUSE_BUTTON_LEFT)) {
            float t = (rect.width > 2.0f) ? CLAMP((mouse.x - (rect.x + 1.0f)) / (rect.width - 2.0f), 0.0f, 1.0f) : 0.0f;
            float nextVal = LERP(minVal, t, maxVal);
            if (fabsf(nextVal - *value) > EPSILON) {
                *value = nextVal;
                changed = true;
            }
        } else {
            *(ui->activeSliderId) = -1;
            dragging = false;
        }
    }

    float range = maxVal - minVal;
    float frac = (!IS_ZERO(range)) ? CLAMP((*value - minVal) / range, 0.0f, 1.0f) : 0.0f;

    int trackH = MAX(10, (int)rect.height - UiPx(ui, 6));
    int trackY = (int)rect.y + ((int)rect.height - trackH) / 2;
    Rectangle track = {rect.x, (float)trackY, rect.width, (float)trackH};

    Color borderCol = locked ? COL_BORDER : ((hovered || dragging) ? COL_SAGE_BORDER : COL_BORDER_DARK);
    Color fillCol = locked ? COL_BORDER : COL_SAGE_BG;
    Color thumbFill = locked ? COL_WELL_BG : COL_SAGE_ACTIVE;
    Color thumbBorder = locked ? COL_BORDER_DARK : COL_SAGE_BORDER;

    GuiDrawRectangle(track, 1, borderCol, COL_WELL_BG);
    int fillW = (int)roundf((track.width - 2.0f) * frac);
    if (fillW > 0) {
        DrawRectangle((int)track.x + 1, (int)track.y + 1, fillW, (int)track.height - 2, fillCol);
    }

    int thumbW = MAX(7, UiPx(ui, 8));
    int thumbX =
        CLAMP((int)track.x + 1 + fillW - thumbW / 2, (int)track.x + 1, (int)(track.x + track.width) - 1 - thumbW);
    Rectangle thumb = {(float)thumbX, rect.y + 1.0f, (float)thumbW, rect.height - 2.0f};
    GuiDrawRectangle(thumb, 1, thumbBorder, thumbFill);

    return changed;
}

#define SLIDER_BOX_ROW(ui, label, valPtr, minVal, maxVal, defVal, step, fmt, tip)                                      \
    do {                                                                                                               \
        DrawRowLabelFixed((ui), (ui)->contentX, (ui)->uiTop, (ui)->labelWidth, (label));                               \
        int _boxW = UiPx((ui), 56);                                                                                    \
        int _gap = UiPx((ui), 6);                                                                                      \
        int _sx = (ui)->contentX + (ui)->labelWidth;                                                                   \
        int _sw = (ui)->contentW - (ui)->labelWidth - _boxW - _gap;                                                    \
        Rectangle _sRect = {(float)_sx, (float)(ui)->uiTop, (float)_sw, (float)(ui)->controlHeight};                   \
        Rectangle _bRect = {(float)(_sx + _sw + _gap), (float)(ui)->uiTop, (float)_boxW, (float)(ui)->controlHeight};  \
        DrawCrispSlider((ui), _sRect, (valPtr), (minVal), (maxVal), (tip));                                            \
        FLOAT_BOX_EX((ui), (valPtr), (defVal), (step), (fmt), COL_BORDER, false, _bRect, (tip));                       \
        *(valPtr) = CLAMP(*(valPtr), (minVal), (maxVal));                                                              \
        (ui)->uiTop += (ui)->rowHeight;                                                                                \
    } while (0)

// ============================================================================
// Camera & movement math helpers (exported via interface.h)
// ============================================================================

static void SyncCameraVectorsFromRotation(Camera *cam) {
    if (!cam) {
        return;
    }
    float dist = V3Length(V3Sub(cam->target, cam->Position));
    if (IS_ZERO(dist)) {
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
    if (IS_ZERO(dist)) {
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

Vec3 TransformDeltaByRotation(Vec3 localDelta, Vec3 rotation, bool localSpace) {
    if (!localSpace) {
        return localDelta;
    }
    Mat3 basis = GetRotationM3(rotation);
    return M3MulV3(basis, localDelta);
}

Vec3 TransformDeltaByCamera(Vec3 localDelta, const Camera *cam, bool relativeToCamera) {
    if (!relativeToCamera || cam == NULL) {
        return localDelta;
    }
    return TransformDeltaByRotation(localDelta, cam->rotation, true);
}

// ============================================================================
// Theme & reusable UI layout/widget helpers
// ============================================================================

static void InitGuiTheme(void) {
    static bool initialized = false;
    if (initialized) {
        return;
    }
    GuiSetStyle(DEFAULT, BACKGROUND_COLOR, 0xf7f4eeff);
    GuiSetStyle(DEFAULT, BASE_COLOR_NORMAL, 0xe8e4dbff);
    GuiSetStyle(DEFAULT, BORDER_COLOR_NORMAL, 0xb3ada1ff);
    GuiSetStyle(DEFAULT, TEXT_COLOR_NORMAL, 0x293038ff);
    GuiSetStyle(DEFAULT, BASE_COLOR_FOCUSED, 0xddece4ff);
    GuiSetStyle(DEFAULT, BORDER_COLOR_FOCUSED, 0x5e9179ff);
    GuiSetStyle(DEFAULT, TEXT_COLOR_FOCUSED, 0x193529ff);
    GuiSetStyle(DEFAULT, BASE_COLOR_PRESSED, 0x5e9179ff);
    GuiSetStyle(DEFAULT, BORDER_COLOR_PRESSED, 0x487560ff);
    GuiSetStyle(DEFAULT, TEXT_COLOR_PRESSED, 0xfbfcf9ff);
    GuiSetStyle(DEFAULT, BASE_COLOR_DISABLED, 0xedeae2ff);
    GuiSetStyle(DEFAULT, BORDER_COLOR_DISABLED, 0xd2cdc2ff);
    GuiSetStyle(DEFAULT, TEXT_COLOR_DISABLED, 0x9c9890ff);
    GuiSetStyle(DEFAULT, LINE_COLOR, 0xd2cdc2ff);
    GuiSetStyle(DEFAULT, TEXT_SPACING, 1);

    // ValueBox uses crisp paper white interior
    GuiSetStyle(VALUEBOX, BASE_COLOR_NORMAL, 0xfcfbf8ff);
    GuiSetStyle(VALUEBOX, BASE_COLOR_FOCUSED, 0xffffffff);
    GuiSetStyle(VALUEBOX, TEXT_ALIGNMENT, TEXT_ALIGN_RIGHT);
    GuiSetStyle(VALUEBOX, TEXT_PADDING, 5);

    // CheckBox crisp sage check fill
    GuiSetStyle(CHECKBOX, BASE_COLOR_NORMAL, 0xfcfbf8ff);
    GuiSetStyle(CHECKBOX, BORDER_COLOR_NORMAL, 0xb3ada1ff);
    GuiSetStyle(CHECKBOX, TEXT_COLOR_PRESSED, 0x5e9179ff);
    GuiSetStyle(CHECKBOX, BORDER_COLOR_PRESSED, 0x487560ff);

    initialized = true;
}

static void DrawCrispTooltip(const UiContext *ui, const char *label, int mouseX, int mouseY) {
    int padX = UiPx(ui, 7);
    int padY = UiPx(ui, 4);
    int w = GuiGetTextWidth(label) + padX * 2;
    int h = ui->textSize + padY * 2;
    int x = CLAMP(mouseX + 12, 4, ui->settings->width - w - 4);
    int y = CLAMP(mouseY + 16, 4, ui->settings->height - h - 4);
    Rectangle r = {(float)x, (float)y, (float)w, (float)h};
    GuiDrawRectangle(r, 1, COL_SAGE_BORDER, (Color){0xfd, 0xfc, 0xf9, 0xfa});
    GuiDrawText(label, (Rectangle){r.x + padX, r.y, r.width - padX * 2, r.height}, TEXT_ALIGN_LEFT, COL_SAGE_INK);
}

static void DrawRowLabelFixed(const UiContext *ui, int x, int y, int width, const char *text) {
    Color col = GuiIsLocked() ? (Color){0x9c, 0x98, 0x90, 0xff} : COL_INK_MUTED;
    GuiDrawText(text, (Rectangle){(float)x, (float)y, (float)width, (float)ui->controlHeight}, TEXT_ALIGN_LEFT, col);
}

static void DrawCheckItem(UiContext *ui, float *left, int top, const char *label, bool *checked, const char *tip) {
    int yOff = MAX(0, (ui->controlHeight - ui->checkSize) / 2);
    int itemW = ui->checkSize + GuiGetTextWidth(label) + UiPx(ui, 8);
    Rectangle hitRect = {*left, (float)top, (float)itemW, (float)ui->controlHeight};
    SetTooltipIfHovered(ui, hitRect, tip);
    GuiCheckBox((Rectangle){*left, (float)(top + yOff), (float)ui->checkSize, (float)ui->checkSize}, label, checked);
    *left += (float)(itemW + UiPx(ui, 6));
}

// High-contrast button helper (supports active sage/dark styling & destructive hover)
static bool DrawStyledButton(UiContext *ui, Rectangle rect, const char *label, bool active, bool darkActive,
                             bool destructive, const char *tip) {
    bool locked = GuiIsLocked();
    bool hovered = !locked && CheckCollisionPointRec(GetMousePosition(), rect);
    bool clicked = hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    SetTooltipIfHovered(ui, rect, tip);

    Color bg = COL_WELL_BG;
    Color bd = COL_BORDER_DARK;
    Color fg = COL_INK;

    if (locked) {
        bg = COL_WELL_BG;
        bd = COL_BORDER;
        fg = (Color){0x9c, 0x98, 0x90, 0xff};
    } else if (active) {
        bg = darkActive ? COL_DARK_ACTIVE : COL_SAGE_ACTIVE;
        bd = darkActive ? COL_DARK_ACTIVE : COL_SAGE_BORDER;
        fg = COL_LIGHT_INK;
    } else if (hovered) {
        if (destructive) {
            bg = COL_DEL_HOVER_BG;
            bd = COL_DEL_HOVER_BD;
            fg = COL_DEL_HOVER_FG;
        } else {
            bg = COL_SAGE_SOFT;
            bd = COL_SAGE_ACTIVE;
            fg = COL_SAGE_INK;
        }
    }

    GuiDrawRectangle(rect, 1, bd, bg);
    if (label != NULL) {
        GuiDrawText(label, rect, TEXT_ALIGN_CENTER, fg);
    }
    return clicked;
}

// High-contrast segmented control: unmistakable active fill vs recessed inactive well.
static int DrawSegmentedControl(UiContext *ui, Rectangle rect, const char *const *labels, const char *const *tips,
                                int count, int activeIdx, bool darkActive) {
    bool locked = GuiIsLocked();
    int nextIdx = activeIdx;
    float segW = rect.width / (float)count;

    for (int i = 0; i < count; ++i) {
        float x0 = floorf(rect.x + i * segW);
        float x1 = (i == count - 1) ? (rect.x + rect.width) : floorf(rect.x + (i + 1) * segW);
        Rectangle r = {x0, rect.y, x1 - x0, rect.height};
        bool isAct = (i == activeIdx);
        bool hovered = !locked && CheckCollisionPointRec(GetMousePosition(), r);
        if (tips != NULL && tips[i] != NULL) {
            SetTooltipIfHovered(ui, r, tips[i]);
        }
        if (hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            nextIdx = i;
        }

        Color bg = COL_WELL_BG;
        Color bd = COL_BORDER_DARK;
        Color fg = COL_INK_MUTED;
        if (locked) {
            bg = isAct ? COL_BORDER : COL_WELL_BG;
            bd = COL_BORDER;
            fg = (Color){0x9c, 0x98, 0x90, 0xff};
        } else if (isAct) {
            bg = darkActive ? COL_DARK_ACTIVE : COL_SAGE_ACTIVE;
            bd = darkActive ? COL_DARK_ACTIVE : COL_SAGE_BORDER;
            fg = COL_LIGHT_INK;
        } else if (hovered) {
            bg = COL_SAGE_SOFT;
            bd = COL_SAGE_ACTIVE;
            fg = COL_SAGE_INK;
        }
        GuiDrawRectangle(r, 1, bd, bg);
        GuiDrawText(labels[i], r, TEXT_ALIGN_CENTER, fg);
    }
    return nextIdx;
}

// Group divider with uppercase title + optional right-aligned Reset button & optional checkbox.
static bool DrawGroupHeader(UiContext *ui, const char *title, const char *resetTip, bool *optCheck,
                            const char *optCheckLabel, const char *optCheckTip) {
    int h = UiPx(ui, 18);
    int y = ui->uiTop;
    int titleW = GuiGetTextWidth(title) + UiPx(ui, 6);
    GuiDrawText(title, (Rectangle){(float)ui->contentX, (float)y, (float)titleW, (float)h}, TEXT_ALIGN_LEFT,
                COL_INK_MUTED);

    int rightEdge = ui->contentX + ui->contentW;
    bool resetClicked = false;
    if (resetTip != NULL) {
        int btnW = MAX(UiPx(ui, 44), GuiGetTextWidth("Reset") + UiPx(ui, 12));
        Rectangle rBtn = {(float)(rightEdge - btnW), (float)y, (float)btnW, (float)h};
        resetClicked = DrawStyledButton(ui, rBtn, "Reset", false, false, false, resetTip);
        rightEdge -= btnW + UiPx(ui, 6);
    }
    if (optCheck != NULL && optCheckLabel != NULL) {
        int chkW = ui->checkSize + GuiGetTextWidth(optCheckLabel) + UiPx(ui, 8);
        float cx = (float)(rightEdge - chkW);
        int yOff = MAX(0, (h - ui->checkSize) / 2);
        SetTooltipIfHovered(ui, (Rectangle){cx, (float)y, (float)chkW, (float)h}, optCheckTip);
        GuiCheckBox((Rectangle){cx, (float)(y + yOff), (float)ui->checkSize, (float)ui->checkSize}, optCheckLabel,
                    optCheck);
        rightEdge -= chkW + UiPx(ui, 6);
    }

    int lineStart = ui->contentX + titleW + UiPx(ui, 2);
    if (rightEdge > lineStart + 6) {
        DrawLine(lineStart, y + h / 2, rightEdge, y + h / 2, COL_BORDER);
    }
    ui->uiTop += h + UiPx(ui, 4);
    return resetClicked;
}

static bool DrawCollapsibleGroupHeader(UiContext *ui, const char *title, bool *expanded, const char *tip) {
    int h = UiPx(ui, 18);
    int y = ui->uiTop;
    Rectangle hit = {(float)ui->contentX, (float)y, (float)ui->contentW, (float)h};
    bool hovered = !GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), hit);
    SetTooltipIfHovered(ui, hit, tip);
    if (hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        *expanded = !(*expanded);
    }

    const char *label = TextFormat("%s %s", *expanded ? "v" : ">", title);
    int labelW = GuiGetTextWidth(label) + UiPx(ui, 6);
    GuiDrawText(label, (Rectangle){(float)ui->contentX, (float)y, (float)labelW, (float)h}, TEXT_ALIGN_LEFT,
                hovered ? COL_SAGE_INK : COL_INK_MUTED);
    int lineStart = ui->contentX + labelW + UiPx(ui, 2);
    int rightEdge = ui->contentX + ui->contentW;
    if (rightEdge > lineStart + 6) {
        DrawLine(lineStart, y + h / 2, rightEdge, y + h / 2, hovered ? COL_SAGE_ACTIVE : COL_BORDER);
    }
    ui->uiTop += h + UiPx(ui, 4);
    return *expanded;
}

static void DrawColorSwatchV4(UiContext *ui, Rectangle rect, Vec4 *color, const char *title, const char *tip) {
    bool locked = GuiIsLocked();
    bool hovered = !locked && CheckCollisionPointRec(GetMousePosition(), rect);
    SetTooltipIfHovered(ui, rect, tip);
    if (hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        *ui->colorPickerValue = color;
        *ui->colorPickerValue3 = NULL;
        *ui->colorPickerTitle = title;
        *ui->colorPickerX = (int)(rect.x + rect.width) + 10;
        *ui->colorPickerY = (int)rect.y;
        ui->openedPickerThisFrame = true;
    }
    Color bd = locked ? COL_BORDER : (hovered ? COL_SAGE_BORDER : COL_BORDER_DARK);
    GuiDrawRectangle(rect, 1, bd, COL_INPUT_BG);
    Color preview = ColorFromV4(*color);
    if (locked) {
        preview.a = 120;
    }
    GuiDrawRectangle((Rectangle){rect.x + 2, rect.y + 2, rect.width - 4, rect.height - 4}, 1, COL_BORDER, preview);
}

static void DrawColorSwatchV3(UiContext *ui, Rectangle rect, Vec3 *color, const char *title, const char *tip,
                              bool clickable) {
    bool locked = GuiIsLocked() || !clickable;
    bool hovered = !locked && CheckCollisionPointRec(GetMousePosition(), rect);
    SetTooltipIfHovered(ui, rect, tip);
    if (hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        *ui->colorPickerValue = NULL;
        *ui->colorPickerValue3 = color;
        *ui->colorPickerTitle = title;
        *ui->colorPickerX = (int)(rect.x + rect.width) + 10;
        *ui->colorPickerY = (int)rect.y;
        ui->openedPickerThisFrame = true;
    }
    Color bd = locked ? COL_BORDER : (hovered ? COL_SAGE_BORDER : COL_BORDER_DARK);
    GuiDrawRectangle(rect, 1, bd, COL_INPUT_BG);
    Color preview = ColorFromV4((Vec4){color->r, color->g, color->b, 1.0f});
    if (locked) {
        preview.a = 120;
    }
    GuiDrawRectangle((Rectangle){rect.x + 2, rect.y + 2, rect.width - 4, rect.height - 4}, 1, COL_BORDER, preview);
}

static void DrawDisabledOverlay(UiContext *ui, float controlTop, const char *message) {
    Rectangle rect = {(float)ui->contentX, controlTop - 2.0f, (float)ui->contentW, ui->uiTop - controlTop + 4.0f};
    int prevAlign = GuiGetStyle(DEFAULT, TEXT_ALIGNMENT_VERTICAL);
    GuiSetStyle(DEFAULT, TEXT_ALIGNMENT_VERTICAL, TEXT_ALIGN_MIDDLE);
    Color backColor = {0xed, 0xea, 0xe2, 225};
    GuiDrawRectangle(rect, 1, COL_BORDER_DARK, backColor);
    GuiDrawText(message, rect, TEXT_ALIGN_CENTER, COL_INK_MUTED);
    GuiSetStyle(DEFAULT, TEXT_ALIGNMENT_VERTICAL, prevAlign);
}

static ScrollListState BeginScrollList(UiContext *ui, int itemCount, int visibleRows, int rowHeight, int bottomPad,
                                       Vector2 *scroll, Rectangle *panelView) {
    Rectangle scrollRect = {(float)ui->contentX, (float)ui->uiTop, (float)ui->contentW,
                            (float)(visibleRows * (rowHeight + 2) + 4)};
    Rectangle contentRect = scrollRect;
    contentRect.x += 2;
    contentRect.y += 2;
    int scrollBarWidth = GuiGetStyle(LISTVIEW, SCROLLBAR_WIDTH) + 2 * GuiGetStyle(DEFAULT, BORDER_WIDTH);
    contentRect.width -= scrollBarWidth + 4;
    contentRect.height = (float)(itemCount * (rowHeight + 2));

    GuiScrollPanel(scrollRect, NULL, contentRect, scroll, panelView);

    if (contentRect.height <= scrollRect.height - 4) {
        GuiDrawRectangle((Rectangle){scrollRect.x + scrollRect.width - scrollBarWidth, scrollRect.y + 1,
                                     (float)(scrollBarWidth - 1), scrollRect.height - 2},
                         0, WHITE, COL_WELL_BG);
    }

    ui->uiTop += (int)scrollRect.height + bottomPad;

    bool mouseInScroll = CheckCollisionPointRec(GetMousePosition(), scrollRect);
    if (mouseInScroll) {
        ui->mouseInInnerScroll = true;
    }
    bool lockOutside = !mouseInScroll && !GuiIsLocked();
    if (lockOutside) {
        GuiLock();
    }
    Rectangle clippedView = IntersectRects(*panelView, ui->panelClip);
    BeginScissorMode((int)clippedView.x, (int)clippedView.y, (int)clippedView.width, (int)clippedView.height);

    return (ScrollListState){
        .contentRect = contentRect,
        .scrollTop = (int)(contentRect.y + scroll->y),
        .rowHeight = rowHeight,
        .lockedOutside = lockOutside,
        .parentClip = ui->panelClip,
    };
}

static void EndScrollList(const ScrollListState *list) {
    BeginScissorMode((int)list->parentClip.x, (int)list->parentClip.y, (int)list->parentClip.width,
                     (int)list->parentClip.height);
    if (list->lockedOutside) {
        GuiUnlock();
    }
}

static bool DrawSelectableListItem(Rectangle rect, const char *label, bool active) {
    bool hovered = !GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), rect);
    bool clicked = hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);

    Color backColor = COL_INPUT_BG;
    Color borderColor = COL_BORDER;
    Color textColor = COL_INK;
    if (active) {
        backColor = COL_SAGE_BG;
        borderColor = COL_SAGE_BORDER;
        textColor = COL_SAGE_INK;
    } else if (hovered) {
        backColor = COL_SAGE_SOFT;
        borderColor = COL_SAGE_ACTIVE;
        textColor = COL_SAGE_INK;
    }

    GuiDrawRectangle(rect, 1, borderColor, backColor);
    GuiDrawText(label, (Rectangle){rect.x + 5, rect.y, rect.width - 8, rect.height}, TEXT_ALIGN_LEFT, textColor);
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

static void ApplyTranslationDelta(Vec3 *targetPos, Vec3 targetRot, Camera *activeCam, bool controlActiveModel,
                                  Vec3 localDelta, bool localSpace) {
    Vec3 worldDelta = TransformDeltaByRotation(localDelta, targetRot, localSpace);
    *targetPos = V3Add(*targetPos, worldDelta);
    if (!controlActiveModel && activeCam != NULL) {
        activeCam->target = V3Add(activeCam->target, worldDelta);
    }
}

static void ApplyRotationDelta(Vec3 *targetRot, Camera *activeCam, bool controlActiveModel, Vec3 localDelta) {
    *targetRot = V3Add(*targetRot, localDelta);
    if (!controlActiveModel && activeCam != NULL) {
        const float maxPitch = (PI * 0.5f) - 0.01f;
        activeCam->rotation.x = CLAMP(activeCam->rotation.x, -maxPitch, maxPitch);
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
        *ui->showHelp = false;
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
    if (!IS_ZERO(V3LengthSquared(moveDelta))) {
        ApplyTranslationDelta(targetPos, *targetRot, activeCam, controlMod, moveDelta, relCam);
    }

    // Keyboard rotation: Arrows (pitch/yaw) + Q/E (roll)
    Vec3 rotDelta = {0.0f, 0.0f, 0.0f};
    if (IsKeyDown(KEY_UP)) {
        rotDelta.x += step;
    }
    if (IsKeyDown(KEY_DOWN)) {
        rotDelta.x -= step;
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
    if (!IS_ZERO(V3LengthSquared(rotDelta))) {
        ApplyRotationDelta(targetRot, activeCam, controlMod, rotDelta);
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
                activeCam->fov = CLAMP(activeCam->fov / zoomFactor, 15.0f * DEG2RAD, 150.0f * DEG2RAD);
            } else {
                activeCam->left /= zoomFactor;
                activeCam->right /= zoomFactor;
                activeCam->bottom /= zoomFactor;
                activeCam->top /= zoomFactor;
            }
        }
    }

    // Mouse viewport controls (outside UI panel, toggle pill, and help popover)
    static bool viewportDragging = false;
    Vector2 mousePos = GetMousePosition();
    bool mouseInUi = (*ui->showInterface) && CheckCollisionPointRec(mousePos, ui->uiRect);
    bool mouseInToggle = CheckCollisionPointRec(mousePos, ui->toggleRect);
    bool mouseInHelp = (*ui->showHelp) && CheckCollisionPointRec(mousePos, ui->helpRect);
    bool overViewport = !mouseInUi && !mouseInToggle && !mouseInHelp && (*(ui->activeSliderId) == -1);

    bool panBtnDown = IsMouseButtonDown(MOUSE_BUTTON_LEFT) || IsMouseButtonDown(MOUSE_BUTTON_MIDDLE);
    bool rotBtnDown = IsMouseButtonDown(MOUSE_BUTTON_RIGHT);
    bool anyDragDown = panBtnDown || rotBtnDown;

    if (!anyDragDown) {
        viewportDragging = false;
    } else if (overViewport &&
               (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) || IsMouseButtonPressed(MOUSE_BUTTON_MIDDLE) ||
                IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))) {
        viewportDragging = true;
    }

    if (viewportDragging) {
        Vector2 mouseDelta = GetMouseDelta();
        Vec3 camRot = activeCam ? activeCam->rotation : (Vec3){0};
        if (panBtnDown && (mouseDelta.x != 0.0f || mouseDelta.y != 0.0f)) {
            const float panSens = 0.008f * stepScale;
            Vec3 dragMove = controlMod ? (Vec3){mouseDelta.x * panSens, -mouseDelta.y * panSens, 0.0f}
                                       : (Vec3){-mouseDelta.x * panSens, mouseDelta.y * panSens, 0.0f};
            ApplyTranslationDelta(targetPos, camRot, activeCam, controlMod, dragMove, relCam);
        }
        if (rotBtnDown && (mouseDelta.x != 0.0f || mouseDelta.y != 0.0f)) {
            const float rotSens = 0.005f;
            Vec3 dragRot = controlMod ? (Vec3){mouseDelta.y * rotSens, mouseDelta.x * rotSens, 0.0f}
                                      : (Vec3){-mouseDelta.y * rotSens, -mouseDelta.x * rotSens, 0.0f};
            ApplyRotationDelta(targetRot, activeCam, controlMod, dragRot);
        }
    }

    if (overViewport) {
        float wheel = GetMouseWheelMove();
        if (wheel != 0.0f) {
            Vec3 camRot = activeCam ? activeCam->rotation : (Vec3){0};
            float dz = controlMod ? (wheel * 0.25f * stepScale) : (-wheel * 0.25f * stepScale);
            ApplyTranslationDelta(targetPos, camRot, activeCam, controlMod, (Vec3){0.0f, 0.0f, dz}, relCam);
        }
    }

    if (controlMod && activeMod != NULL &&
        (!V3Eq(prevModPos, activeMod->position) || !V3Eq(prevModRot, activeMod->rotation) ||
         !V3Eq(prevModScale, activeMod->scale))) {
        activeMod->modelTransform = CalcModelTransform(activeMod);
    }
}

// ============================================================================
// Persistent Chrome: Header, Labeled Quick Bar, Tabs, HUD Stats, Popups
// ============================================================================

static void DrawHudStats(const UiContext *ui) {
    if (!ui->settings->showStats) {
        return;
    }
    const Model *activeMod = GetActiveModel(ui->scene);
    const char *modeStr = *ui->controlActiveModel ? "Model" : "Camera";
    const char *spaceStr = *ui->relativeToCamera ? "Local" : "World";
    const char *activeName = (activeMod != NULL && activeMod->name[0] != '\0') ? activeMod->name : "None";
    const char *statsText = TextFormat("FPS: %d  |  %s (%s)  |  %s", GetFPS(), modeStr, spaceStr, activeName);

    int padX = UiPx(ui, 9);
    int padY = UiPx(ui, 5);
    int w = GuiGetTextWidth(statsText) + padX * 2;
    int h = ui->textSize + padY * 2;
    Rectangle r = {(float)(ui->settings->width - w - ui->pad), (float)ui->pad, (float)w, (float)h};
    GuiDrawRectangle(r, 1, (Color){0x42, 0x4b, 0x5c, 0xff}, (Color){0x24, 0x29, 0x33, 225});
    GuiDrawText(statsText, (Rectangle){r.x + padX, r.y, r.width - padX * 2, r.height}, TEXT_ALIGN_LEFT,
                (Color){0xd4, 0xdc, 0xe6, 0xff});
}

static int DrawPanelChrome(UiContext *ui) {
    Rectangle r = ui->uiRect;
    int headerH = UiPx(ui, 30);
    int btnSz = UiPx(ui, 22);
    int btnY = (int)r.y + (headerH - btnSz) / 2;

    // 1. Header bar: [Eye] CONTROLS .......... [||] [?]
    Rectangle eyeRect = {r.x + UiPx(ui, 8), (float)btnY, (float)btnSz, (float)btnSz};
    if (DrawStyledButton(ui, eyeRect, GuiIconText(ICON_EYE_ON, NULL), false, false, false,
                         "Hide Controls Panel (Shortcut: `)")) {
        *ui->showInterface = false;
    }

    Rectangle helpBtnRect = {r.x + r.width - UiPx(ui, 8) - btnSz, (float)btnY, (float)btnSz, (float)btnSz};
    if (DrawStyledButton(ui, helpBtnRect, "?", *ui->showHelp, false, false, "Keyboard & Mouse Shortcuts")) {
        *ui->showHelp = !(*ui->showHelp);
        ui->openedHelpThisFrame = true;
    }

    Rectangle playBtnRect = {helpBtnRect.x - UiPx(ui, 4) - btnSz, (float)btnY, (float)btnSz, (float)btnSz};
    if (DrawStyledButton(
            ui, playBtnRect, GuiIconText(ui->scene->advanceTime ? ICON_PLAYER_PAUSE : ICON_PLAYER_PLAY, NULL),
            ui->scene->advanceTime, false, false, ui->scene->advanceTime ? "Pause scene time" : "Advance scene time")) {
        ui->scene->advanceTime = !ui->scene->advanceTime;
    }

    Rectangle titleRect = {eyeRect.x + eyeRect.width + UiPx(ui, 8), r.y,
                           playBtnRect.x - (eyeRect.x + eyeRect.width) - 12, (float)headerH};
    GuiDrawText("CONTROLS", titleRect, TEXT_ALIGN_LEFT, COL_INK);
    DrawLine((int)r.x + 1, (int)r.y + headerH, (int)(r.x + r.width) - 1, (int)r.y + headerH, COL_BORDER);

    // 2. Labeled Persistent Quick Bar
    int qbY = (int)r.y + headerH + 1;
    int qbH = UiPx(ui, 44);
    DrawRectangle((int)r.x + 1, qbY, (int)r.width - 2, qbH, COL_WELL_BG);

    int innerX = (int)r.x + UiPx(ui, 10);
    int innerW = (int)r.width - UiPx(ui, 20);
    int gap = UiPx(ui, 8);
    int colW0 = (int)(innerW * 0.36f);
    int colW1 = (int)(innerW * 0.34f);
    int colW2 = innerW - colW0 - colW1 - 2 * gap;
    int lblY = qbY + UiPx(ui, 3);
    int lblH = UiPx(ui, 12);
    int segY = qbY + UiPx(ui, 17);
    int segH = UiPx(ui, 22);

    // Control mode (Camera | Model) — dark slate active pill for maximum clarity
    GuiDrawText("CONTROL (M)", (Rectangle){(float)innerX, (float)lblY, (float)colW0, (float)lblH}, TEXT_ALIGN_LEFT,
                COL_INK_MUTED);
    static const char *ctrlLabels[2] = {"Camera", "Model"};
    static const char *ctrlTips[2] = {
        "WASD / Mouse controls Active Camera (Shortcut: M)",
        "WASD / Mouse controls Active Model (Shortcut: M)",
    };
    int ctrlIdx = *ui->controlActiveModel ? 1 : 0;
    ctrlIdx = DrawSegmentedControl(ui, (Rectangle){(float)innerX, (float)segY, (float)colW0, (float)segH}, ctrlLabels,
                                   ctrlTips, 2, ctrlIdx, true);
    *ui->controlActiveModel = (ctrlIdx == 1);

    // Move Space (Local | World)
    int x1 = innerX + colW0 + gap;
    GuiDrawText("SPACE (G)", (Rectangle){(float)x1, (float)lblY, (float)colW1, (float)lblH}, TEXT_ALIGN_LEFT,
                COL_INK_MUTED);
    static const char *spaceLabels[2] = {"Local", "World"};
    static const char *spaceTips[2] = {
        "Move relative to facing direction (Shortcut: G)",
        "Move along fixed World X/Y/Z axes (Shortcut: G)",
    };
    int spaceIdx = *ui->relativeToCamera ? 0 : 1;
    spaceIdx = DrawSegmentedControl(ui, (Rectangle){(float)x1, (float)segY, (float)colW1, (float)segH}, spaceLabels,
                                    spaceTips, 2, spaceIdx, false);
    *ui->relativeToCamera = (spaceIdx == 0);

    // Renderer (SW | GL)
    int x2 = x1 + colW1 + gap;
    GuiDrawText("RENDERER", (Rectangle){(float)x2, (float)lblY, (float)colW2, (float)lblH}, TEXT_ALIGN_LEFT,
                COL_INK_MUTED);
    static const char *rendLabels[2] = {"SW", "GL"};
    static const char *rendTips[2] = {
        "Software CPU Z-Buffer Renderer",
        "OpenGL Hardware Renderer",
    };
    int rendIdx = (ui->settings->renderingMethod == RENDERING_METHOD_OPENGL) ? 1 : 0;
    rendIdx = DrawSegmentedControl(ui, (Rectangle){(float)x2, (float)segY, (float)colW2, (float)segH}, rendLabels,
                                   rendTips, 2, rendIdx, false);
    ui->settings->renderingMethod = (rendIdx == 1) ? RENDERING_METHOD_OPENGL : RENDERING_METHOD_SOFTWARE;

    DrawLine((int)r.x + 1, qbY + qbH, (int)(r.x + r.width) - 1, qbY + qbH, COL_BORDER);

    // 3. 4 Flush Architectural Tabs with live entity counts
    int tabY = qbY + qbH + 1;
    int tabH = UiPx(ui, 28);
    DrawRectangle((int)r.x + 1, tabY, (int)r.width - 2, tabH, COL_WELL_BG);

    const char *tabLabels[UI_TAB_COUNT] = {
        TextFormat("Models (%d)", (int)arrlen(ui->scene->models)),
        TextFormat("Camera (%d)", (int)arrlen(ui->scene->cameras)),
        TextFormat("Lights (%d)", (int)arrlen(ui->scene->lights)),
        "Render",
    };
    float tabW = (r.width - 2.0f) / (float)UI_TAB_COUNT;
    for (int i = 0; i < UI_TAB_COUNT; ++i) {
        float tx0 = floorf(r.x + 1.0f + i * tabW);
        float tx1 = (i == UI_TAB_COUNT - 1) ? (r.x + r.width - 1.0f) : floorf(r.x + 1.0f + (i + 1) * tabW);
        Rectangle tr = {tx0, (float)tabY, tx1 - tx0, (float)tabH};
        bool isAct = ((UiTab)i == *ui->activeTab);
        bool hovered = !GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), tr);
        if (hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            *ui->activeTab = (UiTab)i;
            *ui->activeBoxId = -1;
            *ui->activeSliderId = -1;
        }
        if (isAct) {
            DrawRectangleRec((Rectangle){tr.x, tr.y, tr.width, tr.height + 1}, COL_PANEL_BG);
            DrawRectangleRec((Rectangle){tr.x, tr.y, tr.width, (float)UiPx(ui, 3)}, COL_SAGE_ACTIVE);
            if (i > 0) {
                DrawLine((int)tr.x, tabY, (int)tr.x, tabY + tabH, COL_BORDER);
            }
            if (i < UI_TAB_COUNT - 1) {
                DrawLine((int)(tr.x + tr.width), tabY, (int)(tr.x + tr.width), tabY + tabH, COL_BORDER);
            }
            GuiDrawText(tabLabels[i], (Rectangle){tr.x, tr.y + 2, tr.width, tr.height - 2}, TEXT_ALIGN_CENTER,
                        COL_SAGE_INK);
        } else {
            if (hovered) {
                DrawRectangleRec(tr, COL_SAGE_SOFT);
            }
            DrawLine((int)tr.x, tabY + tabH, (int)(tr.x + tr.width), tabY + tabH, COL_BORDER);
            if (i > 0 && (UiTab)(i - 1) != *ui->activeTab) {
                DrawLine((int)tr.x, tabY + 5, (int)tr.x, tabY + tabH - 5, COL_BORDER);
            }
            GuiDrawText(tabLabels[i], tr, TEXT_ALIGN_CENTER, hovered ? COL_SAGE_INK : COL_INK_MUTED);
        }
    }

    return (tabY + tabH + 1) - (int)r.y;
}

// ============================================================================
// Tab 1: Models
// ============================================================================

static void DrawModelsTab(UiContext *ui) {
    Scene *scene = ui->scene;
    int gap = UiPx(ui, 6);
    int btnH = UiPx(ui, 23);

    { // Action row: Open OBJ, + Cube, + Sphere
        int w0 = (ui->contentW - 2 * gap) / 3;
        int w2 = ui->contentW - 2 * w0 - 2 * gap;
        Rectangle openRect = {(float)ui->contentX, (float)ui->uiTop, (float)w0, (float)btnH};
        Rectangle cubeRect = {(float)(ui->contentX + w0 + gap), (float)ui->uiTop, (float)w0, (float)btnH};
        Rectangle sphereRect = {(float)(ui->contentX + 2 * (w0 + gap)), (float)ui->uiTop, (float)w2, (float)btnH};

        if (DrawStyledButton(ui, openRect, GuiIconText(ICON_FOLDER_FILE_OPEN, "Open OBJ"), false, false, false,
                             "Load a Wavefront .obj model file")) {
            const char *modelDir = TextFormat("%s" PATH_SEPERATOR "models", GetApplicationDirectory());
            *ui->fileDialogState = InitGuiWindowFileDialog(modelDir);
            ui->fileDialogState->windowActive = true;
            strcpy(ui->fileDialogState->filterExt, "obj");
            *ui->fileDialogOperation = FILE_DIALOG_LOAD_MODEL;
        }
        if (DrawStyledButton(ui, cubeRect, GuiIconText(ICON_CUBE, "+ Cube"), false, false, false,
                             "Add primitive Cube")) {
            AddModel(scene, MakePrimativeCube());
            scene->activeModelIndex = (int)arrlen(scene->models) - 1;
        }
        if (DrawStyledButton(ui, sphereRect, GuiIconText(ICON_SPHERE, "+ Sphere"), false, false, false,
                             "Add primitive Sphere")) {
            AddModel(scene, MakePrimativeSphere());
            scene->activeModelIndex = (int)arrlen(scene->models) - 1;
        }
        ui->uiTop += btnH + UiPx(ui, 8);
    }

    { // Scrollable model list (4 visible rows)
        static Rectangle modelPanelView = {0};
        static Vector2 panelScroll = {0, 0};
        int modelCount = (int)arrlen(scene->models);
        ScrollListState list =
            BeginScrollList(ui, modelCount, 4, UiPx(ui, 22), UiPx(ui, 10), &panelScroll, &modelPanelView);

        for (int i = 0; i < modelCount; ++i) {
            Model *model = &scene->models[i];
            int left = (int)list.contentRect.x;
            int right = (int)(list.contentRect.x + list.contentRect.width);
            int rh = list.rowHeight;

            Rectangle eyeRect = {(float)left, (float)list.scrollTop, (float)rh, (float)rh};
            left += rh + 2;
            if (DrawStyledButton(ui, eyeRect, GuiIconText(model->hidden ? ICON_EYE_OFF : ICON_EYE_ON, NULL),
                                 !model->hidden, false, false, "Show / Hide Model")) {
                model->hidden = !model->hidden;
            }

            Rectangle delRect = {(float)(right - rh), (float)list.scrollTop, (float)rh, (float)rh};
            right -= rh + 2;
            if (DrawStyledButton(ui, delRect, GuiIconText(ICON_BIN, NULL), false, false, true, "Delete Model")) {
                RemoveModel(scene, i);
                if (scene->activeModelIndex >= i) {
                    scene->activeModelIndex -= 1;
                }
                break;
            }

            Rectangle focusRect = {(float)(right - rh), (float)list.scrollTop, (float)rh, (float)rh};
            right -= rh + 2;
            if (DrawStyledButton(ui, focusRect, GuiIconText(ICON_TARGET, NULL), false, false, false,
                                 "Focus Active Camera on Model")) {
                Camera *cam = GetActiveCamera(scene);
                if (cam != NULL) {
                    FocusCameraOnPoint(cam, model->position);
                }
            }

            Rectangle bboxRect = {(float)(right - rh), (float)list.scrollTop, (float)rh, (float)rh};
            right -= rh + 2;
            if (DrawStyledButton(ui, bboxRect, GuiIconText(ICON_BOX_CORNERS_SMALL, NULL), model->showBoundingBox, false,
                                 false, "Toggle Bounding Box")) {
                model->showBoundingBox = !model->showBoundingBox;
            }

            const char *displayName = (model->name[0] != '\0') ? model->name : TextFormat("Model %d", i);
            Rectangle itemRect = {(float)left, (float)list.scrollTop, (float)(right - left), (float)rh};
            if (DrawSelectableListItem(itemRect, displayName, i == scene->activeModelIndex)) {
                scene->activeModelIndex = (scene->activeModelIndex != i) ? i : -1;
            }
            list.scrollTop += rh + 2;
        }
        EndScrollList(&list);
    }

    // Active model inspector
    Model dummyModel = {.scale = {1.0f, 1.0f, 1.0f}, .material = MakeDefaultMaterial()};
    Model *activeModel = GetActiveModel(scene);
    bool noModel = (activeModel == NULL);
    if (noModel) {
        activeModel = &dummyModel;
    }
    bool locked = BeginConditionalLock(noModel);
    float inspectorTop = (float)ui->uiTop;

    Vec3 prevPos = activeModel->position;
    Vec3 prevRot = activeModel->rotation;
    Vec3 prevScale = activeModel->scale;

    { // TRANSFORM group
        static bool uniformScale = false;
        if (DrawGroupHeader(ui, "TRANSFORM", "Reset Position, Rotation, and Scale to defaults", &uniformScale,
                            "Uniform", "Lock X/Y/Z scale together") &&
            !noModel) {
            activeModel->position = (Vec3){0.0f, 0.0f, 0.0f};
            activeModel->rotation = (Vec3){0.0f, 0.0f, 0.0f};
            activeModel->scale = (Vec3){1.0f, 1.0f, 1.0f};
        }

        VEC3_ROW(ui, "Position", &activeModel->position, 0.0f, 0.01f, "%.2f",
                 "Model Position X (drag <->, double-click resets to 0)",
                 "Model Position Y (drag <->, double-click resets to 0)",
                 "Model Position Z (drag <->, double-click resets to 0)");

        VEC3_DEG_ROW(ui, "Rotation (deg)", &activeModel->rotation,
                     "Model Pitch in degrees (drag <->, double-click resets to 0)",
                     "Model Yaw in degrees (drag <->, double-click resets to 0)",
                     "Model Roll in degrees (drag <->, double-click resets to 0)");

        VEC3_ROW(
            ui, "Scale", &activeModel->scale, 1.0f, 0.01f, "%.2f", "Model Scale X (drag <->, double-click resets to 1)",
            "Model Scale Y (drag <->, double-click resets to 1)", "Model Scale Z (drag <->, double-click resets to 1)");

        if (uniformScale) {
            if (activeModel->scale.x != prevScale.x) {
                activeModel->scale.y = activeModel->scale.z = activeModel->scale.x;
            } else if (activeModel->scale.y != prevScale.y) {
                activeModel->scale.x = activeModel->scale.z = activeModel->scale.y;
            } else if (activeModel->scale.z != prevScale.z) {
                activeModel->scale.x = activeModel->scale.y = activeModel->scale.z;
            }
        }
        ui->uiTop += UiPx(ui, 6);
    }

    { // SHADING & MATERIAL group
        if (DrawGroupHeader(ui, "SHADING & MATERIAL", "Reset shading mode and material to defaults", NULL, NULL,
                            NULL) &&
            !noModel) {
            activeModel->shadingMode = SHADING_FLAT;
            activeModel->material = MakeDefaultMaterial();
        }

        // Shading mode 3-way segmented control
        DrawRowLabelFixed(ui, ui->contentX, ui->uiTop, ui->labelWidth, "Shading");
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
        Rectangle segRect = {(float)(ui->contentX + ui->labelWidth), (float)ui->uiTop,
                             (float)(ui->contentW - ui->labelWidth), (float)ui->controlHeight};
        activeModel->shadingMode = (ShadingMode)DrawSegmentedControl(
            ui, segRect, shadingNames, shadingTips, SHADING_MODE_COUNT, (int)activeModel->shadingMode, false);
        ui->uiTop += ui->rowHeight;

        // Material 4 color swatches
        DrawRowLabelFixed(ui, ui->contentX, ui->uiTop, ui->labelWidth, "Material");
        Vec3 *matColors[4] = {
            &activeModel->material.ambientColor,
            &activeModel->material.emissiveColor,
            &activeModel->material.diffuseColor,
            &activeModel->material.specularColor,
        };
        const char *matShort[4] = {"Amb", "Emi", "Dif", "Spc"};
        const char *matTitles[4] = {"Material Ambient", "Material Emissive", "Material Diffuse", "Material Specular"};
        int slotW = (ui->contentW - ui->labelWidth) / 4;
        int swSz = ui->controlHeight;
        for (int i = 0; i < 4; ++i) {
            int sx = ui->contentX + ui->labelWidth + i * slotW;
            DrawColorSwatchV3(ui, (Rectangle){(float)sx, (float)ui->uiTop, (float)swSz, (float)swSz}, matColors[i],
                              matTitles[i], matTitles[i], !noModel);
            GuiDrawText(matShort[i],
                        (Rectangle){(float)(sx + swSz + UiPx(ui, 4)), (float)ui->uiTop,
                                    (float)(slotW - swSz - UiPx(ui, 4)), (float)swSz},
                        TEXT_ALIGN_LEFT, noModel ? (Color){0x9c, 0x98, 0x90, 0xff} : COL_INK_MUTED);
        }
        ui->uiTop += ui->rowHeight;

        // Shininess slider + exact numeric box
        SLIDER_BOX_ROW(ui, "Shininess", &activeModel->material.shininess, 1.0f, 128.0f, 32.0f, 0.5f, "%.1f",
                       "Phong specular exponent (1 - 128)");
        ui->uiTop += UiPx(ui, 6);
    }

    { // MODEL OVERLAYS group
        DrawGroupHeader(ui, "MODEL OVERLAYS", NULL, NULL, NULL, NULL);
        float left = (float)ui->contentX;
        DrawCheckItem(ui, &left, ui->uiTop, "Bounding Box", &activeModel->showBoundingBox,
                      "Draw active model bounding box");
        DrawCheckItem(ui, &left, ui->uiTop, "V-Normals", &activeModel->showVertexNormals,
                      "Draw per-vertex normal vectors");
        DrawCheckItem(ui, &left, ui->uiTop, "F-Normals", &activeModel->showFaceNormals, "Draw per-face normal vectors");
        ui->uiTop += ui->rowHeight;
    }

    if (!noModel &&
        (!V3Eq(prevPos, activeModel->position) || !V3Eq(prevRot, activeModel->rotation) ||
         !V3Eq(prevScale, activeModel->scale))) {
        activeModel->modelTransform = CalcModelTransform(activeModel);
    }
    if (noModel) {
        DrawDisabledOverlay(ui, inspectorTop, "No model selected");
    }
    EndConditionalLock(locked);
}

// ============================================================================
// Tab 2: Camera
// ============================================================================

static void DrawCameraTab(UiContext *ui) {
    Scene *scene = ui->scene;
    int gap = UiPx(ui, 6);
    int btnH = UiPx(ui, 23);

    { // Action row: + Add Camera, Focus Model (F), Reset Camera
        int w0 = (ui->contentW - 2 * gap) / 3;
        int w2 = ui->contentW - 2 * w0 - 2 * gap;
        Rectangle addRect = {(float)ui->contentX, (float)ui->uiTop, (float)w0, (float)btnH};
        Rectangle focusRect = {(float)(ui->contentX + w0 + gap), (float)ui->uiTop, (float)w0, (float)btnH};
        Rectangle resetRect = {(float)(ui->contentX + 2 * (w0 + gap)), (float)ui->uiTop, (float)w2, (float)btnH};

        if (DrawStyledButton(ui, addRect, GuiIconText(ICON_CAMERA, "+ Camera"), false, false, false,
                             "Add a new default camera")) {
            AddCamera(scene, MakeDefaultCamera());
            scene->activeCameraIndex = (int)arrlen(scene->cameras) - 1;
        }
        if (DrawStyledButton(ui, focusRect, GuiIconText(ICON_TARGET, "Focus (F)"), false, false, false,
                             "Focus active camera on active model (Shortcut: F)")) {
            Camera *cam = GetActiveCamera(scene);
            Model *mod = GetActiveModel(scene);
            if (cam != NULL && mod != NULL) {
                FocusCameraOnPoint(cam, mod->position);
            }
        }
        if (DrawStyledButton(ui, resetRect, GuiIconText(ICON_UNDO_FILL, "Reset"), false, false, false,
                             "Reset active camera to default pose & projection")) {
            Camera *cam = GetActiveCamera(scene);
            if (cam != NULL) {
                *cam = MakeDefaultCamera();
            }
        }
        ui->uiTop += btnH + UiPx(ui, 8);
    }

    { // Scrollable camera list (3 visible rows) — projection tag updates live from pType
        static Rectangle camPanelView = {0};
        static Vector2 camPanelScroll = {0, 0};
        int cameraCount = (int)arrlen(scene->cameras);
        ScrollListState list =
            BeginScrollList(ui, cameraCount, 3, UiPx(ui, 22), UiPx(ui, 10), &camPanelScroll, &camPanelView);

        for (int i = 0; i < cameraCount; ++i) {
            int left = (int)list.contentRect.x;
            int right = (int)(list.contentRect.x + list.contentRect.width);
            int rh = list.rowHeight;

            Rectangle delRect = {(float)(right - rh), (float)list.scrollTop, (float)rh, (float)rh};
            right -= rh + 2;
            bool lockDel = BeginConditionalLock(cameraCount <= 1);
            if (DrawStyledButton(ui, delRect, GuiIconText(ICON_BIN, NULL), false, false, true,
                                 (cameraCount > 1) ? "Delete Camera" : "Cannot delete the only camera") &&
                cameraCount > 1) {
                RemoveCamera(scene, i);
                if (scene->activeCameraIndex >= arrlen(scene->cameras)) {
                    scene->activeCameraIndex = (int)arrlen(scene->cameras) - 1;
                }
                EndConditionalLock(lockDel);
                break;
            }
            EndConditionalLock(lockDel);

            const char *projTag = (scene->cameras[i].pType == PTPerspective) ? "Persp" : "Ortho";
            Rectangle itemRect = {(float)left, (float)list.scrollTop, (float)(right - left), (float)rh};
            if (DrawSelectableListItem(itemRect, TextFormat("Camera %d (%s)", i, projTag),
                                       i == scene->activeCameraIndex)) {
                scene->activeCameraIndex = i;
            }
            list.scrollTop += rh + 2;
        }
        EndScrollList(&list);
    }

    Camera dummyCam = MakeDefaultCamera();
    Camera *activeCamera = GetActiveCamera(scene);
    if (activeCamera == NULL) {
        activeCamera = &dummyCam;
    }

    { // TRANSFORM group
        DrawGroupHeader(ui, "TRANSFORM", NULL, NULL, NULL, NULL);

        Vec3 prevPos = activeCamera->Position;
        VEC3_ROW(ui, "Position", &activeCamera->Position, 0.0f, 0.01f, "%.2f", "Camera Position X", "Camera Position Y",
                 "Camera Position Z");
        if (!V3Eq(prevPos, activeCamera->Position)) {
            FocusCameraOnPoint(activeCamera, activeCamera->target);
        }

        Vec3 prevRot = activeCamera->rotation;
        VEC3_DEG_ROW(ui, "Rotation (deg)", &activeCamera->rotation, "Camera Pitch in degrees", "Camera Yaw in degrees",
                     "Camera Roll in degrees");
        if (!V3Eq(prevRot, activeCamera->rotation)) {
            const float maxPitch = (PI * 0.5f) - 0.01f;
            activeCamera->rotation.x = CLAMP(activeCamera->rotation.x, -maxPitch, maxPitch);
            SyncCameraVectorsFromRotation(activeCamera);
        }

        Vec3 prevTarget = activeCamera->target;
        VEC3_ROW(ui, "Target", &activeCamera->target, 0.0f, 0.01f, "%.2f", "Camera Look-At Target X",
                 "Camera Look-At Target Y", "Camera Look-At Target Z");
        if (!V3Eq(prevTarget, activeCamera->target)) {
            FocusCameraOnPoint(activeCamera, activeCamera->target);
        }

        VEC3_ROW(ui, "Up", &activeCamera->up, 0.0f, 0.01f, "%.2f", "Camera Up Vector X", "Camera Up Vector Y",
                 "Camera Up Vector Z");
        ui->uiTop += UiPx(ui, 6);
    }

    { // PROJECTION group
        DrawGroupHeader(ui, "PROJECTION", NULL, NULL, NULL, NULL);

        DrawRowLabelFixed(ui, ui->contentX, ui->uiTop, ui->labelWidth, "Mode");
        static const char *projNames[2] = {"Perspective", "Orthographic"};
        static const char *projTips[2] = {
            "Perspective projection (updates camera list label)",
            "Orthographic projection (updates camera list label)",
        };
        Rectangle segRect = {(float)(ui->contentX + ui->labelWidth), (float)ui->uiTop,
                             (float)(ui->contentW - ui->labelWidth), (float)ui->controlHeight};
        int pIdx = (activeCamera->pType == PTOrthographic) ? 1 : 0;
        pIdx = DrawSegmentedControl(ui, segRect, projNames, projTips, 2, pIdx, false);
        activeCamera->pType = (pIdx == 1) ? PTOrthographic : PTPerspective;
        ui->uiTop += ui->rowHeight;

        if (activeCamera->pType == PTPerspective) {
            float fovDeg = activeCamera->fov * RAD2DEG;
            float prevFovDeg = fovDeg;
            SLIDER_BOX_ROW(ui, "FoV (deg)", &fovDeg, 15.0f, 150.0f, 90.0f, 0.5f, "%.1f",
                           "Vertical Field of View in degrees (15 - 150)");
            if (fovDeg != prevFovDeg) {
                activeCamera->fov = CLAMP(fovDeg, 15.0f, 150.0f) * DEG2RAD;
            }
        } else {
            DrawRowLabelFixed(ui, ui->contentX, ui->uiTop, ui->labelWidth, "L / R / B / T");
            int bx = ui->contentX + ui->labelWidth;
            int g = UiPx(ui, 4);
            int bw = (ui->contentW - ui->labelWidth - 3 * g) / 4;
            int bwLast = ui->contentX + ui->contentW - (bx + 3 * (bw + g));
            FLOAT_BOX_EX(ui, &activeCamera->left, -1.0f, 0.05f, "%.2f", COL_BORDER, false,
                         ((Rectangle){(float)bx, (float)ui->uiTop, (float)bw, (float)ui->controlHeight}), "Ortho Left");
            FLOAT_BOX_EX(ui, &activeCamera->right, 1.0f, 0.05f, "%.2f", COL_BORDER, false,
                         ((Rectangle){(float)(bx + bw + g), (float)ui->uiTop, (float)bw, (float)ui->controlHeight}),
                         "Ortho Right");
            FLOAT_BOX_EX(
                ui, &activeCamera->bottom, -1.0f, 0.05f, "%.2f", COL_BORDER, false,
                ((Rectangle){(float)(bx + 2 * (bw + g)), (float)ui->uiTop, (float)bw, (float)ui->controlHeight}),
                "Ortho Bottom");
            FLOAT_BOX_EX(
                ui, &activeCamera->top, 1.0f, 0.05f, "%.2f", COL_BORDER, false,
                ((Rectangle){(float)(bx + 3 * (bw + g)), (float)ui->uiTop, (float)bwLast, (float)ui->controlHeight}),
                "Ortho Top");
            ui->uiTop += ui->rowHeight;
        }

        // Clip planes: Near & Far
        DrawRowLabelFixed(ui, ui->contentX, ui->uiTop, ui->labelWidth, "Clip Planes");
        int rx = ui->contentX + ui->labelWidth;
        int remW = ui->contentW - ui->labelWidth;
        int subLbl = UiPx(ui, 30);
        int g = UiPx(ui, 6);
        int boxW = (remW - 2 * subLbl - g) / 2;
        DrawRowLabelFixed(ui, rx, ui->uiTop, subLbl, "Near");
        FLOAT_BOX_EX(ui, &activeCamera->zNear, 0.1f, 0.01f, "%.2f", COL_BORDER, false,
                     ((Rectangle){(float)(rx + subLbl), (float)ui->uiTop, (float)boxW, (float)ui->controlHeight}),
                     "Near clipping plane (zNear > 0)");
        int farX = rx + subLbl + boxW + g;
        DrawRowLabelFixed(ui, farX, ui->uiTop, subLbl, "Far");
        int farBoxW = ui->contentX + ui->contentW - (farX + subLbl);
        FLOAT_BOX_EX(ui, &activeCamera->zFar, 100.0f, 0.25f, "%.2f", COL_BORDER, false,
                     ((Rectangle){(float)(farX + subLbl), (float)ui->uiTop, (float)farBoxW, (float)ui->controlHeight}),
                     "Far clipping plane (zFar > zNear)");
        activeCamera->zNear = MAX(activeCamera->zNear, 0.01f);
        activeCamera->zFar = MAX(activeCamera->zFar, activeCamera->zNear + 0.01f);
        ui->uiTop += ui->rowHeight;
    }
}

// ============================================================================
// Tab 3: Lights
// ============================================================================

static void DrawLightsTab(UiContext *ui) {
    Scene *scene = ui->scene;
    int gap = UiPx(ui, 6);
    int btnH = UiPx(ui, 23);

    static const char *lightTypeNames[LIGHT_TYPE_COUNT] = {
        [LIGHT_AMBIENT] = "Ambient",
        [LIGHT_POINT] = "Point",
        [LIGHT_PARALLEL] = "Parallel",
    };
    static const char *addLabels[LIGHT_TYPE_COUNT] = {
        [LIGHT_AMBIENT] = "+ Ambient",
        [LIGHT_POINT] = "+ Point",
        [LIGHT_PARALLEL] = "+ Parallel",
    };
    static const char *addTips[LIGHT_TYPE_COUNT] = {
        [LIGHT_AMBIENT] = "Add an Ambient light source",
        [LIGHT_POINT] = "Add a Point light source",
        [LIGHT_PARALLEL] = "Add a Parallel / directional light source",
    };

    { // Action row
        int w0 = (ui->contentW - 2 * gap) / 3;
        for (int t = 0; t < LIGHT_TYPE_COUNT; ++t) {
            int bx = ui->contentX + t * (w0 + gap);
            int bw = (t == LIGHT_TYPE_COUNT - 1) ? (ui->contentX + ui->contentW - bx) : w0;
            if (DrawStyledButton(ui, (Rectangle){(float)bx, (float)ui->uiTop, (float)bw, (float)btnH}, addLabels[t],
                                 false, false, false, addTips[t])) {
                AddLight(scene, MakeDefaultLight((LightType)t));
                scene->activeLightIndex = (int)arrlen(scene->lights) - 1;
            }
        }
        ui->uiTop += btnH + UiPx(ui, 8);
    }

    { // Scrollable light list (3 visible rows, with inline color dot)
        static Rectangle lightPanelView = {0};
        static Vector2 lightPanelScroll = {0, 0};
        int lightCount = (int)arrlen(scene->lights);
        ScrollListState list =
            BeginScrollList(ui, lightCount, 3, UiPx(ui, 22), UiPx(ui, 10), &lightPanelScroll, &lightPanelView);

        for (int i = 0; i < lightCount; ++i) {
            LightSource *light = &scene->lights[i];
            int left = (int)list.contentRect.x;
            int right = (int)(list.contentRect.x + list.contentRect.width);
            int rh = list.rowHeight;

            Rectangle eyeRect = {(float)left, (float)list.scrollTop, (float)rh, (float)rh};
            left += rh + 2;
            if (DrawStyledButton(ui, eyeRect, GuiIconText(light->enabled ? ICON_EYE_ON : ICON_EYE_OFF, NULL),
                                 light->enabled, false, false, "Enable / Disable Light")) {
                light->enabled = !light->enabled;
            }

            Rectangle delRect = {(float)(right - rh), (float)list.scrollTop, (float)rh, (float)rh};
            right -= rh + 2;
            if (DrawStyledButton(ui, delRect, GuiIconText(ICON_BIN, NULL), false, false, true, "Delete Light")) {
                RemoveLight(scene, i);
                if (scene->activeLightIndex >= (int)arrlen(scene->lights)) {
                    scene->activeLightIndex = (int)arrlen(scene->lights) - 1;
                }
                break;
            }

            int lt = (light->type >= 0 && light->type < LIGHT_TYPE_COUNT) ? light->type : 0;
            Rectangle itemRect = {(float)left, (float)list.scrollTop, (float)(right - left), (float)rh};
            bool active = (i == scene->activeLightIndex);
            bool hovered = !GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), itemRect);
            if (hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                scene->activeLightIndex = i;
            }

            Color backCol = active ? COL_SAGE_BG : (hovered ? COL_SAGE_SOFT : COL_INPUT_BG);
            Color bdCol = active ? COL_SAGE_BORDER : (hovered ? COL_SAGE_ACTIVE : COL_BORDER);
            Color txtCol = active ? COL_SAGE_INK : (hovered ? COL_SAGE_INK : COL_INK);
            GuiDrawRectangle(itemRect, 1, bdCol, backCol);

            int dotSz = UiPx(ui, 10);
            int dotY = list.scrollTop + (rh - dotSz) / 2;
            GuiDrawRectangle((Rectangle){(float)(left + 5), (float)dotY, (float)dotSz, (float)dotSz}, 1,
                             COL_BORDER_DARK, ColorFromV4(light->color));
            GuiDrawText(TextFormat("Light %d (%s)", i, lightTypeNames[lt]),
                        (Rectangle){(float)(left + dotSz + 10), (float)list.scrollTop,
                                    (float)(right - left - dotSz - 12), (float)rh},
                        TEXT_ALIGN_LEFT, txtCol);
            list.scrollTop += rh + 2;
        }
        EndScrollList(&list);
    }

    // Active light inspector
    LightSource dummyLight = MakeDefaultLight(LIGHT_POINT);
    LightSource *activeLight = GetActiveLight(scene);
    bool noLight = (activeLight == NULL);
    if (noLight) {
        activeLight = &dummyLight;
    }
    bool locked = BeginConditionalLock(noLight);
    float inspectorTop = (float)ui->uiTop;

    DrawGroupHeader(ui, "LIGHT PROPERTIES", NULL, NULL, NULL, NULL);

    // Type segmented control
    DrawRowLabelFixed(ui, ui->contentX, ui->uiTop, ui->labelWidth, "Type");
    static const char *typeTips[LIGHT_TYPE_COUNT] = {
        [LIGHT_AMBIENT] = "Ambient light (uniform illumination)",
        [LIGHT_POINT] = "Point light (emits from 3D position)",
        [LIGHT_PARALLEL] = "Parallel directional light (sun-like direction)",
    };
    int lt = (activeLight->type >= 0 && activeLight->type < LIGHT_TYPE_COUNT) ? activeLight->type : 0;
    Rectangle typeRect = {(float)(ui->contentX + ui->labelWidth), (float)ui->uiTop,
                          (float)(ui->contentW - ui->labelWidth), (float)ui->controlHeight};
    activeLight->type =
        (LightType)DrawSegmentedControl(ui, typeRect, lightTypeNames, typeTips, LIGHT_TYPE_COUNT, lt, false);
    ui->uiTop += ui->rowHeight;

    // Color swatch + Enabled checkbox
    DrawRowLabelFixed(ui, ui->contentX, ui->uiTop, ui->labelWidth, "Color");
    int cx = ui->contentX + ui->labelWidth;
    int swW = UiPx(ui, 28);
    DrawColorSwatchV4(ui, (Rectangle){(float)cx, (float)ui->uiTop, (float)swW, (float)ui->controlHeight},
                      &activeLight->color, TextFormat("Light %d Color", scene->activeLightIndex), "Pick Light Color");
    float chkLeft = (float)(cx + swW + UiPx(ui, 12));
    DrawCheckItem(ui, &chkLeft, ui->uiTop, "Enabled", &activeLight->enabled, "Enable or mute this light source");
    ui->uiTop += ui->rowHeight;

    // Intensity slider + box
    float defInt = (activeLight->type == LIGHT_AMBIENT) ? 0.2f : 1.0f;
    SLIDER_BOX_ROW(ui, "Intensity", &activeLight->intensity, 0.0f, 3.0f, defInt, 0.02f, "%.2f",
                   "Light brightness multiplier (0.0 - 3.0)");

    // Position (Point) or Direction (Parallel)
    if (activeLight->type == LIGHT_POINT) {
        VEC3_ROW(ui, "Position", &activeLight->position, 0.0f, 0.05f, "%.2f", "Point Light Position X",
                 "Point Light Position Y", "Point Light Position Z");
    } else if (activeLight->type == LIGHT_PARALLEL) {
        VEC3_ROW(ui, "Direction", &activeLight->direction, 0.0f, 0.05f, "%.2f", "Parallel Light Direction X",
                 "Parallel Light Direction Y", "Parallel Light Direction Z");
    }

    if (noLight) {
        DrawDisabledOverlay(ui, inspectorTop, "No light selected");
    }
    EndConditionalLock(locked);
}

// ============================================================================
// Tab 4: Render
// ============================================================================

static void DrawRenderTab(UiContext *ui) {
    RenderSettings *settings = ui->settings;
    Scene *scene = ui->scene;
    int col2X = ui->contentX + ui->contentW / 2;

    { // PIPELINE group + Reset All button
        if (DrawGroupHeader(ui, "PIPELINE", "Reset all Render Settings to defaults", NULL, NULL, NULL)) {
            int keepW = settings->width;
            int keepH = settings->height;
            RenderingMethod keepMethod = settings->renderingMethod;
            *settings = MakeDefaultRenderSettings();
            settings->width = keepW;
            settings->height = keepH;
            settings->renderingMethod = keepMethod;
        }

        float l = (float)ui->contentX;
        DrawCheckItem(ui, &l, ui->uiTop, "Solid (Z-Buffer)", &settings->showSolid, "Fill triangles with Z-buffer");
        l = (float)col2X;
        DrawCheckItem(ui, &l, ui->uiTop, "Wireframe", &settings->showWireframe, "Draw wireframe triangle edges");
        ui->uiTop += ui->rowHeight;

        l = (float)ui->contentX;
        DrawCheckItem(ui, &l, ui->uiTop, "Backface Cull", &settings->backfaceCulling, "Cull back-facing triangles");
        l = (float)col2X;
        DrawCheckItem(ui, &l, ui->uiTop, "Z-Buffer View", &settings->showZBuffer,
                      "Visualize Z-buffer depth as grayscale");
        ui->uiTop += ui->rowHeight;

        l = (float)ui->contentX;
        DrawCheckItem(ui, &l, ui->uiTop, "Clip Lines", &settings->enableLineClipping,
                      "Enable 4D Liang-Barsky line clipping");
        l = (float)col2X;
        DrawCheckItem(ui, &l, ui->uiTop, "SSAA", &settings->enableSSAA, "Enable supersampling anti-aliasing");
        bool lockSsaa = BeginConditionalLock(!settings->enableSSAA);
        static const char *ssaaLabels[3] = {"2x", "3x", "4x"};
        static const char *ssaaTips[3] = {"2x SSAA", "3x SSAA", "4x SSAA"};
        int ssaaIdx = CLAMP(settings->ssaaFactor - 2, 0, 2);
        Rectangle ssaaRect = {l, (float)ui->uiTop, (float)(ui->contentX + ui->contentW) - l, (float)ui->controlHeight};
        ssaaIdx = DrawSegmentedControl(ui, ssaaRect, ssaaLabels, ssaaTips, 3, ssaaIdx, false);
        settings->ssaaFactor = ssaaIdx + 2;
        EndConditionalLock(lockSsaa);
        ui->uiTop += ui->rowHeight + UiPx(ui, 4);
    }

    { // FOG group (dependent controls dim when disabled)
        DrawGroupHeader(ui, "FOG", NULL, NULL, NULL, NULL);
        float l = (float)ui->contentX;
        DrawCheckItem(ui, &l, ui->uiTop, "Enable", &settings->enableFog, "Enable linear distance fog");

        bool lockFog = BeginConditionalLock(!settings->enableFog);
        int colLblX = (int)l + UiPx(ui, 10);
        int colLblW = UiPx(ui, 36);
        DrawRowLabelFixed(ui, colLblX, ui->uiTop, colLblW, "Color");
        DrawColorSwatchV4(
            ui,
            (Rectangle){(float)(colLblX + colLblW), (float)ui->uiTop, (float)UiPx(ui, 26), (float)ui->controlHeight},
            &settings->fogColor, "Fog Color", "Pick distance fog color");
        ui->uiTop += ui->rowHeight;

        // Near & Far sliders + boxes on one wide row
        int subLbl = UiPx(ui, 30);
        int boxW = UiPx(ui, 46);
        int gap = UiPx(ui, 4);
        int halfW = (ui->contentW - UiPx(ui, 8)) / 2;
        int slW = halfW - subLbl - boxW - gap;

        int x0 = ui->contentX;
        DrawRowLabelFixed(ui, x0, ui->uiTop, subLbl, "Near");
        DrawCrispSlider(ui, (Rectangle){(float)(x0 + subLbl), (float)ui->uiTop, (float)slW, (float)ui->controlHeight},
                        &settings->fogNear, 0.0f, 30.0f, "Fog start distance");
        FLOAT_BOX_EX(
            ui, &settings->fogNear, 2.0f, 0.05f, "%.1f", COL_BORDER, false,
            ((Rectangle){(float)(x0 + subLbl + slW + gap), (float)ui->uiTop, (float)boxW, (float)ui->controlHeight}),
            "Fog near distance");

        int x1 = ui->contentX + halfW + UiPx(ui, 8);
        int slW1 = (ui->contentX + ui->contentW) - x1 - subLbl - boxW - gap;
        DrawRowLabelFixed(ui, x1, ui->uiTop, subLbl, "Far");
        DrawCrispSlider(ui, (Rectangle){(float)(x1 + subLbl), (float)ui->uiTop, (float)slW1, (float)ui->controlHeight},
                        &settings->fogFar, 1.0f, 50.0f, "Fog end distance");
        FLOAT_BOX_EX(
            ui, &settings->fogFar, 15.0f, 0.1f, "%.1f", COL_BORDER, false,
            ((Rectangle){(float)(x1 + subLbl + slW1 + gap), (float)ui->uiTop, (float)boxW, (float)ui->controlHeight}),
            "Fog far distance");
        settings->fogNear = MAX(settings->fogNear, 0.0f);
        settings->fogFar = MAX(settings->fogFar, settings->fogNear + 0.05f);
        EndConditionalLock(lockFog);
        ui->uiTop += ui->rowHeight + UiPx(ui, 4);
    }

    { // OVERLAYS & VIEWPORT group
        DrawGroupHeader(ui, "OVERLAYS & VIEWPORT", NULL, NULL, NULL, NULL);
        float l = (float)ui->contentX;
        DrawCheckItem(ui, &l, ui->uiTop, "Cameras", &settings->showCameras, "Draw other camera frustum markers");
        DrawCheckItem(ui, &l, ui->uiTop, "Stats", &settings->showStats, "Show FPS & status HUD");
        DrawCheckItem(ui, &l, ui->uiTop, "All BBox", &settings->showBoundingBox, "Draw bounding boxes for all models");
        ui->uiTop += ui->rowHeight;

        l = (float)ui->contentX;
        DrawCheckItem(ui, &l, ui->uiTop, "Backdrop Grid", &settings->showBackdropGrid,
                      "Draw subtle 32px drafting grid in viewport");
        l = (float)col2X;
        DrawCheckItem(ui, &l, ui->uiTop, "Render Bounds", &settings->showRenderBounds,
                      "Draw dashed frame at NDC [-1, 1] clipping bounds");
        ui->uiTop += ui->rowHeight;

        SLIDER_BOX_ROW(ui, "Normal Len", &settings->normalLength, 0.05f, 2.0f, 0.5f, 0.02f, "%.2f",
                       "Drawn normal vector length");

        l = (float)ui->contentX;
        DrawCheckItem(ui, &l, ui->uiTop, "Scale Win", &settings->scaleWithWindow,
                      "Scale viewport automatically with window size");
        bool lockPx = BeginConditionalLock(settings->scaleWithWindow);
        int pxLblX = (int)l + UiPx(ui, 4);
        int pxLblW = UiPx(ui, 42);
        int pxBoxW = UiPx(ui, 54);
        int gap = UiPx(ui, 4);
        int pxSlW = (ui->contentX + ui->contentW) - (pxLblX + pxLblW + pxBoxW + gap);
        DrawRowLabelFixed(ui, pxLblX, ui->uiTop, pxLblW, "px/u");
        DrawCrispSlider(ui,
                        (Rectangle){(float)(pxLblX + pxLblW), (float)ui->uiTop, (float)pxSlW, (float)ui->controlHeight},
                        &settings->pixelsPerUnit, 50.0f, 1000.0f, "Pixels per NDC unit (fixed scale mode)");
        FLOAT_BOX_EX(ui, &settings->pixelsPerUnit, 450.0f, 2.0f, "%.1f", COL_BORDER, false,
                     ((Rectangle){(float)(pxLblX + pxLblW + pxSlW + gap), (float)ui->uiTop, (float)pxBoxW,
                                  (float)ui->controlHeight}),
                     "Pixels per NDC unit");
        settings->pixelsPerUnit = CLAMP(settings->pixelsPerUnit, 10.0f, 4000.0f);
        EndConditionalLock(lockPx);
        ui->uiTop += ui->rowHeight + UiPx(ui, 4);
    }

    { // SCENE COLORS 2x3 labeled grid
        DrawGroupHeader(ui, "SCENE COLORS", NULL, NULL, NULL, NULL);
        Vec4 *colorPtrs[6] = {
            &settings->backgroundColor,  &settings->wireframeColor,    &settings->activeModelColor,
            &settings->boundingBoxColor, &settings->vertexNormalColor, &settings->faceNormalColor,
        };
        const char *colorNames[6] = {"Background", "Wireframe", "Active", "BBox", "V-Normals", "F-Normals"};
        const char *colorTips[6] = {
            "Viewport background color",   "Default wireframe color", "Active model wireframe highlight",
            "Bounding box & bounds color", "Vertex normal ray color", "Face normal ray color",
        };
        int colW = ui->contentW / 3;
        int swSz = ui->controlHeight;
        for (int i = 0; i < 6; ++i) {
            int col = i % 3;
            int row = i / 3;
            int sx = ui->contentX + col * colW;
            int sy = ui->uiTop + row * ui->rowHeight;
            DrawColorSwatchV4(ui, (Rectangle){(float)sx, (float)sy, (float)swSz, (float)swSz}, colorPtrs[i],
                              colorNames[i], colorTips[i]);
            GuiDrawText(colorNames[i],
                        (Rectangle){(float)(sx + swSz + UiPx(ui, 5)), (float)sy, (float)(colW - swSz - UiPx(ui, 6)),
                                    (float)swSz},
                        TEXT_ALIGN_LEFT, COL_INK);
        }
        ui->uiTop += 2 * ui->rowHeight + UiPx(ui, 4);
    }

    { // Collapsible DEBUG group (collapsed by default)
        static bool showDebug = false;
        if (DrawCollapsibleGroupHeader(ui, "DEBUG", &showDebug,
                                       "Toggle debug layer, movement step, and problem pixel")) {
            float l = (float)ui->contentX;
            DrawCheckItem(ui, &l, ui->uiTop, "Debug Layer", &settings->showDebugLayer,
                          "Enable Raylib debug overlay texture");
            ui->uiTop += ui->rowHeight;

            SLIDER_BOX_ROW(ui, "Move Step", &scene->step, 0.05f, 3.0f, 1.0f, 0.02f, "%.2f",
                           "Camera/model movement speed multiplier");

            l = (float)ui->contentX;
            DrawCheckItem(ui, &l, ui->uiTop, "Problem Px", &settings->showProblem,
                          "Highlight a specific pixel for debugging");
            bool lockProb = BeginConditionalLock(!settings->showProblem);
            int xLbl = UiPx(ui, 16);
            int pBoxW = UiPx(ui, 56);
            int g = UiPx(ui, 6);
            int pyX = ui->contentX + ui->contentW - pBoxW;
            int pyLblX = pyX - xLbl;
            int pxX = pyLblX - g - pBoxW;
            int pxLblX = pxX - xLbl;
            DrawRowLabelFixed(ui, pxLblX, ui->uiTop, xLbl, "X");
            INT_BOX_EX(ui, &settings->problemX, 300,
                       ((Rectangle){(float)pxX, (float)ui->uiTop, (float)pBoxW, (float)ui->controlHeight}),
                       "Problem Pixel X");
            DrawRowLabelFixed(ui, pyLblX, ui->uiTop, xLbl, "Y");
            INT_BOX_EX(ui, &settings->problemY, 300,
                       ((Rectangle){(float)pyX, (float)ui->uiTop, (float)pBoxW, (float)ui->controlHeight}),
                       "Problem Pixel Y");
            EndConditionalLock(lockProb);
            ui->uiTop += ui->rowHeight;
        }
    }
}

// ============================================================================
// Floating Overlays: Help Cheat-Sheet, Scaled Color Picker, File Dialog
// ============================================================================

static void DrawHelpPopover(UiContext *ui) {
    if (!(*ui->showHelp)) {
        return;
    }

    int popW = UiPx(ui, 290);
    int headH = UiPx(ui, 24);
    int lineH = UiPx(ui, 18);
    static const char *keys[] = {
        "M", "G", "F", "`", "WASD", "Space / Ctrl", "Arrows / Q E", "+ / -", "LMB / RMB", "Box Drag", "Double-Click"};
    static const char *descs[] = {"Toggle Camera / Model mode",   "Toggle Local / World space",
                                  "Focus camera on active model", "Show / hide Controls panel",
                                  "Move forward / back / strafe", "Move up / down",
                                  "Pitch / Yaw / Roll",           "Zoom / Scale",
                                  "Pan / Rotate in viewport",     "Scrub value (Shift 10x, Alt 0.1x)",
                                  "Reset numeric box to default"};
    int rowCount = (int)(sizeof(keys) / sizeof(keys[0]));
    int popH = headH + UiPx(ui, 14) + rowCount * lineH;

    int x = (int)(ui->uiRect.x + ui->uiRect.width) + UiPx(ui, 8);
    if (x + popW > ui->settings->width - 8) {
        x = MAX(8, ui->settings->width - popW - 8);
    }
    int y = CLAMP((int)ui->uiRect.y + UiPx(ui, 32), 8, MAX(8, ui->settings->height - popH - 8));
    Rectangle bounds = {(float)x, (float)y, (float)popW, (float)popH};
    ui->helpRect = bounds;

    if (!ui->openedHelpThisFrame && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
        !CheckCollisionPointRec(GetMousePosition(), bounds) &&
        !CheckCollisionPointRec(GetMousePosition(), ui->uiRect)) {
        *ui->showHelp = false;
        return;
    }

    GuiDrawRectangle(bounds, 1, COL_SAGE_BORDER, COL_PANEL_BG);
    DrawRectangle(x + 1, y + 1, popW - 2, headH - 1, COL_WELL_BG);
    DrawLine(x + 1, y + headH, x + popW - 1, y + headH, COL_BORDER);
    GuiDrawText("SHORTCUTS", (Rectangle){(float)(x + UiPx(ui, 8)), (float)y, (float)(popW - 36), (float)headH},
                TEXT_ALIGN_LEFT, COL_INK);

    int closeSz = UiPx(ui, 18);
    Rectangle closeR = {(float)(x + popW - closeSz - 4), (float)(y + (headH - closeSz) / 2), (float)closeSz,
                        (float)closeSz};
    if (DrawStyledButton(ui, closeR, "x", false, false, true, "Close")) {
        *ui->showHelp = false;
        return;
    }

    int ky = y + headH + UiPx(ui, 6);
    int keyColW = UiPx(ui, 102);
    for (int i = 0; i < rowCount; ++i) {
        GuiDrawText(keys[i], (Rectangle){(float)(x + UiPx(ui, 8)), (float)ky, (float)keyColW, (float)lineH},
                    TEXT_ALIGN_LEFT, COL_SAGE_INK);
        GuiDrawText(descs[i],
                    (Rectangle){(float)(x + UiPx(ui, 8) + keyColW), (float)ky, (float)(popW - keyColW - UiPx(ui, 16)),
                                (float)lineH},
                    TEXT_ALIGN_LEFT, COL_INK_MUTED);
        ky += lineH;
    }
}

static void DrawColorPickerPopup(UiContext *ui) {
    Vec4 *val4 = *ui->colorPickerValue;
    Vec3 *val3 = *ui->colorPickerValue3;
    if (val4 == NULL && val3 == NULL) {
        return;
    }

    int pad = UiPx(ui, 8);
    int headH = UiPx(ui, 24);
    int hueW = MAX(14, UiPx(ui, 16));
    int barGap = UiPx(ui, 6);
    int svSize = UiPx(ui, 136);
    int alphaH = (val4 != NULL) ? (hueW + barGap) : 0;
    int totalW = pad * 2 + svSize + barGap + hueW;
    int totalH = headH + pad * 2 + svSize + alphaH;

    int x = CLAMP(*ui->colorPickerX, 6, MAX(6, ui->settings->width - totalW - 6));
    int y = CLAMP(*ui->colorPickerY, 6, MAX(6, ui->settings->height - totalH - 6));
    Rectangle bounds = {(float)x, (float)y, (float)totalW, (float)totalH};

    if (!ui->openedPickerThisFrame && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
        !CheckCollisionPointRec(GetMousePosition(), bounds)) {
        *ui->colorPickerValue = NULL;
        *ui->colorPickerValue3 = NULL;
        return;
    }

    static float hue = 0.f;
    Vec3 curRgb = (val4 != NULL) ? val4->rgb : *val3;
    Vector3 hsv = ConvertRGBtoHSV((Vector3){curRgb.r, curRgb.g, curRgb.b});
    if (!IS_ZERO(hsv.y) && !IS_ZERO(hsv.z)) {
        hue = hsv.x;
    } else {
        hsv.x = hue;
    }

    GuiDrawRectangle(bounds, 1, COL_SAGE_BORDER, COL_PANEL_BG);
    DrawRectangle(x + 1, y + 1, totalW - 2, headH - 1, COL_WELL_BG);
    DrawLine(x + 1, y + headH, x + totalW - 1, y + headH, COL_BORDER);

    Color previewCol = ColorFromV4((Vec4){curRgb.r, curRgb.g, curRgb.b, 1.0f});
    const char *title = (*ui->colorPickerTitle != NULL) ? *ui->colorPickerTitle : "Color";
    const char *hexStr = TextFormat("#%02X%02X%02X", previewCol.r, previewCol.g, previewCol.b);
    GuiDrawText(title, (Rectangle){(float)(x + pad), (float)y, (float)(totalW - pad * 2 - 58), (float)headH},
                TEXT_ALIGN_LEFT, COL_INK);
    GuiDrawText(hexStr, (Rectangle){(float)(x + totalW - pad - 58), (float)y, 58.0f, (float)headH}, TEXT_ALIGN_RIGHT,
                COL_INK_MUTED);

    Rectangle svRect = {(float)(x + pad), (float)(y + headH + pad), (float)svSize, (float)svSize};
    GuiColorPanelHSV(svRect, NULL, &hsv);

    Rectangle rectHue = {svRect.x + svRect.width + barGap, svRect.y, (float)hueW, svRect.height};
    GuiColorBarHue(rectHue, NULL, &hsv.x);

    if (val4 != NULL) {
        Rectangle rectAlpha = {svRect.x, svRect.y + svRect.height + barGap, svRect.width + barGap + hueW, (float)hueW};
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
    static bool showHelp = false;
    static bool controlActiveModel = false;
    static bool relativeToCamera = true;
    static UiTab activeTab = UI_TAB_MODELS;
    static GuiWindowFileDialogState fileDialogState = {};
    static FileDialogOperation fileDialogOperation = (FileDialogOperation)0;
    static Vec4 *colorPickerValue = NULL;
    static Vec3 *colorPickerValue3 = NULL;
    static const char *colorPickerTitle = NULL;
    static int colorPickerX = 0, colorPickerY = 0;
    static int activeBoxId = -1;
    static int activeSliderId = -1;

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

    static float tabScrollY[UI_TAB_COUNT] = {0};
    static int lastContentHeight[UI_TAB_COUNT] = {0};

    // Responsive scale based on window dimensions, keeping text legible at all sizes
    float scaleH = (float)settings->height / 900.0f;
    float scaleW = (float)settings->width / 1280.0f;
    float uiScale = CLAMP(MIN(scaleH, scaleW), 0.85f, 1.45f);
    int textSize = CLAMP((int)roundf(12.0f * uiScale), 11, 17);
    GuiSetStyle(DEFAULT, TEXT_SIZE, textSize);

    int pad = MAX(8, (int)roundf(12.0f * uiScale));
    int maxUiWidth = MAX(320, (int)(settings->width * 0.45f));
    int uiWidth = CLAMP((int)roundf(400.0f * uiScale), 340, maxUiWidth);
    int uiHeight = MAX(180, settings->height - 2 * pad);
    Rectangle uiRect = {(float)pad, (float)pad, (float)uiWidth, (float)uiHeight};

    // Collapsed pill rect (also used for viewport click exclusion)
    int pillBtnSz = MAX(20, (int)roundf(22.0f * uiScale));
    int pillW = pillBtnSz + GuiGetTextWidth("CONTROLS") + (int)roundf(22.0f * uiScale);
    int pillH = pillBtnSz + 8;
    Rectangle toggleRect = {(float)pad, (float)pad, (float)pillW, (float)pillH};

    UiContext ui = {
        .settings = settings,
        .scene = scene,
        .scale = uiScale,
        .pad = pad,
        .contentX = pad + MAX(8, (int)roundf(10.0f * uiScale)),
        .contentW = uiWidth - 2 * MAX(8, (int)roundf(10.0f * uiScale)),
        .uiTop = pad,
        .rowHeight = MAX(22, (int)roundf(25.0f * uiScale)),
        .controlHeight = MAX(18, (int)roundf(20.0f * uiScale)),
        .labelWidth = MAX(76, (int)roundf(88.0f * uiScale)),
        .checkSize = MAX(12, (int)roundf(14.0f * uiScale)),
        .textSize = textSize,
        .uiRect = uiRect,
        .panelClip = uiRect,
        .toggleRect = toggleRect,
        .helpRect = {0},
        .activeBoxId = &activeBoxId,
        .activeSliderId = &activeSliderId,
        .colorPickerValue = &colorPickerValue,
        .colorPickerValue3 = &colorPickerValue3,
        .colorPickerTitle = &colorPickerTitle,
        .colorPickerX = &colorPickerX,
        .colorPickerY = &colorPickerY,
        .fileDialogState = &fileDialogState,
        .fileDialogOperation = &fileDialogOperation,
        .showInterface = &showInterface,
        .showHelp = &showHelp,
        .controlActiveModel = &controlActiveModel,
        .relativeToCamera = &relativeToCamera,
        .activeTab = &activeTab,
    };

    if (fileDialogState.windowActive || colorPickerValue != NULL || colorPickerValue3 != NULL) {
        GuiLock();
    }

    HandleSceneInput(&ui);
    DrawHudStats(&ui);

    if (!showInterface) {
        GuiDrawRectangle(toggleRect, 1, COL_PANEL_BORDER, COL_PANEL_BG);
        Rectangle eyeR = {toggleRect.x + 4, toggleRect.y + 4, (float)pillBtnSz, (float)pillBtnSz};
        bool clickedEye = DrawStyledButton(&ui, eyeR, GuiIconText(ICON_EYE_OFF, NULL), false, false, false,
                                           "Show Controls Panel (Shortcut: `)");
        Rectangle pillLbl = {eyeR.x + eyeR.width + 6, toggleRect.y, toggleRect.width - pillBtnSz - 12,
                             toggleRect.height};
        GuiDrawText("CONTROLS", pillLbl, TEXT_ALIGN_LEFT, COL_INK);
        bool clickedPill = !GuiIsLocked() && CheckCollisionPointRec(GetMousePosition(), toggleRect) &&
            IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
        if (clickedEye || clickedPill) {
            showInterface = true;
        }
        SetMouseCursor(MOUSE_CURSOR_DEFAULT);
        return;
    }

    // Panel shell background + 1px border
    GuiDrawRectangle(uiRect, 1, COL_PANEL_BORDER, COL_PANEL_BG);

    int chromeH = DrawPanelChrome(&ui);
    int footerH = UiPx(&ui, 24);
    Rectangle panelClip = {uiRect.x + 2, uiRect.y + chromeH, uiRect.width - 4,
                           MAX(0.0f, uiRect.height - chromeH - footerH - 1)};
    ui.panelClip = panelClip;
    ui.uiTop = (int)(panelClip.y + UiPx(&ui, 8) + tabScrollY[activeTab]);

    int contentStartY = ui.uiTop;
    BeginScissorMode((int)panelClip.x, (int)panelClip.y, (int)panelClip.width, (int)panelClip.height);

    switch (activeTab) {
        case UI_TAB_MODELS: DrawModelsTab(&ui); break;
        case UI_TAB_CAMERA: DrawCameraTab(&ui); break;
        case UI_TAB_LIGHTS: DrawLightsTab(&ui); break;
        case UI_TAB_RENDER: DrawRenderTab(&ui); break;
        default: break;
    }

    EndScissorMode();

    lastContentHeight[activeTab] = ui.uiTop - contentStartY + UiPx(&ui, 14);
    float maxScroll = MAX(0.0f, (float)lastContentHeight[activeTab] - panelClip.height);
    if (!GuiIsLocked() && !ui.mouseInInnerScroll && CheckCollisionPointRec(GetMousePosition(), panelClip)) {
        float wheel = GetMouseWheelMove();
        if (wheel != 0.0f) {
            tabScrollY[activeTab] += wheel * 28.0f * uiScale;
        }
    }
    tabScrollY[activeTab] = CLAMP(tabScrollY[activeTab], -maxScroll, 0.0f);

    // Subtle right-edge scroll indicator if active tab overflows a short window
    if (maxScroll > 1.0f && panelClip.height > 20.0f) {
        float ratio = panelClip.height / (float)lastContentHeight[activeTab];
        float thumbH = MAX(18.0f, panelClip.height * ratio);
        float scrollFrac = (-tabScrollY[activeTab]) / maxScroll;
        float thumbY = panelClip.y + scrollFrac * (panelClip.height - thumbH);
        DrawRectangle((int)(uiRect.x + uiRect.width - 5), (int)thumbY, 3, (int)thumbH, COL_BORDER_DARK);
    }

    // Crisp status footer bar
    int footerY = (int)(uiRect.y + uiRect.height) - footerH;
    DrawLine((int)uiRect.x + 1, footerY, (int)(uiRect.x + uiRect.width) - 1, footerY, COL_BORDER);
    const char *footerText = "Drag boxes <-> to scrub  |  Double-click to reset";
    if (activeTab == UI_TAB_MODELS) {
        const Model *m = GetActiveModel(scene);
        if (m != NULL) {
            footerText = TextFormat("Active: %s  |  %d tris", m->name, m->faceCount);
        }
    } else if (activeTab == UI_TAB_RENDER) {
        footerText = TextFormat("%s  |  %dx%d",
                                (settings->renderingMethod == RENDERING_METHOD_OPENGL) ? "OpenGL" : "Software Z-Buffer",
                                settings->width, settings->height);
    }
    GuiDrawText(footerText, (Rectangle){(float)ui.contentX, (float)footerY, (float)ui.contentW, (float)footerH},
                TEXT_ALIGN_LEFT, COL_INK_MUTED);

    // Global overlays (tooltips, shortcuts, color picker, file dialog) always render unlocked on top
    GuiUnlock();
    DrawHelpPopover(&ui);
    DrawColorPickerPopup(&ui);
    HandleFileDialog(&ui);
    if (ui.tooltip != NULL) {
        Vector2 mouse = GetMousePosition();
        DrawCrispTooltip(&ui, ui.tooltip, (int)mouse.x, (int)mouse.y);
    }

    SetMouseCursor(ui.wantResizeCursor ? MOUSE_CURSOR_RESIZE_EW : MOUSE_CURSOR_DEFAULT);
}
