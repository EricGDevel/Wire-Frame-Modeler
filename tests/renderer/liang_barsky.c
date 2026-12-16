#include "../test_common.h"

#include <math.h>
#include "../../renderer.h"
#include "../../wireframe.h"

static bool IsClippedPointInNDCBounds(Vec4 v) {
    if (!(v.w > EPSILON)) {
        return false;
    }
    Vec3 ndc = ClipToNDC(v);
    float tol = 1.0f + TEST_TOLERANCE;
    return isfinite(ndc.x) && isfinite(ndc.y) && isfinite(ndc.z) &&
           ndc.x >= -tol && ndc.x <= tol &&
           ndc.y >= -tol && ndc.y <= tol &&
           ndc.z >= -tol && ndc.z <= tol;
}

static void TestInsideAndBoundaryCases(void) {
    Vec4 out[2];

    // Strictly inside with w = 1 and w = 3
    Vec4 a1 = {0.25f, -0.5f, 0.75f, 1.0f};
    Vec4 b1 = {-0.75f, 0.25f, -0.5f, 1.0f};
    EXPECT_TRUE("Inside (w=1): accepted", liangBarskyClipper(a1, b1, out));
    EXPECT_VEC4("Inside (w=1): start unchanged", out[0], a1);
    EXPECT_VEC4("Inside (w=1): end unchanged", out[1], b1);

    Vec4 a3 = {1.5f, -2.0f, 0.5f, 3.0f};
    Vec4 b3 = {-2.5f, 1.0f, -2.0f, 3.0f};
    EXPECT_TRUE("Inside (w=3): accepted", liangBarskyClipper(a3, b3, out));
    EXPECT_VEC4("Inside (w=3): start unchanged", out[0], a3);
    EXPECT_VEC4("Inside (w=3): end unchanged", out[1], b3);

    // Segments lying directly on each of the 6 boundary planes
    struct {
        const char *name;
        Vec4 a;
        Vec4 b;
    } boundaryCases[] = {
        {"On left plane (x = -w)",   {-2.0f, -1.0f,  0.5f, 2.0f}, {-2.0f,  1.0f, -0.5f, 2.0f}},
        {"On right plane (x = +w)",  { 2.0f, -1.0f,  0.5f, 2.0f}, { 2.0f,  1.0f, -0.5f, 2.0f}},
        {"On bottom plane (y = -w)", {-1.0f, -2.0f,  0.5f, 2.0f}, { 1.0f, -2.0f, -0.5f, 2.0f}},
        {"On top plane (y = +w)",    {-1.0f,  2.0f,  0.5f, 2.0f}, { 1.0f,  2.0f, -0.5f, 2.0f}},
        {"On near plane (z = -w)",   {-1.0f,  0.5f, -2.0f, 2.0f}, { 1.0f, -0.5f, -2.0f, 2.0f}},
        {"On far plane (z = +w)",    {-1.0f,  0.5f,  2.0f, 2.0f}, { 1.0f, -0.5f,  2.0f, 2.0f}},
    };
    for (size_t i = 0; i < sizeof(boundaryCases) / sizeof(boundaryCases[0]); ++i) {
        EXPECT_TRUE(boundaryCases[i].name, liangBarskyClipper(boundaryCases[i].a, boundaryCases[i].b, out));
        EXPECT_VEC4("Boundary segment preserves start", out[0], boundaryCases[i].a);
        EXPECT_VEC4("Boundary segment preserves end", out[1], boundaryCases[i].b);
    }

    // Grazing a single corner/edge at u = 0.5
    Vec4 gA = {0.0f, 2.0f, 0.0f, 1.0f};
    Vec4 gB = {2.0f, 0.0f, 0.0f, 1.0f};
    EXPECT_TRUE("Corner-grazing segment accepted", liangBarskyClipper(gA, gB, out));
    EXPECT_VEC4("Corner-grazing clipped start == (1,1,0,1)", out[0], ((Vec4){1.0f, 1.0f, 0.0f, 1.0f}));
    EXPECT_VEC4("Corner-grazing clipped end == (1,1,0,1)", out[1], ((Vec4){1.0f, 1.0f, 0.0f, 1.0f}));
}

static void TestAllSixFrustumPlanesIndividually(void) {
    struct {
        const char *name;
        Vec4 inPt;
        Vec4 outPt;
        Vec4 expectedClipped;
    } planeCases[] = {
        {"Left plane (x = -w)",   {0.0f, 0.0f, 0.0f, 2.0f}, {-4.0f,  0.0f,  0.0f, 2.0f}, {-2.0f,  0.0f,  0.0f, 2.0f}},
        {"Right plane (x = +w)",  {0.0f, 0.0f, 0.0f, 2.0f}, { 4.0f,  0.0f,  0.0f, 2.0f}, { 2.0f,  0.0f,  0.0f, 2.0f}},
        {"Bottom plane (y = -w)", {0.0f, 0.0f, 0.0f, 2.0f}, { 0.0f, -4.0f,  0.0f, 2.0f}, { 0.0f, -2.0f,  0.0f, 2.0f}},
        {"Top plane (y = +w)",    {0.0f, 0.0f, 0.0f, 2.0f}, { 0.0f,  4.0f,  0.0f, 2.0f}, { 0.0f,  2.0f,  0.0f, 2.0f}},
        {"Near plane (z = -w)",   {0.0f, 0.0f, 0.0f, 2.0f}, { 0.0f,  0.0f, -4.0f, 2.0f}, { 0.0f,  0.0f, -2.0f, 2.0f}},
        {"Far plane (z = +w)",    {0.0f, 0.0f, 0.0f, 2.0f}, { 0.0f,  0.0f,  4.0f, 2.0f}, { 0.0f,  0.0f,  2.0f, 2.0f}},
    };

    Vec4 out[2];
    for (size_t i = 0; i < sizeof(planeCases) / sizeof(planeCases[0]); ++i) {
        // Inside -> Outside
        EXPECT_TRUE(planeCases[i].name, liangBarskyClipper(planeCases[i].inPt, planeCases[i].outPt, out));
        EXPECT_VEC4("In->Out preserves start", out[0], planeCases[i].inPt);
        EXPECT_VEC4("In->Out clips end to plane", out[1], planeCases[i].expectedClipped);

        // Outside -> Inside
        EXPECT_TRUE(planeCases[i].name, liangBarskyClipper(planeCases[i].outPt, planeCases[i].inPt, out));
        EXPECT_VEC4("Out->In clips start to plane", out[0], planeCases[i].expectedClipped);
        EXPECT_VEC4("Out->In preserves end", out[1], planeCases[i].inPt);
    }
}

static void TestBothEndpointsOutsidePassThroughAndMiss(void) {
    Vec4 out[2];

    // Axis-aligned pass-through
    EXPECT_TRUE("Axis-aligned pass-through accepted",
                liangBarskyClipper((Vec4){-3.0f, 0.0f, 0.0f, 1.0f}, (Vec4){3.0f, 0.0f, 0.0f, 1.0f}, out));
    EXPECT_VEC4("Axis-aligned pass-through start", out[0], ((Vec4){-1.0f, 0.0f, 0.0f, 1.0f}));
    EXPECT_VEC4("Axis-aligned pass-through end", out[1], ((Vec4){1.0f, 0.0f, 0.0f, 1.0f}));

    // Multi-plane diagonal pass-through: enters left (x=-w) at u=0.5, exits top (y=+w) at u=0.75
    EXPECT_TRUE("Diagonal pass-through (left -> top) accepted",
                liangBarskyClipper((Vec4){-2.0f, -0.5f, 0.0f, 1.0f}, (Vec4){0.0f, 1.5f, 0.0f, 1.0f}, out));
    EXPECT_VEC4("Diagonal pass-through start on left plane", out[0], ((Vec4){-1.0f, 0.5f, 0.0f, 1.0f}));
    EXPECT_VEC4("Diagonal pass-through end on top plane", out[1], ((Vec4){-0.5f, 1.0f, 0.0f, 1.0f}));

    // 3D diagonal pass-through: enters near (z=-w) at u=1/3, exits right (x=+w) at u=0.5
    EXPECT_TRUE("3D diagonal pass-through (near -> right) accepted",
                liangBarskyClipper((Vec4){-0.5f, 0.0f, -2.0f, 1.0f}, (Vec4){2.5f, 0.0f, 1.0f, 1.0f}, out));
    EXPECT_VEC4("3D diagonal pass-through start on near plane", out[0], ((Vec4){0.5f, 0.0f, -1.0f, 1.0f}));
    EXPECT_VEC4("3D diagonal pass-through end on right plane", out[1], ((Vec4){1.0f, 0.0f, -0.5f, 1.0f}));

    // Diagonal miss (each endpoint inside along one axis, but u1 > u2)
    EXPECT_TRUE("Diagonal miss outside corner rejected",
                !liangBarskyClipper((Vec4){-2.0f, 0.0f, 0.0f, 1.0f}, (Vec4){0.0f, 2.5f, 0.0f, 1.0f}, out));

    // Completely outside each single plane
    EXPECT_TRUE("Outside left rejected",
                !liangBarskyClipper((Vec4){-3.0f, 0.0f, 0.0f, 1.0f}, (Vec4){-1.5f, 0.5f, 0.0f, 1.0f}, out));
    EXPECT_TRUE("Outside far rejected",
                !liangBarskyClipper((Vec4){0.0f, 0.0f, 1.5f, 1.0f}, (Vec4){0.5f, 0.5f, 3.0f, 1.0f}, out));
}

static void TestParallelAndDegenerateSegments(void) {
    Vec4 out[2];

    // Parallel to x = w, lying on x = w
    EXPECT_TRUE("Parallel on boundary x = w accepted and clipped in y",
                liangBarskyClipper((Vec4){1.0f, -2.0f, 0.0f, 1.0f}, (Vec4){1.0f, 2.0f, 0.0f, 1.0f}, out));
    EXPECT_VEC4("Parallel on boundary start", out[0], ((Vec4){1.0f, -1.0f, 0.0f, 1.0f}));
    EXPECT_VEC4("Parallel on boundary end", out[1], ((Vec4){1.0f, 1.0f, 0.0f, 1.0f}));

    // Parallel to x = w, outside at x = 1.5
    EXPECT_TRUE("Parallel outside x > w rejected",
                !liangBarskyClipper((Vec4){1.5f, -1.0f, 0.0f, 1.0f}, (Vec4){1.5f, 1.0f, 0.0f, 1.0f}, out));

    // 4D parallel ray (delta.x == delta.w) inside vs outside
    EXPECT_TRUE("4D parallel ray inside accepted",
                liangBarskyClipper((Vec4){0.0f, 0.0f, 0.0f, 1.0f}, (Vec4){1.0f, 0.0f, 0.0f, 2.0f}, out));
    EXPECT_VEC4("4D parallel ray inside preserves start", out[0], ((Vec4){0.0f, 0.0f, 0.0f, 1.0f}));
    EXPECT_VEC4("4D parallel ray inside preserves end", out[1], ((Vec4){1.0f, 0.0f, 0.0f, 2.0f}));

    EXPECT_TRUE("4D parallel ray outside rejected",
                !liangBarskyClipper((Vec4){2.0f, 0.0f, 0.0f, 1.0f}, (Vec4){3.0f, 0.0f, 0.0f, 2.0f}, out));

    // Zero-length degenerate segments
    Vec4 ptIn = {0.5f, 0.5f, 0.5f, 2.0f};
    EXPECT_TRUE("Zero-length inside point accepted", liangBarskyClipper(ptIn, ptIn, out));
    EXPECT_VEC4("Zero-length inside start", out[0], ptIn);
    EXPECT_VEC4("Zero-length inside end", out[1], ptIn);

    Vec4 ptCorner = {1.0f, 1.0f, 1.0f, 1.0f};
    EXPECT_TRUE("Zero-length corner point accepted", liangBarskyClipper(ptCorner, ptCorner, out));

    Vec4 ptOut = {2.0f, 0.0f, 0.0f, 1.0f};
    EXPECT_TRUE("Zero-length outside point rejected", !liangBarskyClipper(ptOut, ptOut, out));

    Vec4 origin4 = {0.0f, 0.0f, 0.0f, 0.0f};
    EXPECT_TRUE("Zero-length origin (w == 0) rejected", !liangBarskyClipper(origin4, origin4, out));
}

static void TestHomogeneousWAndBehindCamera(void) {
    Vec4 out[2];

    // Varying positive w: a=(0,0,0,1) to b=(6,0,0,4) -> x(u) = w(u) at u = 1/3 -> (2,0,0,2)
    EXPECT_TRUE("Varying w segment clipped at x = w in 4D",
                liangBarskyClipper((Vec4){0.0f, 0.0f, 0.0f, 1.0f}, (Vec4){6.0f, 0.0f, 0.0f, 4.0f}, out));
    EXPECT_VEC4("Varying w start unchanged", out[0], ((Vec4){0.0f, 0.0f, 0.0f, 1.0f}));
    EXPECT_VEC4("Varying w end == (2, 0, 0, 2)", out[1], ((Vec4){2.0f, 0.0f, 0.0f, 2.0f}));

    // Both endpoints behind camera (w < 0), even though x/w and y/w look inside [-1, 1]
    EXPECT_TRUE("Both endpoints behind camera (w < 0) rejected",
                !liangBarskyClipper((Vec4){-0.2f, 0.2f, 0.0f, -1.0f}, (Vec4){0.2f, -0.2f, 0.0f, -1.0f}, out));

    // Straddling w = 0 from behind camera to inside frustum
    Vec4 behind = {-0.5f, 0.0f, -2.0f, -1.0f};
    Vec4 front = {0.5f, 0.0f, 0.0f, 2.0f};
    EXPECT_TRUE("Straddling w <= 0 accepted after clipping", liangBarskyClipper(behind, front, out));
    EXPECT_TRUE("Straddling w <= 0 clipped endpoints both in NDC bounds",
                IsClippedPointInNDCBounds(out[0]) && IsClippedPointInNDCBounds(out[1]));
    EXPECT_FLOAT("Straddling w <= 0 clips start to near plane (z/w == -1)", out[0].z / out[0].w, -1.0f);

    // Passing directly through (0, 0, 0, 0) yields w == 0 at u1 = 0.5 -> rejected safely
    EXPECT_TRUE("Segment crossing (0,0,0,0) rejected safely without NaN/Inf",
                !liangBarskyClipper((Vec4){0.0f, 0.0f, 0.0f, -1.0f}, (Vec4){0.0f, 0.0f, 0.0f, 1.0f}, out));
}

static void TestSymmetryAndReversibility(void) {
    struct {
        const char *name;
        Vec4 a;
        Vec4 b;
    } cases[] = {
        {"Inside",            { 0.2f, -0.3f,  0.4f,  1.5f}, {-0.4f,  0.5f, -0.2f, 2.0f}},
        {"Clipped right",     { 0.0f,  0.5f,  0.0f,  2.0f}, { 5.0f,  0.5f,  0.0f, 2.0f}},
        {"Diagonal clip",     {-2.0f, -0.5f,  0.0f,  1.0f}, { 0.0f,  1.5f,  0.0f, 1.0f}},
        {"Varying w clip",    { 0.0f,  0.0f,  0.0f,  1.0f}, { 6.0f,  0.0f,  0.0f, 4.0f}},
        {"Straddling w < 0",  {-0.5f,  0.2f, -2.0f, -1.0f}, { 0.5f, -0.1f,  0.0f, 2.0f}},
        {"Outside miss",      {-2.0f,  0.0f,  0.0f,  1.0f}, { 0.0f,  2.5f,  0.0f, 1.0f}},
        {"Both behind cam",   {-0.2f,  0.2f,  0.0f, -1.0f}, { 0.2f, -0.2f,  0.0f, -1.0f}},
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        Vec4 ab[2] = {0};
        Vec4 ba[2] = {0};
        bool okAB = liangBarskyClipper(cases[i].a, cases[i].b, ab);
        bool okBA = liangBarskyClipper(cases[i].b, cases[i].a, ba);
        EXPECT_INT(cases[i].name, okAB, okBA);
        if (okAB && okBA) {
            EXPECT_VEC4("Symmetry: ab[0] == ba[1]", ab[0], ba[1]);
            EXPECT_VEC4("Symmetry: ab[1] == ba[0]", ab[1], ba[0]);
        }
    }
}

static void TestPerspectivePipelineEndToEnd(void) {
    Mat4 view = M4LookAt((Vec3){0.0f, 0.0f, 3.0f}, (Vec3){0.0f, 0.0f, 0.0f}, (Vec3){0.0f, 1.0f, 0.0f});
    Mat4 proj = M4Perspective(PI_F / 2.0f, 1.0f, 1.0f, 10.0f);
    Mat4 viewProj = M4MulM4(proj, view);

    Vec4 out[2];

    // 1. Crosses zNear (z_world = 2) and behind camera (z_world = 5)
    Vec4 pNearA = M4MulV4(viewProj, V3toV4((Vec3){0.0f, 0.0f, 0.0f}));
    Vec4 pNearB = M4MulV4(viewProj, V3toV4((Vec3){0.0f, 0.0f, 5.0f}));
    EXPECT_TRUE("Perspective near-plane crossing accepted", liangBarskyClipper(pNearA, pNearB, out));
    EXPECT_TRUE("Perspective near-plane clipped endpoints in NDC",
                IsClippedPointInNDCBounds(out[0]) && IsClippedPointInNDCBounds(out[1]));
    EXPECT_FLOAT("Perspective near-plane clipped end at ndc.z == -1", ClipToNDC(out[1]).z, -1.0f);

    // 2. Crosses zFar (z_world = -7)
    Vec4 pFarA = M4MulV4(viewProj, V3toV4((Vec3){0.0f, 0.0f, 0.0f}));
    Vec4 pFarB = M4MulV4(viewProj, V3toV4((Vec3){0.0f, 0.0f, -12.0f}));
    EXPECT_TRUE("Perspective far-plane crossing accepted", liangBarskyClipper(pFarA, pFarB, out));
    EXPECT_TRUE("Perspective far-plane clipped endpoints in NDC",
                IsClippedPointInNDCBounds(out[0]) && IsClippedPointInNDCBounds(out[1]));
    EXPECT_FLOAT("Perspective far-plane clipped end at ndc.z == +1", ClipToNDC(out[1]).z, 1.0f);

    // 3. Crosses right lateral frustum plane (at z=0, distance=3, fov=90 -> x=3 maps to ndc.x=1)
    Vec4 pSideA = M4MulV4(viewProj, V3toV4((Vec3){0.0f, 0.0f, 0.0f}));
    Vec4 pSideB = M4MulV4(viewProj, V3toV4((Vec3){6.0f, 0.0f, 0.0f}));
    EXPECT_TRUE("Perspective lateral frustum crossing accepted", liangBarskyClipper(pSideA, pSideB, out));
    EXPECT_TRUE("Perspective lateral clipped endpoints in NDC",
                IsClippedPointInNDCBounds(out[0]) && IsClippedPointInNDCBounds(out[1]));
    EXPECT_FLOAT("Perspective lateral clipped end at ndc.x == +1", ClipToNDC(out[1]).x, 1.0f);

    // 4. Completely behind camera
    Vec4 pBehindA = M4MulV4(viewProj, V3toV4((Vec3){0.0f, 0.0f, 4.0f}));
    Vec4 pBehindB = M4MulV4(viewProj, V3toV4((Vec3){0.0f, 0.0f, 8.0f}));
    EXPECT_TRUE("Perspective segment completely behind camera rejected",
                !liangBarskyClipper(pBehindA, pBehindB, out));
}

int main(void) {
    PrintSuiteHeader("Running 4D Liang-Barsky Clipper Unit Tests");

    TestInsideAndBoundaryCases();
    TestAllSixFrustumPlanesIndividually();
    TestBothEndpointsOutsidePassThroughAndMiss();
    TestParallelAndDegenerateSegments();
    TestHomogeneousWAndBehindCamera();
    TestSymmetryAndReversibility();
    TestPerspectivePipelineEndToEnd();

    return TestSummary();
}
