#include "../test_common.h"
#include "scene/primitives.h"
#include <raylib.h>

static void ValidateModelDefaultsAndBounds(const char *prefix, Model m, Vec3 expectedMin, Vec3 expectedMax) {
    char label[128];

    snprintf(label, sizeof(label), "%s: default position == (0,0,0)", prefix);
    EXPECT_VEC3(label, m.position, ((Vec3){0.0f, 0.0f, 0.0f}));

    snprintf(label, sizeof(label), "%s: default rotation == (0,0,0)", prefix);
    EXPECT_VEC3(label, m.rotation, ((Vec3){0.0f, 0.0f, 0.0f}));

    snprintf(label, sizeof(label), "%s: default scale == (1,1,1)", prefix);
    EXPECT_VEC3(label, m.scale, ((Vec3){1.0f, 1.0f, 1.0f}));

    snprintf(label, sizeof(label), "%s: default flags all false", prefix);
    EXPECT_TRUE(label, !m.hidden && !m.showBoundingBox && !m.showVertexNormals && !m.showFaceNormals);

    snprintf(label, sizeof(label), "%s: minBound == (-1,-1,-1)", prefix);
    EXPECT_VEC3(label, m.minBound, expectedMin);

    snprintf(label, sizeof(label), "%s: maxBound == (1,1,1)", prefix);
    EXPECT_VEC3(label, m.maxBound, expectedMax);
}

static void ValidateFaceIndicesAndNonDegenerate(const char *prefix, Model m) {
    bool allValidV = true;
    bool allValidVt = true;
    bool allValidVn = true;
    bool allNonDegenerate = true;

    for (int i = 0; i < m.faceCount; ++i) {
        TriangleFace f = m.faces[i];
        for (int k = 0; k < 3; ++k) {
            FaceElement e = f.elements[k];
            if (e.v < 1 || (int)e.v > m.vertexCount) {
                allValidV = false;
            }
            if (m.textureCount > 0) {
                if (e.vt < 1 || (int)e.vt > m.textureCount) {
                    allValidVt = false;
                }
            } else if (e.vt != 0) {
                allValidVt = false;
            }
            if (e.vn < 1 || (int)e.vn > m.normalCount) {
                allValidVn = false;
            }
        }
        if (f.a.v == f.b.v || f.b.v == f.c.v || f.a.v == f.c.v) {
            allNonDegenerate = false;
        }
    }

    char label[128];
    snprintf(label, sizeof(label), "%s: all face vertex indices in [1, %d]", prefix, m.vertexCount);
    EXPECT_TRUE(label, allValidV);

    if (m.textureCount > 0) {
        snprintf(label, sizeof(label), "%s: all face texture indices in [1, %d]", prefix, m.textureCount);
    } else {
        snprintf(label, sizeof(label), "%s: all face texture indices == 0 (no UVs)", prefix);
    }
    EXPECT_TRUE(label, allValidVt);

    snprintf(label, sizeof(label), "%s: all face normal indices in [1, %d]", prefix, m.normalCount);
    EXPECT_TRUE(label, allValidVn);

    snprintf(label, sizeof(label), "%s: all triangles have 3 distinct vertices", prefix);
    EXPECT_TRUE(label, allNonDegenerate);
}

static void TestPrimitiveCube(void) {
    Model cube = MakePrimativeCube();

    EXPECT_INT("Cube: vertexCount == 8", cube.vertexCount, 8);
    EXPECT_INT("Cube: arrlen(vertices) == 8", arrlen(cube.vertices), 8);
    EXPECT_INT("Cube: normalCount == 8", cube.normalCount, 8);
    EXPECT_INT("Cube: arrlen(normals) == 8", arrlen(cube.normals), 8);
    EXPECT_INT("Cube: textureCount == 14", cube.textureCount, 14);
    EXPECT_INT("Cube: faceCount == 12 (triangulated)", cube.faceCount, 12);
    EXPECT_INT("Cube: arrlen(faces) == 12", arrlen(cube.faces), 12);

    ValidateModelDefaultsAndBounds("Cube", cube, ((Vec3){-1.0f, -1.0f, -1.0f}), ((Vec3){1.0f, 1.0f, 1.0f}));

    bool cornersAtOne = (cube.vertexCount == 8);
    for (int i = 0; i < cube.vertexCount; ++i) {
        Vec3 v = cube.vertices[i];
        if (!FloatNear(fabsf(v.x), 1.0f) || !FloatNear(fabsf(v.y), 1.0f) || !FloatNear(fabsf(v.z), 1.0f)) {
            cornersAtOne = false;
        }
    }
    EXPECT_TRUE("Cube: all 8 vertices at (+/-1, +/-1, +/-1)", cornersAtOne);

    bool normalsUnit = (cube.normalCount == 8);
    for (int i = 0; i < cube.normalCount; ++i) {
        if (fabsf(V3Length(cube.normals[i]) - 1.0f) > 1e-3f) {
            normalsUnit = false;
        }
    }
    EXPECT_TRUE("Cube: all 8 normals are unit length", normalsUnit);

    if (cube.faceCount == 12) {
        ValidateFaceIndicesAndNonDegenerate("Cube", cube);
    }

    FreeModel(&cube);
}

static void TestPrimitiveSphere(void) {
    Model sphere = MakePrimativeSphere();

    EXPECT_INT("Sphere: vertexCount == 266", sphere.vertexCount, 266);
    EXPECT_INT("Sphere: arrlen(vertices) == 266", arrlen(sphere.vertices), 266);
    EXPECT_INT("Sphere: normalCount == 266", sphere.normalCount, 266);
    EXPECT_INT("Sphere: textureCount == 323", sphere.textureCount, 323);
    EXPECT_INT("Sphere: faceCount == 528 (triangulated)", sphere.faceCount, 528);
    EXPECT_INT("Sphere: arrlen(faces) == 528", arrlen(sphere.faces), 528);

    ValidateModelDefaultsAndBounds("Sphere", sphere, ((Vec3){-1.0f, -1.0f, -1.0f}), ((Vec3){1.0f, 1.0f, 1.0f}));

    bool onUnitSphere = (sphere.vertexCount == 266);
    for (int i = 0; i < sphere.vertexCount; ++i) {
        float r = V3Length(sphere.vertices[i]);
        if (fabsf(r - 1.0f) > 1e-3f) {
            onUnitSphere = false;
        }
    }
    EXPECT_TRUE("Sphere: all vertices lie on unit sphere (|v| == 1)", onUnitSphere);

    bool normalsUnit = (sphere.normalCount == 266);
    for (int i = 0; i < sphere.normalCount; ++i) {
        if (fabsf(V3Length(sphere.normals[i]) - 1.0f) > 1e-3f) {
            normalsUnit = false;
        }
    }
    EXPECT_TRUE("Sphere: all normals are unit length", normalsUnit);

    if (sphere.faceCount == 528) {
        ValidateFaceIndicesAndNonDegenerate("Sphere", sphere);
    }

    FreeModel(&sphere);
}

int main(void) {
    SetTraceLogLevel(LOG_ERROR);
    PrintSuiteHeader("Running Primitives Unit Tests");

    TestPrimitiveCube();
    TestPrimitiveSphere();

    return TestSummary();
}
