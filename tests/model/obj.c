#include "../test_common.h"
#include "scene/model.h"
#include <raylib.h>

static bool FaceElementEq(FaceElement a, FaceElement b) { return a.v == b.v && a.vt == b.vt && a.vn == b.vn; }

#define EXPECT_FACE_ELEM(name, actual, expected)                                                                       \
    do {                                                                                                               \
        g_tests_run++;                                                                                                 \
        FaceElement _a = (actual);                                                                                     \
        FaceElement _e = (expected);                                                                                   \
        if (!FaceElementEq(_a, _e)) {                                                                                  \
            g_tests_failed++;                                                                                          \
            printf(FAIL_TAG " %s (" ANSI_YELLOW "%s:%d" ANSI_RESET "): got " ANSI_RED                                  \
                            "(v=%u, vt=%u, vn=%u)" ANSI_RESET ", expected " ANSI_GREEN                                 \
                            "(v=%u, vt=%u, vn=%u)" ANSI_RESET "\n",                                                    \
                   name, __FILE__, __LINE__, _a.v, _a.vt, _a.vn, _e.v, _e.vt, _e.vn);                                  \
        } else {                                                                                                       \
            printf(PASS_TAG " %s\n", name);                                                                            \
        }                                                                                                              \
    } while (0)

static void TestTriangleFaceUnionLayout(void) {
    TriangleFace face = {
        .a = {1, 2, 3},
        .b = {4, 5, 6},
        .c = {7, 8, 9},
    };

    EXPECT_FACE_ELEM("TriangleFace.elements[0] == a", face.elements[0], ((FaceElement){1, 2, 3}));
    EXPECT_FACE_ELEM("TriangleFace.elements[1] == b", face.elements[1], ((FaceElement){4, 5, 6}));
    EXPECT_FACE_ELEM("TriangleFace.elements[2] == c", face.elements[2], ((FaceElement){7, 8, 9}));
}

static void TestModelDefaultFieldsAndBounds(void) {
    const char *obj = "# Vertex & bounds test\n"
                      "v 1.0 2.0 3.0\n"
                      "v -4.5 0.0 0.25\n"
                      "v -0.75 10 -2\n";

    Model m = LoadModelFromStr(obj);

    // Transform defaults
    EXPECT_VEC3("Default position == (0, 0, 0)", m.position, ((Vec3){0.0f, 0.0f, 0.0f}));
    EXPECT_VEC3("Default rotation == (0, 0, 0)", m.rotation, ((Vec3){0.0f, 0.0f, 0.0f}));
    EXPECT_VEC3("Default scale == (1, 1, 1)", m.scale, ((Vec3){1.0f, 1.0f, 1.0f}));

    // Display flag defaults
    EXPECT_TRUE("Default hidden == false", !m.hidden);
    EXPECT_TRUE("Default showBoundingBox == false", !m.showBoundingBox);
    EXPECT_TRUE("Default showVertexNormals == false", !m.showVertexNormals);
    EXPECT_TRUE("Default showFaceNormals == false", !m.showFaceNormals);

    // Bounding box in model frame
    EXPECT_VEC3("Computed minBound", m.minBound, ((Vec3){-4.5f, 0.0f, -2.0f}));
    EXPECT_VEC3("Computed maxBound", m.maxBound, ((Vec3){1.0f, 10.0f, 3.0f}));

    // Single-vertex bounding box edge case
    Model single = LoadModelFromStr("v 3.5 -1.25 7.0\n");
    EXPECT_VEC3("Single vertex minBound == vertex", single.minBound, ((Vec3){3.5f, -1.25f, 7.0f}));
    EXPECT_VEC3("Single vertex maxBound == vertex", single.maxBound, ((Vec3){3.5f, -1.25f, 7.0f}));
    FreeModel(&single);

    FreeModel(&m);
}

static void TestParseVertices(void) {
    const char *obj = "# Vertex parsing test\n"
                      "v 1.0 2.0 3.0\n"
                      "v -4.5 0.0 0.25\n"
                      "v -0.75 10 -2\n";

    Model m = LoadModelFromStr(obj);

    EXPECT_INT("Vertices count (vertexCount)", m.vertexCount, 3);
    EXPECT_INT("Vertices count (arrlen)", arrlen(m.vertices), 3);
    if (m.vertexCount == 3) {
        EXPECT_VEC3("Vertex 0 standard floats", m.vertices[0], ((Vec3){1.0f, 2.0f, 3.0f}));
        EXPECT_VEC3("Vertex 1 negative & zero", m.vertices[1], ((Vec3){-4.5f, 0.0f, 0.25f}));
        EXPECT_VEC3("Vertex 2 decimals & integers", m.vertices[2], ((Vec3){-0.75f, 10.0f, -2.0f}));
    }
    EXPECT_INT("No normals loaded (normalCount)", m.normalCount, 0);
    EXPECT_INT("No textures loaded (textureCount)", m.textureCount, 0);
    EXPECT_INT("No faces loaded (faceCount)", m.faceCount, 0);

    FreeModel(&m);
}

static void TestParseNormalsAndTextures(void) {
    const char *obj = "vn 0.0 1.0 0.0\n"
                      "vn -0.57735 0.57735 -0.57735\n"
                      "vt 0.25 0.75\n"
                      "vt 1.0 0.0\n";

    Model m = LoadModelFromStr(obj);

    EXPECT_INT("Normals count (normalCount)", m.normalCount, 2);
    EXPECT_INT("Normals count (arrlen)", arrlen(m.normals), 2);
    if (m.normalCount == 2) {
        EXPECT_VEC3("Normal 0", m.normals[0], ((Vec3){0.0f, 1.0f, 0.0f}));
        EXPECT_VEC3("Normal 1", m.normals[1], ((Vec3){-0.57735f, 0.57735f, -0.57735f}));
    }

    EXPECT_INT("Textures count (textureCount)", m.textureCount, 2);
    EXPECT_INT("Textures count (arrlen)", arrlen(m.textures), 2);
    if (m.textureCount == 2) {
        EXPECT_VEC2("Texture 0", m.textures[0], ((Vec2){0.25f, 0.75f}));
        EXPECT_VEC2("Texture 1", m.textures[1], ((Vec2){1.0f, 0.0f}));
    }

    FreeModel(&m);
}

static void TestFacesFullSpec(void) {
    // Spec: 'f v1/vt1/vn1 v2/vt2/vn2 v3/vt3/vn3'
    const char *obj = "v 0 0 0\n"
                      "v 1 0 0\n"
                      "v 0 1 0\n"
                      "vt 0 0\n"
                      "vt 1 1\n"
                      "vn 0 0 1\n"
                      "f 10/20/30 40/50/60 70/80/90\n";

    Model m = LoadModelFromStr(obj);

    EXPECT_INT("Faces count (v/vt/vn)", m.faceCount, 1);
    if (m.faceCount == 1) {
        EXPECT_FACE_ELEM("Face 0.a (10/20/30)", m.faces[0].a, ((FaceElement){10, 20, 30}));
        EXPECT_FACE_ELEM("Face 0.b (40/50/60)", m.faces[0].b, ((FaceElement){40, 50, 60}));
        EXPECT_FACE_ELEM("Face 0.c (70/80/90)", m.faces[0].c, ((FaceElement){70, 80, 90}));
    }

    FreeModel(&m);
}

static void TestFacesVertexNormalNoTextureSpec(void) {
    // Spec: 'f v1//vn1 v2//vn2 v3//vn3' -> vt must be 0, vn populated
    const char *obj = "v 0 0 0\n"
                      "v 1 0 0\n"
                      "v 0 1 0\n"
                      "vn 0 0 1\n"
                      "vn 0 1 0\n"
                      "f 1//2 2//1 3//2\n";

    Model m = LoadModelFromStr(obj);

    EXPECT_INT("Faces count (v//vn)", m.faceCount, 1);
    if (m.faceCount == 1) {
        EXPECT_FACE_ELEM("Face 0.a (v=1, vt=0, vn=2)", m.faces[0].a, ((FaceElement){1, 0, 2}));
        EXPECT_FACE_ELEM("Face 0.b (v=2, vt=0, vn=1)", m.faces[0].b, ((FaceElement){2, 0, 1}));
        EXPECT_FACE_ELEM("Face 0.c (v=3, vt=0, vn=2)", m.faces[0].c, ((FaceElement){3, 0, 2}));
    }

    FreeModel(&m);
}

static void TestFacesVertexTextureSpec(void) {
    // Spec: 'f v1/vt1 v2/vt2 v3/vt3' -> vn must default to 0
    const char *obj = "v 0 0 0\n"
                      "v 1 0 0\n"
                      "v 0 1 0\n"
                      "vt 0 0\n"
                      "vt 1 0\n"
                      "vt 0 1\n"
                      "f 1/3 2/1 3/2\n";

    Model m = LoadModelFromStr(obj);

    EXPECT_INT("Faces count (v/vt)", m.faceCount, 1);
    if (m.faceCount == 1) {
        EXPECT_FACE_ELEM("Face 0.a (v=1, vt=3, vn=0)", m.faces[0].a, ((FaceElement){1, 3, 0}));
        EXPECT_FACE_ELEM("Face 0.b (v=2, vt=1, vn=0)", m.faces[0].b, ((FaceElement){2, 1, 0}));
        EXPECT_FACE_ELEM("Face 0.c (v=3, vt=2, vn=0)", m.faces[0].c, ((FaceElement){3, 2, 0}));
    }

    FreeModel(&m);
}

static void TestObjEdgeCasesFormattingAndComments(void) {
    // Edge cases: leading tabs/spaces, CRLF (\r\n), comments, unknown directives, no trailing newline at EOF, file loading
    const char *obj = "# Header comment\r\n"
                      "\t  # Indented comment\r\n"
                      "\r\n"
                      "o TestObject\r\n"
                      "mtllib dummy.mtl\r\n"
                      "   v   1.5   -2.5   3.5  \r\n"
                      "\tv\t4.0\t5.0\t6.0\r\n"
                      "v 7.0 8.0 9.0\r\n"
                      "s off\r\n"
                      "usemtl Default\r\n"
                      "  f   1/2/3   2/3/1   3/1/2"; // Notice: no trailing '\n' at EOF

    const char *tmpPath = "/tmp/cg_unit_test_temp.obj";
    FILE *f = fopen(tmpPath, "wb");
    if (f) {
        fputs(obj, f);
        fclose(f);
    }
    Model m = LoadModelFromObjFile(tmpPath);
    remove(tmpPath);

    EXPECT_INT("Edge cases: vertexCount", m.vertexCount, 3);
    if (m.vertexCount == 3) {
        EXPECT_VEC3("Edge cases: whitespace-padded vertex", m.vertices[0], ((Vec3){1.5f, -2.5f, 3.5f}));
        EXPECT_VEC3("Edge cases: tab-separated vertex", m.vertices[1], ((Vec3){4.0f, 5.0f, 6.0f}));
        EXPECT_VEC3("Edge cases: third vertex", m.vertices[2], ((Vec3){7.0f, 8.0f, 9.0f}));
        EXPECT_VEC3("Edge cases: minBound", m.minBound, ((Vec3){1.5f, -2.5f, 3.5f}));
        EXPECT_VEC3("Edge cases: maxBound", m.maxBound, ((Vec3){7.0f, 8.0f, 9.0f}));
    }

    EXPECT_INT("Edge cases: faceCount without trailing newline", m.faceCount, 1);
    if (m.faceCount == 1) {
        EXPECT_FACE_ELEM("Edge cases: face.a", m.faces[0].a, ((FaceElement){1, 2, 3}));
        EXPECT_FACE_ELEM("Edge cases: face.b", m.faces[0].b, ((FaceElement){2, 3, 1}));
        EXPECT_FACE_ELEM("Edge cases: face.c", m.faces[0].c, ((FaceElement){3, 1, 2}));
    }

    FreeModel(&m);
}

static void TestFacesVertexOnlySpec(void) {
    // Spec: 'f v1 v2 v3' -> vt and vn must default to 0
    const char *obj = "v 0 0 0\n"
                      "v 1 0 0\n"
                      "v 0 1 0\n"
                      "v 0 0 1\n"
                      "f 1 2 3\n"
                      "f 2 4 3\n";

    Model m = LoadModelFromStr(obj);

    EXPECT_INT("Faces count (v only)", m.faceCount, 2);
    if (m.faceCount == 2) {
        EXPECT_FACE_ELEM("Face 0.a (1,0,0)", m.faces[0].a, ((FaceElement){1, 0, 0}));
        EXPECT_FACE_ELEM("Face 0.b (2,0,0)", m.faces[0].b, ((FaceElement){2, 0, 0}));
        EXPECT_FACE_ELEM("Face 0.c (3,0,0)", m.faces[0].c, ((FaceElement){3, 0, 0}));

        EXPECT_FACE_ELEM("Face 1.a (2,0,0)", m.faces[1].a, ((FaceElement){2, 0, 0}));
        EXPECT_FACE_ELEM("Face 1.b (4,0,0)", m.faces[1].b, ((FaceElement){4, 0, 0}));
        EXPECT_FACE_ELEM("Face 1.c (3,0,0)", m.faces[1].c, ((FaceElement){3, 0, 0}));
    }

    FreeModel(&m);
}

static void TestScientificNotationVertices(void) {
    const char *obj = "v 5.762756e-9 -0.1318365 3.146558\n"
                      "v -1.5E+2 2.5e-2 0.0\n"
                      "f 1 2 1\n";

    Model m = LoadModelFromStr(obj);
    EXPECT_INT("Scientific notation: vertexCount == 2", m.vertexCount, 2);
    EXPECT_VEC3("Scientific notation: v0 parsed accurately (e-9)", m.vertices[0],
                ((Vec3){5.762756e-9f, -0.1318365f, 3.146558f}));
    EXPECT_VEC3("Scientific notation: v1 parsed accurately (E+2, e-2)", m.vertices[1], ((Vec3){-150.0f, 0.025f, 0.0f}));
    FreeModel(&m);
}

static void TestQuadFaceTriangulation(void) {
    const char *obj = "v 0 0 0\n"
                      "v 1 0 0\n"
                      "v 1 1 0\n"
                      "v 0 1 0\n"
                      "f 1/1/1 2/2/2 3/3/3 4/4/4\n";

    Model m = LoadModelFromStr(obj);
    EXPECT_INT("Quad face: triangulated into 2 faces", m.faceCount, 2);
    if (m.faceCount == 2) {
        EXPECT_FACE_ELEM("Quad tri 0.a", m.faces[0].a, ((FaceElement){1, 1, 1}));
        EXPECT_FACE_ELEM("Quad tri 0.b", m.faces[0].b, ((FaceElement){2, 2, 2}));
        EXPECT_FACE_ELEM("Quad tri 0.c", m.faces[0].c, ((FaceElement){3, 3, 3}));
        EXPECT_FACE_ELEM("Quad tri 1.a", m.faces[1].a, ((FaceElement){1, 1, 1}));
        EXPECT_FACE_ELEM("Quad tri 1.b", m.faces[1].b, ((FaceElement){3, 3, 3}));
        EXPECT_FACE_ELEM("Quad tri 1.c", m.faces[1].c, ((FaceElement){4, 4, 4}));
    }
    FreeModel(&m);

    Model teapot = LoadModelFromObjFile("models/utah_teapot.obj");
    EXPECT_INT("Utah teapot: optimized triangulated mesh loads 3918 triangles", teapot.faceCount, 3918);
    FreeModel(&teapot);
}

static void TestCalcFaceNormal(void) {
    // 1. CCW triangle in XY plane -> +Z
    Vec3 nXY = CalcFaceNormal((Vec3){0, 0, 0}, (Vec3){1, 0, 0}, (Vec3){0, 1, 0});
    EXPECT_VEC3("CalcFaceNormal: XY plane CCW -> (0,0,1)", nXY, ((Vec3){0, 0, 1}));

    // 2. Reversed winding (CW) in XY plane -> -Z
    Vec3 nXYRev = CalcFaceNormal((Vec3){0, 0, 0}, (Vec3){0, 1, 0}, (Vec3){1, 0, 0});
    EXPECT_VEC3("CalcFaceNormal: XY plane CW -> (0,0,-1)", nXYRev, ((Vec3){0, 0, -1}));

    // 3. Translated and scaled triangle -> still unit length (0,0,1)
    Vec3 nScaled = CalcFaceNormal((Vec3){2, 3, 1}, (Vec3){6, 3, 1}, (Vec3){2, 7, 1});
    EXPECT_VEC3("CalcFaceNormal: translated/scaled triangle normalized -> (0,0,1)", nScaled, ((Vec3){0, 0, 1}));

    // 4. XZ plane triangle -> +Y
    Vec3 nXZ = CalcFaceNormal((Vec3){0, 0, 0}, (Vec3){0, 0, 1}, (Vec3){1, 0, 0});
    EXPECT_VEC3("CalcFaceNormal: XZ plane -> (0,1,0)", nXZ, ((Vec3){0, 1, 0}));

    // 5. Tilted 3D triangle -> (1,1,1) / sqrt(3)
    float invSqrt3 = 1.0f / sqrtf(3.0f);
    Vec3 nDiag = CalcFaceNormal((Vec3){1, 0, 0}, (Vec3){0, 1, 0}, (Vec3){0, 0, 1});
    EXPECT_VEC3("CalcFaceNormal: tilted 3D triangle -> (1,1,1)/sqrt(3)", nDiag, ((Vec3){invSqrt3, invSqrt3, invSqrt3}));
}

static void TestCalcFaceCenter(void) {
    Vec3 c1 = CalcFaceCenter((Vec3){0, 0, 0}, (Vec3){3, 0, 0}, (Vec3){0, 3, 0});
    EXPECT_VEC3("CalcFaceCenter: (0,0,0)-(3,0,0)-(0,3,0) -> (1,1,0)", c1, ((Vec3){1, 1, 0}));

    Vec3 c2 = CalcFaceCenter((Vec3){-3, 6, 0}, (Vec3){0, -3, 9}, (Vec3){6, 0, -3});
    EXPECT_VEC3("CalcFaceCenter: 3D mixed signs -> (1,1,2)", c2, ((Vec3){1, 1, 2}));

    Vec3 c3 = CalcFaceCenter((Vec3){-1, -1, 0}, (Vec3){1, -1, 0}, (Vec3){0, 2, 0});
    EXPECT_VEC3("CalcFaceCenter: symmetric around origin -> (0,0,0)", c3, ((Vec3){0, 0, 0}));
}

static void TestFaceLookupAndWorldTransformHelpers(void) {
    const char *obj = "v 1 0 0\n"
                      "v 0 1 0\n"
                      "v 0 0 1\n"
                      "vt 0.1 0.2\n"
                      "vt 0.3 0.4\n"
                      "vt 0.5 0.6\n"
                      "vn 1 0 0\n"
                      "vn 0 1 0\n"
                      "vn 0 0 1\n"
                      "f 1/1/1 2/2/2 3/3/3\n"
                      "f 1 2 3\n";

    Model m = LoadModelFromStr(obj);
    m.position = (Vec3){10.0f, 20.0f, 30.0f};
    m.rotation =
        (Vec3){0.0f, PI * 0.5f, 0.0f}; // +90 deg around Y: (1,0,0)->(0,0,-1), (0,1,0)->(0,1,0), (0,0,1)->(1,0,0)
    m.scale = (Vec3){1.0f, 1.0f, 1.0f};
    m.modelTransform = CalcModelTransform(&m);

    // 1. GetFaceVertices & GetFaceWorldVertices
    Vec3 a, b, c;
    EXPECT_TRUE("GetFaceVertices: valid face returns true", GetFaceVertices(&m, &m.faces[0], &a, &b, &c));
    EXPECT_VEC3("GetFaceVertices: a", a, ((Vec3){1, 0, 0}));
    EXPECT_VEC3("GetFaceVertices: b", b, ((Vec3){0, 1, 0}));
    EXPECT_VEC3("GetFaceVertices: c", c, ((Vec3){0, 0, 1}));

    TriangleFace badFace = {.a = {0, 0, 0}, .b = {1, 0, 0}, .c = {2, 0, 0}};
    EXPECT_TRUE("GetFaceVertices: zero index returns false", !GetFaceVertices(&m, &badFace, &a, &b, &c));

    Vec3 wA, wB, wC;
    EXPECT_TRUE("GetFaceWorldVertices: valid face returns true", GetFaceWorldVertices(&m, &m.faces[0], &wA, &wB, &wC));
    EXPECT_VEC3("GetFaceWorldVertices: rotated + translated a", wA, ((Vec3){10.0f, 20.0f, 29.0f}));
    EXPECT_VEC3("GetFaceWorldVertices: rotated + translated b", wB, ((Vec3){10.0f, 21.0f, 30.0f}));
    EXPECT_VEC3("GetFaceWorldVertices: rotated + translated c", wC, ((Vec3){11.0f, 20.0f, 30.0f}));

    // 2. GetFaceNormals & GetFaceWorldNormals (translation ignored, rotation applied to all 3 distinct normals)
    Vec3 nA, nB, nC;
    EXPECT_TRUE("GetFaceNormals: valid face returns true", GetFaceNormals(&m, &m.faces[0], &nA, &nB, &nC));
    EXPECT_VEC3("GetFaceNormals: nA", nA, ((Vec3){1, 0, 0}));
    EXPECT_VEC3("GetFaceNormals: nB", nB, ((Vec3){0, 1, 0}));
    EXPECT_VEC3("GetFaceNormals: nC", nC, ((Vec3){0, 0, 1}));

    // Face without vn falls back to local face normal
    Vec3 expectedFaceN = CalcFaceNormal(a, b, c);
    EXPECT_TRUE("GetFaceNormals: face without vn falls back to face normal",
                GetFaceNormals(&m, &m.faces[1], &nA, &nB, &nC));
    EXPECT_VEC3("GetFaceNormals: fallback nA == face normal", nA, expectedFaceN);
    EXPECT_VEC3("GetFaceNormals: fallback nB == face normal", nB, expectedFaceN);
    EXPECT_VEC3("GetFaceNormals: fallback nC == face normal", nC, expectedFaceN);
    EXPECT_TRUE("GetFaceNormals: invalid vertex face returns false", !GetFaceNormals(&m, &badFace, &nA, &nB, &nC));

    Vec3 wNA, wNB, wNC;
    EXPECT_TRUE("GetFaceWorldNormals: valid face returns true", GetFaceWorldNormals(&m, &m.faces[0], &wNA, &wNB, &wNC));
    EXPECT_VEC3("GetFaceWorldNormals: rotated nA (1,0,0) -> (0,0,-1)", wNA, ((Vec3){0.0f, 0.0f, -1.0f}));
    EXPECT_VEC3("GetFaceWorldNormals: rotated nB (0,1,0) -> (0,1,0)", wNB, ((Vec3){0.0f, 1.0f, 0.0f}));
    EXPECT_VEC3("GetFaceWorldNormals: rotated nC (0,0,1) -> (1,0,0)", wNC, ((Vec3){1.0f, 0.0f, 0.0f}));

    Vec3 expectedWorldFaceN = CalcFaceNormal(wA, wB, wC);
    EXPECT_TRUE("GetFaceWorldNormals: face without vn falls back to world face normal",
                GetFaceWorldNormals(&m, &m.faces[1], &wNA, &wNB, &wNC));
    EXPECT_VEC3("GetFaceWorldNormals: fallback wNA == world face normal", wNA, expectedWorldFaceN);

    // 3. Non-uniform scale on TransformFaceNormalsToWorld
    m.rotation = (Vec3){0.0f, 0.0f, 0.0f};
    m.scale = (Vec3){2.0f, 1.0f, 1.0f};
    Vec3 diag = V3Normalize((Vec3){1.0f, 1.0f, 0.0f});
    TransformFaceNormalsToWorld(&m, diag, (Vec3){0.0f, 1.0f, 0.0f}, (Vec3){0.0f, 0.0f, 1.0f}, &wNA, &wNB, &wNC);
    Vec3 expectedScaled = V3Normalize((Vec3){0.5f, 1.0f, 0.0f});
    EXPECT_VEC3("TransformFaceNormalsToWorld: non-uniform scale (2,1,1) tilts diag toward +Y", wNA, expectedScaled);
    EXPECT_VEC3("TransformFaceNormalsToWorld: nB stays (0,1,0)", wNB, ((Vec3){0.0f, 1.0f, 0.0f}));
    EXPECT_VEC3("TransformFaceNormalsToWorld: nC stays (0,0,1)", wNC, ((Vec3){0.0f, 0.0f, 1.0f}));

    // Zero scale component should stay finite (no NaN/Inf)
    m.scale = (Vec3){0.0f, 1.0f, 1.0f};
    TransformFaceNormalsToWorld(&m, (Vec3){1.0f, 0.0f, 0.0f}, (Vec3){0.0f, 1.0f, 0.0f}, (Vec3){0.0f, 0.0f, 1.0f}, &wNA,
                                &wNB, &wNC);
    EXPECT_TRUE("TransformFaceNormalsToWorld: zero scale produces finite normal",
                isfinite(wNA.x) && isfinite(wNA.y) && isfinite(wNA.z));

    // Negative scale (reflection across X) should flip the X normal component
    m.scale = (Vec3){-1.0f, 1.0f, 1.0f};
    TransformFaceNormalsToWorld(&m, V3Normalize((Vec3){1.0f, 1.0f, 0.0f}), (Vec3){0.0f, 1.0f, 0.0f},
                                (Vec3){0.0f, 0.0f, 1.0f}, &wNA, &wNB, &wNC);
    EXPECT_VEC3("TransformFaceNormalsToWorld: negative X scale mirrors diag normal", wNA,
                V3Normalize((Vec3){-1.0f, 1.0f, 0.0f}));
    EXPECT_VEC3("TransformFaceNormalsToWorld: negative X scale keeps Y normal", wNB, ((Vec3){0.0f, 1.0f, 0.0f}));

    // 4. GetFaceTextures
    Vec2 tA, tB, tC;
    EXPECT_TRUE("GetFaceTextures: valid face returns true", GetFaceTextures(&m, &m.faces[0], &tA, &tB, &tC));
    EXPECT_VEC2("GetFaceTextures: tA", tA, ((Vec2){0.1f, 0.2f}));
    EXPECT_VEC2("GetFaceTextures: tB", tB, ((Vec2){0.3f, 0.4f}));
    EXPECT_VEC2("GetFaceTextures: tC", tC, ((Vec2){0.5f, 0.6f}));
    EXPECT_TRUE("GetFaceTextures: face without vt returns false", !GetFaceTextures(&m, &m.faces[1], &tA, &tB, &tC));

    FreeModel(&m);
}

static void TestModelScaleTransform(void) {
    Model m = {};
    m.position = (Vec3){0.0f, 0.0f, 0.0f};
    m.rotation = (Vec3){0.0f, 0.0f, 0.0f};

    // 1. Uniform scale (2, 2, 2)
    m.scale = (Vec3){2.0f, 2.0f, 2.0f};
    m.modelTransform = CalcModelTransform(&m);
    EXPECT_VEC3("Model scale: uniform (2,2,2) on (1,2,3)", M4MulV3(m.modelTransform, (Vec3){1, 2, 3}),
                ((Vec3){2, 4, 6}));

    // 2. Non-uniform scale (2, 3, 4)
    m.scale = (Vec3){2.0f, 3.0f, 4.0f};
    m.modelTransform = CalcModelTransform(&m);
    EXPECT_VEC3("Model scale: non-uniform (2,3,4) on (1,1,1)", M4MulV3(m.modelTransform, (Vec3){1, 1, 1}),
                ((Vec3){2, 3, 4}));

    // 3. Combined T * R * S: scale (2,1,1), rotate +90 deg Y, translate (5,0,0) on (1,0,0) -> (5, 0, -2)
    m.scale = (Vec3){2.0f, 1.0f, 1.0f};
    m.rotation = (Vec3){0.0f, PI * 0.5f, 0.0f};
    m.position = (Vec3){5.0f, 0.0f, 0.0f};
    m.modelTransform = CalcModelTransform(&m);
    EXPECT_VEC3("Model scale: T*R*S order on (1,0,0) -> (5,0,-2)", M4MulV3(m.modelTransform, (Vec3){1, 0, 0}),
                ((Vec3){5.0f, 0.0f, -2.0f}));
}

static void TestObjBoundsAndNegativeIndices(void) {
    // 1. Trailing whitespace, bare 'v', and truncated 'f 1/' at EOF (no trailing newline)
    Model eof1 = LoadModelFromStr("v 0 0 0\n   ");
    EXPECT_INT("EOF trailing whitespace: vertexCount == 1", eof1.vertexCount, 1);
    FreeModel(&eof1);

    Model eof2 = LoadModelFromStr("v");
    EXPECT_INT("EOF bare 'v': vertexCount == 0", eof2.vertexCount, 0);
    EXPECT_VEC3("Empty model minBound == (0,0,0)", eof2.minBound, ((Vec3){0.0f, 0.0f, 0.0f}));
    EXPECT_VEC3("Empty model maxBound == (0,0,0)", eof2.maxBound, ((Vec3){0.0f, 0.0f, 0.0f}));
    FreeModel(&eof2);

    Model eof3 = LoadModelFromStr("v 0 0 0\nv 1 0 0\nv 0 1 0\nf 1/ 2/ 3/");
    EXPECT_INT("EOF truncated face 'f 1/ 2/ 3/': faceCount == 1", eof3.faceCount, 1);
    FreeModel(&eof3);

    // 2. Tokens starting with vn/vt without whitespace must not parse as normals/textures
    Model bogus = LoadModelFromStr("vnx 1 2 3\nvt2 0.5 0.5\n");
    EXPECT_INT("Bogus 'vnx' ignored: normalCount == 0", bogus.normalCount, 0);
    EXPECT_INT("Bogus 'vt2' ignored: textureCount == 0", bogus.textureCount, 0);
    FreeModel(&bogus);

    // 3. Negative relative OBJ indices (-3, -2, -1 resolve to 1, 2, 3)
    const char *negObj = "v 0 0 0\n"
                         "v 1 0 0\n"
                         "v 0 1 0\n"
                         "vt 0.1 0.2\n"
                         "vt 0.3 0.4\n"
                         "vt 0.5 0.6\n"
                         "vn 0 0 1\n"
                         "f -3/-3/-1 -2/-2/-1 -1/-1/-1\n";
    Model neg = LoadModelFromStr(negObj);
    EXPECT_INT("Negative OBJ indices: faceCount == 1", neg.faceCount, 1);
    if (neg.faceCount == 1) {
        EXPECT_FACE_ELEM("Negative OBJ indices: face.a == (1,1,1)", neg.faces[0].a, ((FaceElement){1, 1, 1}));
        EXPECT_FACE_ELEM("Negative OBJ indices: face.b == (2,2,1)", neg.faces[0].b, ((FaceElement){2, 2, 1}));
        EXPECT_FACE_ELEM("Negative OBJ indices: face.c == (3,3,1)", neg.faces[0].c, ((FaceElement){3, 3, 1}));
    }

    // 4. Out-of-bounds negative index manually placed in TriangleFace is rejected safely
    TriangleFace badFace = {
        .a = {(unsigned int)-1, (unsigned int)-1, (unsigned int)-1}, .b = {1, 1, 1}, .c = {2, 2, 1}};
    Vec3 va, vb, vc;
    Vec2 ta, tb, tc;
    EXPECT_TRUE("GetFaceVertices rejects negative index", !GetFaceVertices(&neg, &badFace, &va, &vb, &vc));
    EXPECT_TRUE("GetFaceTextures rejects negative index", !GetFaceTextures(&neg, &badFace, &ta, &tb, &tc));
    FreeModel(&neg);

    // 5. Missing file returns empty valid model cleanly
    Model missing = LoadModelFromObjFile("models/__nonexistent_file__.obj");
    EXPECT_INT("Missing OBJ file: vertexCount == 0", missing.vertexCount, 0);
    EXPECT_INT("Missing OBJ file: faceCount == 0", missing.faceCount, 0);
    FreeModel(&missing);
}

int main(void) {
    SetTraceLogLevel(LOG_ERROR); // Silence expected OBJ loader warnings during edge-case tests
    PrintSuiteHeader("Running Model & OBJ Loader Unit Tests");

    TestTriangleFaceUnionLayout();
    TestModelDefaultFieldsAndBounds();
    TestParseVertices();
    TestParseNormalsAndTextures();
    TestFacesFullSpec();
    TestFacesVertexNormalNoTextureSpec();
    TestFacesVertexTextureSpec();
    TestObjEdgeCasesFormattingAndComments();
    TestFacesVertexOnlySpec();
    TestScientificNotationVertices();
    TestQuadFaceTriangulation();
    TestCalcFaceNormal();
    TestCalcFaceCenter();
    TestFaceLookupAndWorldTransformHelpers();
    TestModelScaleTransform();
    TestObjBoundsAndNegativeIndices();

    return TestSummary();
}
