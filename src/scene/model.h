#if !defined(MODEL_HEADER)
#define MODEL_HEADER

#include "math/math.h"

// Reference numbers start at 1 according to spec
// Set value to 0 if no reference number provided for specific field
typedef struct {
    unsigned int v;
    unsigned int vt;
    unsigned int vn;
} FaceElement;


typedef union {
    struct { FaceElement a, b, c; };
    FaceElement elements[3];
} TriangleFace;

typedef struct Material {
    Vec3 ambientColor, emissiveColor, diffuseColor, specularColor;
    float shininess;
} Material;

typedef enum {
    SHADING_FLAT = 0,
    SHADING_GOURAUD = 1,
    SHADING_PHONG = 2,

    SHADING_MODE_COUNT,
} ShadingMode;

typedef struct Model {
    char name[64];

    // Model geometry data
    int vertexCount;
    Vec3 *vertices;

    int normalCount;
    Vec3 *normals;

    // Currently only supporting 2D textures
    // Later can be changed to a Vec3, and set the last coordinate's value to 0 by default
    int textureCount;
    Vec2 *textures;

    // Currently only supporting triangles, so each face has 3 vertices.
    // Each vertex has a vertex, normal and texture reference number.
    int faceCount;
    TriangleFace *faces;

    // Model transformation data
    Vec3 position;
    Vec3 rotation; // Euler angles
    Vec3 scale;
    Mat4 modelTransform; // Used when transforming vertecies

    bool hidden;
    bool showVertexNormals;
    bool showFaceNormals;
    bool showBoundingBox;
    Vec3 minBound, maxBound;
    ShadingMode shadingMode;

    // GPU handles (HW3)
    unsigned int gpuVertexBufferId;
    unsigned int gpuNormalBufferId;

    unsigned int gpuVertexArrayId;
    // Material data
    Material material;
} Model;


Material MakeDefaultMaterial(void);
void FormatModelName(const char *path, char *out, int outCap);
Model LoadModelFromStr(const char *str);
Model LoadModelFromObjFile(const char *filename);
Mat4 CalcModelTransform(Model *m);
Vec3 CalcFaceNormal(Vec3 a, Vec3 b, Vec3 c);
Vec3 CalcFaceCenter(Vec3 a, Vec3 b, Vec3 c);
bool GetFaceVertices(const Model *m, const TriangleFace *f, Vec3 *a, Vec3 *b, Vec3 *c);
void TransformFaceToWorld(const Model *m, Vec3 a, Vec3 b, Vec3 c, Vec3 *wA, Vec3 *wB, Vec3 *wC);
bool GetFaceWorldVertices(const Model *m, const TriangleFace *f, Vec3 *wA, Vec3 *wB, Vec3 *wC);

// Gets vertex normals for a face; defaults to the face normal if vertex normals aren't provided.
bool GetFaceNormals(const Model *m, const TriangleFace *f, Vec3 *nA, Vec3 *nB, Vec3 *nC);
void TransformFaceNormalsToWorld(const Model *m, Vec3 nA, Vec3 nB, Vec3 nC, Vec3 *wNA, Vec3 *wNB, Vec3 *wNC);
bool GetFaceWorldNormals(const Model *m, const TriangleFace *f, Vec3 *wNA, Vec3 *wNB, Vec3 *wNC);

bool GetFaceTextures(const Model *m, const TriangleFace *f, Vec2 *tA, Vec2 *tB, Vec2 *tC);
void FreeModel(Model *model);

#endif // MODEL_HEADER
