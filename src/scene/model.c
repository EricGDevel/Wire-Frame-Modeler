#include "scene/model.h"
#include "raylib.h"

#include <ctype.h> // For character checking functions
#include <stdio.h> // For snprintf
#include <string.h> // For strlen, strncmp
#include "stb_ds.h" // For dynamic arrays


//
// Provided helper functions
//

static inline bool iswhitespace(char c) { return (isspace((unsigned char)c) && c != '\n'); }

static int ParseNextInt(const char *str, int *start, int len) {
    int sign = 1;
    int result = 0;

    int i = *start;
    for (; i < len; ++i) {
        if (str[i] == '-') {
            ++i;
            sign = -1;
            break;
        } else if (str[i] == '+') {
            ++i;
            sign = 1;
            break;
        } else if (str[i] >= '0' && str[i] <= '9') {
            break;
        } else if (iswhitespace(str[i])) {
            continue;
        }

        // Empty number, either reached newline, EOF or non-number character
        return 0;
    }

    for (; i < len; ++i) {
        if (str[i] < '0' || str[i] > '9') {
            break;
        }

        result *= 10;
        result += (int)(str[i] - '0');
    }

    result *= sign;
    *start = i;

    return result;
}

static float ParseNextFloat(const char *str, int *start, int len) {
    bool parse_before_dot = true;
    int sign = 1;

    int i = *start;
    for (; i < len; ++i) {
        if (str[i] == '.') {
            ++i;
            parse_before_dot = false;
            break;
        } else if (str[i] == '-') {
            ++i;
            sign = -1;
            break;
        } else if (str[i] == '+') {
            ++i;
            sign = 1;
            break;
        } else if (str[i] >= '0' && str[i] <= '9') {
            break;
        } else if (iswhitespace(str[i])) {
            continue;
        }

        // Empty number, either reached newline, EOF or non-number character
        return 0.f;
    }

    double before_dot = 0.0;
    double after_dot = 0.0;
    double frac_scale = 1.0;

    if (parse_before_dot) {
        for (; i < len; ++i) {
            if (str[i] < '0' || str[i] > '9') {
                break;
            }

            before_dot = before_dot * 10.0 + (double)(str[i] - '0');
        }
    }
    if (i < len && str[i] == '.') {
        ++i;
        for (; i < len; ++i) {
            if (str[i] < '0' || str[i] > '9') {
                break;
            }

            after_dot = after_dot * 10.0 + (double)(str[i] - '0');
            frac_scale *= 10.0;
        }
    }

    double result = before_dot + after_dot / frac_scale;

    if (i < len && (str[i] == 'e' || str[i] == 'E')) {
        ++i;
        int exp_sign = 1;
        if (i < len && str[i] == '-') {
            exp_sign = -1;
            ++i;
        } else if (i < len && str[i] == '+') {
            ++i;
        }
        int exp_val = 0;
        for (; i < len; ++i) {
            if (str[i] < '0' || str[i] > '9') {
                break;
            }
            exp_val = exp_val * 10 + (int)(str[i] - '0');
        }
        result *= pow(10.0, (double)(exp_sign * exp_val));
    }

    result *= (double)sign;
    *start = i;

    return (float)result;
}

static Vec2 ParseNextVec2(const char *str, int *start, int len) {
    Vec2 v;
    int i = *start;
    v.x = ParseNextFloat(str, &i, len);
    v.y = ParseNextFloat(str, &i, len);
    *start = i;
    return v;
}

static Vec3 ParseNextVec3(const char *str, int *start, int len) {
    Vec3 v;
    int i = *start;
    v.x = ParseNextFloat(str, &i, len);
    v.y = ParseNextFloat(str, &i, len);
    v.z = ParseNextFloat(str, &i, len);
    *start = i;
    return v;
}
// Helper functions end


// Converts a 1-based OBJ index (positive or negative relative to count) into a 1-based index, or 0 if invalid.
static unsigned int ResolveObjIndex(int raw, int count) {
    if (raw > 0) {
        return (unsigned int)raw;
    }
    if (raw < 0) {
        int resolved = count + 1 + raw;
        return (resolved >= 1 && resolved <= count) ? (unsigned int)resolved : 0;
    }
    return 0;
}

static FaceElement ParseNextFaceElement(const char *str, int *start, int len, int vCount, int vtCount, int vnCount) {
    FaceElement e = {.v = 0, .vt = 0, .vn = 0};
    int i = *start;

    e.v = ResolveObjIndex(ParseNextInt(str, &i, len), vCount);
    if (i >= len || str[i] != '/') {
        // End of element
        goto cleanup;
    }
    i++;

    // If vt is missing (x//z or x/), do not skip past whitespace into the next face element
    if (i >= len || iswhitespace(str[i]) || str[i] == '\n') {
        goto cleanup;
    }
    if (str[i] != '/') {
        e.vt = ResolveObjIndex(ParseNextInt(str, &i, len), vtCount);
    }
    if (i >= len || str[i] != '/') {
        // End of element
        goto cleanup;
    }
    i++;

    if (i >= len || iswhitespace(str[i]) || str[i] == '\n') {
        goto cleanup;
    }
    e.vn = ResolveObjIndex(ParseNextInt(str, &i, len), vnCount);

cleanup:
    *start = i;
    return e;
}

// Parses a face line (triangles, quads, or convex n-gons) and fan-triangulates it into model->faces.
static void ParseFaceIntoTriangles(const char *str, int *start, int len, int vCount, int vtCount, int vnCount,
                                   TriangleFace **faces) {
    FaceElement elems[64];
    int count = 0;
    int i = *start;

    while (i < len && count < 64) {
        while (i < len && (str[i] == ' ' || str[i] == '\t' || str[i] == '\r')) {
            ++i;
        }
        if (i >= len || str[i] == '\n' || str[i] == '#') {
            break;
        }
        int prev = i;
        FaceElement e = ParseNextFaceElement(str, &i, len, vCount, vtCount, vnCount);
        if (i == prev || e.v == 0) {
            break;
        }
        elems[count++] = e;
    }

    for (int k = 1; k + 1 < count; ++k) {
        TriangleFace tri = {.a = elems[0], .b = elems[k], .c = elems[k + 1]};
        arrput(*faces, tri);
    }

    *start = i;
}


static void updateBoundsVectors(Vec3 *v, Vec3 *min, Vec3 *max) {
    for (int i = 0; i < 3; i++) {
        if (v->values[i] > max->values[i]) {
            max->values[i] = v->values[i];
        }
        if (v->values[i] < min->values[i]) {
            min->values[i] = v->values[i];
        }
    }
}

Mat4 CalcModelTransform(Model *m) {
    Mat4 pos = M4Translate(m->position);
    Mat4 rotate = GetRotationM4(m->rotation);
    Mat4 scale = M4Scale(m->scale.x, m->scale.y, m->scale.z);
    return M4MulM4(M4MulM4(pos, rotate), scale);
}

Vec3 CalcFaceNormal(Vec3 a, Vec3 b, Vec3 c) {
    Vec3 e1 = V3Sub(b, a);
    Vec3 e2 = V3Sub(c, a);
    return V3Normalize(V3Cross(e1, e2));
}

Vec3 CalcFaceCenter(Vec3 a, Vec3 b, Vec3 c) { return V3DivS(V3Add(V3Add(a, b), c), 3.0f); }

bool GetFaceVertices(const Model *m, const TriangleFace *f, Vec3 *a, Vec3 *b, Vec3 *c) {
    int aIndex = (int)f->a.v, bIndex = (int)f->b.v, cIndex = (int)f->c.v;
    if (aIndex <= 0 || bIndex <= 0 || cIndex <= 0 || aIndex > m->vertexCount || bIndex > m->vertexCount ||
        cIndex > m->vertexCount) {
        return false;
    }
    *a = m->vertices[aIndex - 1];
    *b = m->vertices[bIndex - 1];
    *c = m->vertices[cIndex - 1];
    return true;
}

void TransformFaceToWorld(const Model *m, Vec3 a, Vec3 b, Vec3 c, Vec3 *wA, Vec3 *wB, Vec3 *wC) {
    Mat4 modelMat = m->modelTransform;
    *wA = M4MulV3(modelMat, a);
    *wB = M4MulV3(modelMat, b);
    *wC = M4MulV3(modelMat, c);
}

bool GetFaceWorldVertices(const Model *m, const TriangleFace *f, Vec3 *wA, Vec3 *wB, Vec3 *wC) {
    Vec3 a, b, c;
    if (!GetFaceVertices(m, f, &a, &b, &c)) {
        return false;
    }
    TransformFaceToWorld(m, a, b, c, wA, wB, wC);
    return true;
}

// Gets vertex normals for a face; defaults to the face normal if vertex normals aren't provided.
bool GetFaceNormals(const Model *m, const TriangleFace *f, Vec3 *nA, Vec3 *nB, Vec3 *nC) {
    int aIndex = (int)f->a.vn, bIndex = (int)f->b.vn, cIndex = (int)f->c.vn;
    if (aIndex <= 0 || bIndex <= 0 || cIndex <= 0 || aIndex > m->normalCount || bIndex > m->normalCount ||
        cIndex > m->normalCount) {
        Vec3 a, b, c;
        if (!GetFaceVertices(m, f, &a, &b, &c)) {
            return false;
        }
        Vec3 faceNormal = CalcFaceNormal(a, b, c);
        *nA = faceNormal;
        *nB = faceNormal;
        *nC = faceNormal;
        return true;
    }
    *nA = m->normals[aIndex - 1];
    *nB = m->normals[bIndex - 1];
    *nC = m->normals[cIndex - 1];
    return true;
}

void TransformFaceNormalsToWorld(const Model *m, Vec3 nA, Vec3 nB, Vec3 nC, Vec3 *wNA, Vec3 *wNB, Vec3 *wNC) {
    // Guard against zero scale components while preserving sign (for reflections)
    Vec3 safeScale = {
        copysignf(MAX(fabsf(m->scale.x), EPSILON), m->scale.x),
        copysignf(MAX(fabsf(m->scale.y), EPSILON), m->scale.y),
        copysignf(MAX(fabsf(m->scale.z), EPSILON), m->scale.z),
    };

    // Scale vectors to world size
    nA = V3Div(nA, safeScale);
    nB = V3Div(nB, safeScale);
    nC = V3Div(nC, safeScale);

    // Rotate normals by model rotation
    Mat3 modelRotationMatrix = GetRotationM3(m->rotation);
    *wNA = M3MulV3(modelRotationMatrix, nA);
    *wNB = M3MulV3(modelRotationMatrix, nB);
    *wNC = M3MulV3(modelRotationMatrix, nC);

    // Normalise
    *wNA = V3Normalize(*wNA);
    *wNB = V3Normalize(*wNB);
    *wNC = V3Normalize(*wNC);
}

bool GetFaceWorldNormals(const Model *m, const TriangleFace *f, Vec3 *wNA, Vec3 *wNB, Vec3 *wNC) {
    Vec3 nA, nB, nC;
    if (!GetFaceNormals(m, f, &nA, &nB, &nC)) {
        return false;
    }
    TransformFaceNormalsToWorld(m, nA, nB, nC, wNA, wNB, wNC);
    return true;
}

bool GetFaceTextures(const Model *m, const TriangleFace *f, Vec2 *tA, Vec2 *tB, Vec2 *tC) {
    int aIndex = (int)f->a.vt, bIndex = (int)f->b.vt, cIndex = (int)f->c.vt;
    if (aIndex <= 0 || bIndex <= 0 || cIndex <= 0 || aIndex > m->textureCount || bIndex > m->textureCount ||
        cIndex > m->textureCount) {
        return false;
    }
    *tA = m->textures[aIndex - 1];
    *tB = m->textures[bIndex - 1];
    *tC = m->textures[cIndex - 1];
    return true;
}

static bool HasKeywordPrefix(const char *data, int i, int dataSize, const char *keyword) {
    int kwLen = (int)strlen(keyword);
    if (i + kwLen > dataSize || strncmp(data + i, keyword, (size_t)kwLen) != 0) {
        return false;
    }
    return (i + kwLen == dataSize) || iswhitespace(data[i + kwLen]) || data[i + kwLen] == '\n';
}

Material MakeDefaultMaterial(void) {
    return (Material){
        .ambientColor = {0.22f, 0.23f, 0.26f},
        .emissiveColor = {0.0f, 0.0f, 0.0f},
        .diffuseColor = {0.76f, 0.78f, 0.80f},
        .specularColor = {0.55f, 0.57f, 0.60f},
        .shininess = 32.0f,
    };
}

void FormatModelName(const char *path, char *out, int outCap) {
    if (out == NULL || outCap <= 0) {
        return;
    }
    if (path == NULL || path[0] == '\0') {
        snprintf(out, (size_t)outCap, "Model");
        return;
    }

    // Extract basename after last '/' or '\'
    const char *base = path;
    for (const char *p = path; *p != '\0'; ++p) {
        if (*p == '/' || *p == '\\') {
            base = p + 1;
        }
    }

    // Strip trailing ".obj" (case-insensitive)
    size_t len = strlen(base);
    if (len >= 4 && tolower((unsigned char)base[len - 4]) == '.' && tolower((unsigned char)base[len - 3]) == 'o' &&
        tolower((unsigned char)base[len - 2]) == 'b' && tolower((unsigned char)base[len - 1]) == 'j') {
        len -= 4;
    }

    // Copy into out converting '_' / '-' to spaces and applying Title Case
    int pos = 0;
    bool newWord = true;
    for (size_t i = 0; i < len && pos < outCap - 1; ++i) {
        unsigned char c = (unsigned char)base[i];
        if (c == '_' || c == '-' || isspace(c)) {
            if (pos > 0 && out[pos - 1] != ' ') {
                out[pos++] = ' ';
            }
            newWord = true;
        } else {
            out[pos++] = (char)(newWord ? toupper(c) : tolower(c));
            newWord = false;
        }
    }
    while (pos > 0 && out[pos - 1] == ' ') {
        --pos;
    }
    out[pos] = '\0';

    if (pos == 0) {
        snprintf(out, (size_t)outCap, "Model");
    }
}

static Model LoadModel(const char *data, int dataSize) {
    Model model = {};

    Vec3 minBound = (Vec3){INFINITY, INFINITY, INFINITY}, maxBound = (Vec3){-INFINITY, -INFINITY, -INFINITY};
    int lineIndex = 0;
    for (int i = 0; data != NULL && i < dataSize; ++i) {
        // Skip leading horizontal whitespace
        while (i < dataSize && iswhitespace(data[i])) {
            ++i;
        }
        if (i >= dataSize) {
            break;
        }

        // Parsed using the following specification:
        // https://www.martinreddy.net/gfx/3d/OBJ.spec
        switch (data[i]) {
            case '\n':
            case '#': {
                // Blank line or OBJ comment, ignore line
            } break;

            case 'o':
            case 'g':
            case 's': {
                // Harmless object/group/smoothing directives
                if (i + 1 < dataSize && !iswhitespace(data[i + 1]) && data[i + 1] != '\n') {
                    TraceLog(
                        LOG_WARNING,
                        "%d: OBJ Loader: Unhandled character '%c' when parsing a line, skipping the rest of the line",
                        lineIndex, data[i]);
                }
            } break;

            case 'm':
            case 'u': {
                // Silently ignore mtllib / usemtl directives
                if (!HasKeywordPrefix(data, i, dataSize, "mtllib") && !HasKeywordPrefix(data, i, dataSize, "usemtl")) {
                    TraceLog(
                        LOG_WARNING,
                        "%d: OBJ Loader: Unhandled character '%c' when parsing a line, skipping the rest of the line",
                        lineIndex, data[i]);
                }
            } break;

            case 'v': {
                ++i;
                if (i >= dataSize) {
                    break;
                }
                if (iswhitespace(data[i])) {
                    // Geometric Vertex
                    Vec3 v = ParseNextVec3(data, &i, dataSize);
                    updateBoundsVectors(&v, &minBound, &maxBound);
                    arrput(model.vertices, v);
                } else if (data[i] == 'n' && i + 1 < dataSize && iswhitespace(data[i + 1])) {
                    // Vertex Normal
                    ++i;
                    Vec3 normal = ParseNextVec3(data, &i, dataSize);
                    arrput(model.normals, normal);
                } else if (data[i] == 't' && i + 1 < dataSize && iswhitespace(data[i + 1])) {
                    // Vertex Texture
                    ++i;
                    Vec2 texture = ParseNextVec2(data, &i, dataSize);
                    arrput(model.textures, texture);
                } else {
                    TraceLog(LOG_WARNING,
                             "%d: OBJ Loader: Unhandled character '%c' when parsing a vertex, skipping the rest of "
                             "the line",
                             lineIndex, data[i]);
                }
                break;
            }

            case 'f': {
                ++i;
                if (i < dataSize && iswhitespace(data[i])) {
                    ParseFaceIntoTriangles(data, &i, dataSize, (int)arrlen(model.vertices), (int)arrlen(model.textures),
                                           (int)arrlen(model.normals), &model.faces);
                }
                break;
            }

            default: {
                TraceLog(LOG_WARNING,
                         "%d: OBJ Loader: Unhandled character '%c' when parsing a line, skipping the rest of the line",
                         lineIndex, data[i]);
            } break;
        }

        // Ignore the rest of the line
        while ((i < dataSize) && (data[i] != '\n')) {
            ++i;
        }

        lineIndex += 1;
    }

    if (arrlen(model.vertices) == 0) {
        minBound = (Vec3){0.0f, 0.0f, 0.0f};
        maxBound = (Vec3){0.0f, 0.0f, 0.0f};
    }

    model.position = (Vec3){0, 0, 0};
    model.rotation = (Vec3){0, 0, 0};
    model.scale = (Vec3){1, 1, 1};
    model.minBound = minBound;
    model.maxBound = maxBound;

    model.vertexCount = arrlen(model.vertices);
    model.textureCount = arrlen(model.textures);
    model.normalCount = arrlen(model.normals);
    model.faceCount = arrlen(model.faces);

    snprintf(model.name, sizeof(model.name), "Model");
    model.hidden = false;
    model.showBoundingBox = false;
    model.showVertexNormals = false;
    model.showFaceNormals = false;
    model.shadingMode = SHADING_FLAT;
    model.material = MakeDefaultMaterial();
    model.modelTransform = CalcModelTransform(&model);

    return model;
}

Model LoadModelFromStr(const char *str) {
    return (str != NULL) ? LoadModel(str, (int)strlen(str)) : LoadModel(NULL, 0);
}

Model LoadModelFromObjFile(const char *filename) {
    int dataSize = 0;
    unsigned char *data = LoadFileData(filename, &dataSize);
    if (data == NULL || dataSize <= 0) {
        return LoadModel(NULL, 0);
    }

    Model model = LoadModel((const char *)data, dataSize);
    FormatModelName(filename, model.name, (int)sizeof(model.name));

    UnloadFileData(data);
    return model;
}

void FreeModel(Model *model) {
    arrfree(model->vertices);
    arrfree(model->textures);
    arrfree(model->normals);
    arrfree(model->faces);
}
