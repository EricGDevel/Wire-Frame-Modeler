#if !defined(MATH_HEADER)
#define MATH_HEADER

#include <math.h>
#include <stdbool.h>

#define EPSILON 1e-8f
#define IS_ZERO(x) (fabsf(x) < EPSILON)
#define MIN(a, b) (((a) > (b)) ? (b) : (a))
#define MAX(a, b) (((a) > (b)) ? (a) : (b))
#define ABS(a) (((a) >= 0) ? (a) : -(a))

#define CLAMP(a, min, max) MIN(MAX((a), (min)), (max))
#define LERP(a, t, b) ((1.f - (t)) * (a) + (t) * (b))

typedef union Vec2i {
    struct { int x, y; };
    struct { int u, v; };
    struct { int s, t; };

    struct { int left, right; };
    struct { int width, height; };

    int values[2];
} Vec2i;

typedef union Vec3i {
    struct { int x, y, z; };
    struct { int r, g, b; };
    struct { int u, v, w; };

    struct {
        Vec2i xy;
        int _ignored0;
    };
    struct {
        Vec2i rg;
        int _ignored1;
    };
    struct {
        Vec2i uv;
        int _ignored2;
    };
    struct {
        int _ignored3;
        Vec2i yz;
    };
    struct {
        int _ignored4;
        Vec2i gb;
    };
    struct {
        int _ignored5;
        Vec2i vw;
    };

    int values[3];
} Vec3i;

typedef union Vec4i {
    struct { int x, y, z, w; };
    struct { int r, g, b, a; };

    struct {
        Vec3i xyz;
        int _ignored0;
    };
    struct {
        Vec3i rgb;
        int _ignored1;
    };

    struct {
        Vec2i xy;
        Vec2i zw;
    };
    struct {
        int _ignored2;
        Vec2i yz;
        int _ignored3;
    };
    struct {
        Vec2i rg;
        Vec2i ba;
    };
    struct {
        int _ignored4;
        Vec2i gb;
        int _ignored5;
    };

    int values[4];
} Vec4i;


//
// Integer vector functions
//

static Vec2i V2iNeg(Vec2i v) { return (Vec2i){-v.x, -v.y}; }

static Vec2i V2iAdd(Vec2i v1, Vec2i v2) { return (Vec2i){v1.x + v2.x, v1.y + v2.y}; }
static Vec2i V2iSub(Vec2i v1, Vec2i v2) { return (Vec2i){v1.x - v2.x, v1.y - v2.y}; }

static Vec2i V2iMulS(Vec2i v, int s) { return (Vec2i){v.x * s, v.y * s}; }
static Vec2i V2iDivS(Vec2i v, int s) { return (Vec2i){v.x / s, v.y / s}; }

static Vec2i V2iMul(Vec2i v1, Vec2i v2) { return (Vec2i){v1.x * v2.x, v1.y * v2.y}; }
static Vec2i V2iDiv(Vec2i v1, Vec2i v2) { return (Vec2i){v1.x / v2.x, v1.y / v2.y}; }

static bool V2iEq(Vec2i v1, Vec2i v2) { return ((v1.x == v2.x) && (v1.y == v2.y)); }

static Vec2i V2iClamp(Vec2i v, int min, int max) {
    Vec2i result;

    result.x = CLAMP(v.x, min, max);
    result.y = CLAMP(v.y, min, max);

    return result;
}


static Vec3i V3iNeg(Vec3i v) { return (Vec3i){-v.x, -v.y, -v.z}; }

static Vec3i V3iAdd(Vec3i v1, Vec3i v2) { return (Vec3i){v1.x + v2.x, v1.y + v2.y, v1.z + v2.z}; }
static Vec3i V3iSub(Vec3i v1, Vec3i v2) { return (Vec3i){v1.x - v2.x, v1.y - v2.y, v1.z - v2.z}; }

static Vec3i V3iMulS(Vec3i v, int s) { return (Vec3i){v.x * s, v.y * s, v.z * s}; }
static Vec3i V3iDivS(Vec3i v, int s) { return (Vec3i){v.x / s, v.y / s, v.z / s}; }

static Vec3i V3iMul(Vec3i v1, Vec3i v2) { return (Vec3i){v1.x * v2.x, v1.y * v2.y, v1.z * v2.z}; }
static Vec3i V3iDiv(Vec3i v1, Vec3i v2) { return (Vec3i){v1.x / v2.x, v1.y / v2.y, v1.z / v2.z}; }

static bool V3iEq(Vec3i v1, Vec3i v2) { return ((v1.x == v2.x) && (v1.y == v2.y) && (v1.z == v2.z)); }

static Vec3i V3iClamp(Vec3i v, int min, int max) {
    Vec3i result;

    result.x = CLAMP(v.x, min, max);
    result.y = CLAMP(v.y, min, max);
    result.z = CLAMP(v.z, min, max);

    return result;
}


static Vec4i V4iNeg(Vec4i v) { return (Vec4i){-v.x, -v.y, -v.z, -v.w}; }

static Vec4i V4iAdd(Vec4i v1, Vec4i v2) { return (Vec4i){v1.x + v2.x, v1.y + v2.y, v1.z + v2.z, v1.w + v2.w}; }
static Vec4i V4iSub(Vec4i v1, Vec4i v2) { return (Vec4i){v1.x - v2.x, v1.y - v2.y, v1.z - v2.z, v1.w - v2.w}; }

static Vec4i V4iMulS(Vec4i v, int s) { return (Vec4i){v.x * s, v.y * s, v.z * s, v.w * s}; }
static Vec4i V4iDivS(Vec4i v, int s) { return (Vec4i){v.x / s, v.y / s, v.z / s, v.w / s}; }

static Vec4i V4iMul(Vec4i v1, Vec4i v2) { return (Vec4i){v1.x * v2.x, v1.y * v2.y, v1.z * v2.z, v1.w * v2.w}; }
static Vec4i V4iDiv(Vec4i v1, Vec4i v2) { return (Vec4i){v1.x / v2.x, v1.y / v2.y, v1.z / v2.z, v1.w / v2.w}; }

static bool V4iEq(Vec4i v1, Vec4i v2) { return ((v1.x == v2.x) && (v1.y == v2.y) && (v1.z == v2.z) && (v1.w == v2.w)); }

static Vec4i V4iClamp(Vec4i v, int min, int max) {
    Vec4i result;

    result.x = CLAMP(v.x, min, max);
    result.y = CLAMP(v.y, min, max);
    result.z = CLAMP(v.z, min, max);
    result.w = CLAMP(v.w, min, max);

    return result;
}

//
// Float vectors
//

typedef union Vec2 {
    struct { float x, y; };
    struct { float u, v; };
    struct { float s, t; };

    struct { float left, right; };
    struct { float width, height; };

    float values[2];
} Vec2;

typedef union Vec3 {
    struct { float x, y, z; };
    struct { float r, g, b; };
    struct { float u, v, w; };

    struct {
        Vec2 xy;
        float _ignored0;
    };
    struct {
        Vec2 rg;
        float _ignored1;
    };
    struct {
        Vec2 uv;
        float _ignored2;
    };
    struct {
        float _ignored3;
        Vec2 yz;
    };
    struct {
        float _ignored4;
        Vec2 gb;
    };
    struct {
        float _ignored5;
        Vec2 vw;
    };

    float values[3];
} Vec3;

typedef union Vec4 {
    struct { float x, y, z, w; };
    struct { float r, g, b, a; };

    struct {
        Vec3 xyz;
        float _ignored0;
    };
    struct {
        Vec3 rgb;
        float _ignored1;
    };

    struct {
        Vec2 xy;
        Vec2 zw;
    };
    struct {
        float _ignored2;
        Vec2 yz;
        float _ignored3;
    };
    struct {
        Vec2 rg;
        Vec2 ba;
    };
    struct {
        float _ignored4;
        Vec2 gb;
        float _ignored5;
    };

    float values[4];
} Vec4;

//
// Float vector functions
//

static Vec2 V2Neg(Vec2 v) { return (Vec2){-v.x, -v.y}; }

static Vec2 V2Add(Vec2 v1, Vec2 v2) { return (Vec2){v1.x + v2.x, v1.y + v2.y}; }
static Vec2 V2Sub(Vec2 v1, Vec2 v2) { return (Vec2){v1.x - v2.x, v1.y - v2.y}; }

static Vec2 V2MulS(Vec2 v, float s) { return (Vec2){v.x * s, v.y * s}; }
static Vec2 V2DivS(Vec2 v, float s) { return (Vec2){v.x / s, v.y / s}; }

static Vec2 V2Mul(Vec2 v1, Vec2 v2) { return (Vec2){v1.x * v2.x, v1.y * v2.y}; }
static Vec2 V2Div(Vec2 v1, Vec2 v2) { return (Vec2){v1.x / v2.x, v1.y / v2.y}; }

static bool V2Eq(Vec2 v1, Vec2 v2) { return ((v1.x == v2.x) && (v1.y == v2.y)); }

static Vec2 V2Clamp(Vec2 v, float min, float max) {
    Vec2 result;

    result.x = CLAMP(v.x, min, max);
    result.y = CLAMP(v.y, min, max);

    return result;
}

static Vec2 V2Lerp(Vec2 a, float t, Vec2 b) { return V2Add(V2MulS(a, (1.f - t)), V2MulS(b, t)); }

static float V2Dot(Vec2 v1, Vec2 v2) {
    float result;
    result = v1.x * v2.x + v1.y * v2.y;
    return result;
}

static float V2Length(Vec2 v) {
    float result;
    result = sqrtf(v.x * v.x + v.y * v.y);
    return result;
}

static Vec2 V2Normalize(Vec2 v) {
    float len = V2Length(v);
    if (IS_ZERO(len)) {
        return v;
    }
    Vec2 result = {v.x / len, v.y / len};
    return result;
}

static Vec3 V3Neg(Vec3 v) { return (Vec3){-v.x, -v.y, -v.z}; }

static Vec3 V3Add(Vec3 v1, Vec3 v2) { return (Vec3){v1.x + v2.x, v1.y + v2.y, v1.z + v2.z}; }
static Vec3 V3Sub(Vec3 v1, Vec3 v2) { return (Vec3){v1.x - v2.x, v1.y - v2.y, v1.z - v2.z}; }

static Vec3 V3MulS(Vec3 v, float s) { return (Vec3){v.x * s, v.y * s, v.z * s}; }
static Vec3 V3DivS(Vec3 v, float s) { return (Vec3){v.x / s, v.y / s, v.z / s}; }

static Vec3 V3Mul(Vec3 v1, Vec3 v2) { return (Vec3){v1.x * v2.x, v1.y * v2.y, v1.z * v2.z}; }
static Vec3 V3Div(Vec3 v1, Vec3 v2) { return (Vec3){v1.x / v2.x, v1.y / v2.y, v1.z / v2.z}; }

static bool V3Eq(Vec3 v1, Vec3 v2) { return v1.x == v2.x && v1.y == v2.y && v1.z == v2.z; }

static Vec3 V3Clamp(Vec3 v, float min, float max) {
    Vec3 result;

    result.x = CLAMP(v.x, min, max);
    result.y = CLAMP(v.y, min, max);
    result.z = CLAMP(v.z, min, max);

    return result;
}

static Vec3 V3Lerp(Vec3 a, float t, Vec3 b) { return V3Add(V3MulS(a, (1.f - t)), V3MulS(b, t)); }

static float V3Dot(Vec3 v1, Vec3 v2) { return v1.x * v2.x + v1.y * v2.y + v1.z * v2.z; }

static float V3LengthSquared(Vec3 v) { return v.x * v.x + v.y * v.y + v.z * v.z; }

static float V3Length(Vec3 v) { return sqrtf(V3LengthSquared(v)); }

static Vec3 V3Normalize(Vec3 v) {
    Vec3 result;
    float length = V3Length(v);
    if (IS_ZERO(length)) {
        return v;
    }

    result.x = v.x / length;
    result.y = v.y / length;
    result.z = v.z / length;

    return result;
}

static Vec3 V3Cross(Vec3 v1, Vec3 v2) {
    Vec3 result = {};

    result.x = v1.y * v2.z - v1.z * v2.y;
    result.y = v1.z * v2.x - v1.x * v2.z;
    result.z = v1.x * v2.y - v1.y * v2.x;

    return result;
}


static Vec4 V4Neg(Vec4 v) { return (Vec4){-v.x, -v.y, -v.z, -v.w}; }

static Vec4 V4Add(Vec4 v1, Vec4 v2) { return (Vec4){v1.x + v2.x, v1.y + v2.y, v1.z + v2.z, v1.w + v2.w}; }
static Vec4 V4Sub(Vec4 v1, Vec4 v2) { return (Vec4){v1.x - v2.x, v1.y - v2.y, v1.z - v2.z, v1.w - v2.w}; }

static Vec4 V4MulS(Vec4 v, float s) { return (Vec4){v.x * s, v.y * s, v.z * s, v.w * s}; }
static Vec4 V4DivS(Vec4 v, float s) { return (Vec4){v.x / s, v.y / s, v.z / s, v.w / s}; }

static Vec4 V4Mul(Vec4 v1, Vec4 v2) { return (Vec4){v1.x * v2.x, v1.y * v2.y, v1.z * v2.z, v1.w * v2.w}; }
static Vec4 V4Div(Vec4 v1, Vec4 v2) { return (Vec4){v1.x / v2.x, v1.y / v2.y, v1.z / v2.z, v1.w / v2.w}; }

static bool V4Eq(Vec4 v1, Vec4 v2) { return ((v1.x == v2.x) && (v1.y == v2.y) && (v1.z == v2.z) && (v1.w == v2.w)); }

static Vec4 V4Clamp(Vec4 v, float min, float max) {
    Vec4 result;

    result.x = CLAMP(v.x, min, max);
    result.y = CLAMP(v.y, min, max);
    result.z = CLAMP(v.z, min, max);
    result.w = CLAMP(v.w, min, max);

    return result;
}

static Vec4 V4Lerp(Vec4 a, float t, Vec4 b) { return V4Add(V4MulS(a, (1.f - t)), V4MulS(b, t)); }

static float V4Dot(Vec4 v1, Vec4 v2) { return (v1.x * v2.x) + (v1.y * v2.y) + (v1.z * v2.z) + (v1.w * v2.w); }

static float V4LengthSquared(Vec4 v) { return V4Dot(v, v); }

static float V4Length(Vec4 v) { return sqrtf(V4LengthSquared(v)); }

static Vec4 V4Normalize(Vec4 v) {
    Vec4 result;
    float length = V4Length(v);
    if (IS_ZERO(length)) {
        return v;
    }

    result.x = v.x / length;
    result.y = v.y / length;
    result.z = v.z / length;
    result.w = v.w / length;

    return result;
}

static Vec4 V3toV4(Vec3 v) { return (Vec4){v.x, v.y, v.z, 1}; }

static Vec3 V4toV3(Vec4 v) { return (Vec3){v.x, v.y, v.z}; }
//
// Float Matrices
//

typedef union Mat2 {
    struct {
        float s00, s01;
        float s10, s11;
    };

    struct { Vec2 r0, r1; };
    Vec2 rows[2];
    Vec4 value;
} Mat2;

typedef union Mat3 {
    struct {
        float s00, s01, s02;
        float s10, s11, s12;
        float s20, s21, s22;
    };

    struct { Vec3 r0, r1, r2; };
    Vec3 rows[3];
} Mat3;

typedef union Mat4 {
    struct {
        float s00, s01, s02, s03;
        float s10, s11, s12, s13;
        float s20, s21, s22, s23;
        float s30, s31, s32, s33;
    };

    struct { Vec4 r0, r1, r2, r3; };
    Vec4 rows[4];
} Mat4;

#define MAT2_ZERO ((Mat2){0})
#define MAT2_IDENTITY ((Mat2){.r0 = {1.0f, 0.0f}, .r1 = {0.0f, 1.0f}})

#define MAT3_ZERO ((Mat3){0})
#define MAT3_IDENTITY ((Mat3){.r0 = {1.0f, 0.0f, 0.0f}, .r1 = {0.0f, 1.0f, 0.0f}, .r2 = {0.0f, 0.0f, 1.0f}})

#define MAT4_ZERO ((Mat4){0})
#define MAT4_IDENTITY                                                                                                  \
    ((Mat4){.r0 = {1.0f, 0.0f, 0.0f, 0.0f},                                                                            \
            .r1 = {0.0f, 1.0f, 0.0f, 0.0f},                                                                            \
            .r2 = {0.0f, 0.0f, 1.0f, 0.0f},                                                                            \
            .r3 = {0.0f, 0.0f, 0.0f, 1.0f}})

//
// Matrix functions
//

static Mat2 M2Neg(Mat2 m) {
    Mat2 result;
    result.r0 = V2Neg(m.r0);
    result.r1 = V2Neg(m.r1);
    return result;
}

static Mat2 M2Add(Mat2 m1, Mat2 m2) {
    Mat2 result;
    result.r0 = V2Add(m1.r0, m2.r0);
    result.r1 = V2Add(m1.r1, m2.r1);
    return result;
}

static Mat2 M2Sub(Mat2 m1, Mat2 m2) {
    Mat2 result;
    result.r0 = V2Sub(m1.r0, m2.r0);
    result.r1 = V2Sub(m1.r1, m2.r1);
    return result;
}

static Mat2 M2MulS(Mat2 m, float s) {
    Mat2 result;
    result.r0 = V2MulS(m.r0, s);
    result.r1 = V2MulS(m.r1, s);
    return result;
}

static Mat2 M2DivS(Mat2 m, float s) {
    Mat2 result;
    result.r0 = V2DivS(m.r0, s);
    result.r1 = V2DivS(m.r1, s);
    return result;
}

static Vec2 M2MulV2(Mat2 m, Vec2 v) {
    Vec2 result = {m.s00 * v.x + m.s01 * v.y, m.s10 * v.x + m.s11 * v.y};
    return result;
}


static Vec2 M2GetCol(Mat2 m, int i) { return (Vec2){m.r0.values[i], m.r1.values[i]}; }


static Vec2 M2MulRV2(Vec2 v, Mat2 m) {
    Vec2 result = {};
    for (int i = 0; i < 2; i++) {
        result.values[i] = V2Dot(v, M2GetCol(m, i));
    }
    return result;
}


static Mat2 M2MulM2(Mat2 m1, Mat2 m2) {
    Mat2 result = MAT2_ZERO;
    result.r0 = M2MulRV2(m1.r0, m2);
    result.r1 = M2MulRV2(m1.r1, m2);
    return result;
}

static bool M2Eq(Mat2 m1, Mat2 m2) { return V2Eq(m1.r0, m2.r0) && V2Eq(m1.r1, m2.r1); }

static Mat2 M2Transpose(Mat2 m) {
    Mat2 result = {m.s00, m.s10, m.s01, m.s11};
    return result;
}

static Mat2 M2Diag(float s00, float s11) {
    Mat2 result = MAT2_ZERO;
    result.s00 = s00;
    result.s11 = s11;
    return result;
}

static float M2Det(Mat2 m) {
    float result = m.s00 * m.s11 - m.s10 * m.s01;
    return result;
}

static Mat2 M2Rotate(float theta) {
    float c = cosf(theta);
    float s = sinf(theta);
    Mat2 result = {c, -s, s, c};
    return result;
}

static Mat2 M2Inverse(Mat2 m) {
    Mat2 result = {m.s11, -m.s01, -m.s10, m.s00};
    float det = M2Det(m);
    if (IS_ZERO(det)) {
        return MAT2_ZERO;
    }
    result = M2DivS(result, det);
    return result;
}


static Vec3 M3GetCol(Mat3 m, int i) { return (Vec3){m.r0.values[i], m.r1.values[i], m.r2.values[i]}; }

static Mat3 M3Neg(Mat3 m) {
    Mat3 result;
    result.r0 = V3Neg(m.r0);
    result.r1 = V3Neg(m.r1);
    result.r2 = V3Neg(m.r2);
    return result;
}

static Mat3 M3Add(Mat3 m1, Mat3 m2) {
    Mat3 result = MAT3_ZERO;
    for (int i = 0; i < 3; i++) {
        result.rows[i] = V3Add(m1.rows[i], m2.rows[i]);
    }
    return result;
}

static Mat3 M3Sub(Mat3 m1, Mat3 m2) {
    Mat3 result = MAT3_ZERO;
    for (int i = 0; i < 3; i++) {
        result.rows[i] = V3Sub(m1.rows[i], m2.rows[i]);
    }
    return result;
}

static Mat3 M3MulS(Mat3 m, float s) {
    Mat3 result;
    result.r0 = V3MulS(m.r0, s);
    result.r1 = V3MulS(m.r1, s);
    result.r2 = V3MulS(m.r2, s);
    return result;
}

static Mat3 M3DivS(Mat3 m, float s) {
    Mat3 result;
    result.r0 = V3DivS(m.r0, s);
    result.r1 = V3DivS(m.r1, s);
    result.r2 = V3DivS(m.r2, s);
    return result;
}

static Vec3 M3MulV3(Mat3 m, Vec3 v) {
    Vec3 result = {};
    for (int i = 0; i < 3; i++) {
        result.values[i] = V3Dot(m.rows[i], v);
    }
    return result;
}

// Multiply (1x3) * (3x3) -> (1*3)
static Vec3 M3MulRV3(Vec3 v, Mat3 m) {
    Vec3 result = {};
    for (int i = 0; i < 3; i++) {
        result.values[i] = V3Dot(v, M3GetCol(m, i));
    }
    return result;
}

static Mat3 M3MulM3(Mat3 m1, Mat3 m2) {
    Mat3 result = MAT3_ZERO;
    for (int i = 0; i < 3; i++) {
        result.rows[i] = M3MulRV3(m1.rows[i], m2);
    }
    return result;
}


static bool M3Eq(Mat3 m1, Mat3 m2) { return V3Eq(m1.r0, m2.r0) && V3Eq(m1.r1, m2.r1) && V3Eq(m1.r2, m2.r2); }

static Mat3 M3Transpose(Mat3 m) {
    Mat3 result = MAT3_ZERO;
    for (int i = 0; i < 3; i++) {
        result.rows[i] = M3GetCol(m, i);
    }
    return result;
}

static Mat3 M3Diag(float s00, float s11, float s22) {
    Mat3 result = MAT3_ZERO;
    result.s00 = s00;
    result.s11 = s11;
    result.s22 = s22;
    return result;
}

static Mat3 M3DiagS(float s) {
    Mat3 result = M3Diag(s, s, s);
    return result;
}

static float M3Det(Mat3 m) {
    float result = 0.f;
    result += m.s00 * (m.s11 * m.s22 - m.s21 * m.s12);
    result -= m.s10 * (m.s01 * m.s22 - m.s21 * m.s02);
    result += m.s20 * (m.s01 * m.s12 - m.s11 * m.s02);
    return result;
}

// Rotation of angle theta around a 3D axis
// https://en.wikipedia.org/wiki/Rodrigues'_rotation_formula#Matrix_notation
// https://mathworld.wolfram.com/RodriguesRotationFormula.html
static Mat3 M3Rotate(float theta, Vec3 axis) {
    Vec3 norm_axis = V3Normalize(axis);
    float c_theta = cosf(theta), s_theta = sinf(theta);

    // Cross product matrix multiplied with by axis of rotation
    Mat3 cross_matrix = (Mat3){
        .r0 = {0, -norm_axis.z, norm_axis.y},
        .r1 = {norm_axis.z, 0, -norm_axis.x},
        .r2 = {-norm_axis.y, norm_axis.x, 0},
    };

    Mat3 result = M3MulS(cross_matrix, s_theta);
    Mat3 tmp = M3MulS(M3MulM3(cross_matrix, cross_matrix), 1 - c_theta);
    result = M3Add(result, tmp);

    // I + cross_matrix * (sin(theta)) + cross_matrix^2 * (1 - cos(theta))
    return M3Add(MAT3_IDENTITY, result);
}

// Rotates from 'source' into 'dest'
static Mat3 M3RotateV(Vec3 source, Vec3 dest) {
    float len_s = V3Length(source), len_d = V3Length(dest);
    if (IS_ZERO(len_s) || IS_ZERO(len_d)) {
        return MAT3_IDENTITY;
    }

    Vec3 axis = V3Cross(source, dest);
    float dot = V3Dot(source, dest);
    float cosTheta = CLAMP(dot / (len_s * len_d), -1.0f, 1.0f);

    if (IS_ZERO(V3Length(axis))) {
        if (cosTheta > 0.0f) {
            return MAT3_IDENTITY;
        }
        // Antiparallel vectors: rotate 180 deg around any axis perpendicular to source
        Vec3 ref = (fabsf(source.x) < 0.9f * len_s) ? (Vec3){1.0f, 0.0f, 0.0f} : (Vec3){0.0f, 1.0f, 0.0f};
        axis = V3Cross(source, ref);
    }

    // a*b = |A||B|cos(theta) => theta = arccos((a * b)/(|A||B|))
    float theta = acosf(cosTheta);

    return M3Rotate(theta, axis);
}


static Mat3 M3Adj(Mat3 m) {
    // Accidentally wrote the cofactor matrix but with column major indexes
    // so the matrix is effectively transposed and you get the adjugate matrix
    return (Mat3){
        .r0 = {m.s11 * m.s22 - m.s21 * m.s12, -(m.s01 * m.s22 - m.s21 * m.s02), m.s01 * m.s12 - m.s11 * m.s02},
        .r1 = {-(m.s10 * m.s22 - m.s20 * m.s12), m.s00 * m.s22 - m.s20 * m.s02, -(m.s00 * m.s12 - m.s10 * m.s02)},
        .r2 = {m.s10 * m.s21 - m.s20 * m.s11, -(m.s00 * m.s21 - m.s20 * m.s01), m.s00 * m.s11 - m.s10 * m.s01},
    };
}


// https://www.geeksforgeeks.org/maths/inverse-of-3x3-matrix/
static Mat3 M3Inverse(Mat3 m) {
    float det = M3Det(m);
    if (IS_ZERO(det)) {
        return m;
    }

    return M3DivS(M3Adj(m), det);
}

static Mat4 M4Neg(Mat4 m) {
    Mat4 result;
    result.r0 = V4Neg(m.r0);
    result.r1 = V4Neg(m.r1);
    result.r2 = V4Neg(m.r2);
    result.r3 = V4Neg(m.r3);
    return result;
}

static Mat4 M4Add(Mat4 m1, Mat4 m2) {
    Mat4 result;
    result.r0 = V4Add(m1.r0, m2.r0);
    result.r1 = V4Add(m1.r1, m2.r1);
    result.r2 = V4Add(m1.r2, m2.r2);
    result.r3 = V4Add(m1.r3, m2.r3);
    return result;
}

static Mat4 M4Sub(Mat4 m1, Mat4 m2) {
    Mat4 result;
    result.r0 = V4Sub(m1.r0, m2.r0);
    result.r1 = V4Sub(m1.r1, m2.r1);
    result.r2 = V4Sub(m1.r2, m2.r2);
    result.r3 = V4Sub(m1.r3, m2.r3);
    return result;
}

static Mat4 M4MulS(Mat4 m, float s) {
    Mat4 result;
    result.r0 = V4MulS(m.r0, s);
    result.r1 = V4MulS(m.r1, s);
    result.r2 = V4MulS(m.r2, s);
    result.r3 = V4MulS(m.r3, s);
    return result;
}

static Mat4 M4DivS(Mat4 m, float s) {
    Mat4 result;
    result.r0 = V4DivS(m.r0, s);
    result.r1 = V4DivS(m.r1, s);
    result.r2 = V4DivS(m.r2, s);
    result.r3 = V4DivS(m.r3, s);
    return result;
}

static Vec4 M4MulV4(Mat4 m, Vec4 v) {
    Vec4 result = (Vec4){0.0f, 0.0f, 0.0f, 0.0f};
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++) {
            result.values[i] += m.rows[i].values[j] * v.values[j];
        }
    }
    return result;
}

static Vec3 M4MulV3(Mat4 m, Vec3 v) {
    Vec4 u = M4MulV4(m, (Vec4){v.x, v.y, v.z, 1.f});
    if (IS_ZERO(u.w)) {
        return v;
    }

    return (Vec3){u.x / u.w, u.y / u.w, u.z / u.w};
}

static Mat4 M4MulM4(Mat4 m1, Mat4 m2) {
    Mat4 result = MAT4_ZERO;
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++) {
            for (int k = 0; k < 4; k++) {
                result.rows[i].values[j] += m1.rows[i].values[k] * m2.rows[k].values[j];
            }
        }
    }
    return result;
}

static bool M4Eq(Mat4 m1, Mat4 m2) {
    return V4Eq(m1.r0, m2.r0) && V4Eq(m1.r1, m2.r1) && V4Eq(m1.r2, m2.r2) && V4Eq(m1.r3, m2.r3);
}

static Mat4 M4Transpose(Mat4 m) {
    Mat4 result = MAT4_ZERO;
    for (int i = 0; i < 4; i++) {
        for (int j = 0; j < 4; j++) {
            result.rows[j].values[i] = m.rows[i].values[j]; //locality optimization?
        }
    }
    return result;
}

static Mat4 M4Diag(float s00, float s11, float s22, float s33) {
    Mat4 result = MAT4_ZERO;
    result.s00 = s00;
    result.s11 = s11;
    result.s22 = s22;
    result.s33 = s33;
    return result;
}

static Mat4 M4DiagS(float s) { return M4Diag(s, s, s, s); }

static float M4Det(Mat4 m) {
    float result = 0.f;
    // d_ij := determinant without columns i,j and without the first two rows
    float d01 = 0.0f, d02 = 0.0f, d03 = 0.0f, d12 = 0.0f, d13 = 0.0f, d23 = 0.0f;
    d01 = m.s22 * m.s33 - m.s23 * m.s32;
    d02 = m.s21 * m.s33 - m.s23 * m.s31;
    d03 = m.s21 * m.s32 - m.s22 * m.s31;
    d12 = m.s20 * m.s33 - m.s23 * m.s30;
    d13 = m.s20 * m.s32 - m.s22 * m.s30;
    d23 = m.s20 * m.s31 - m.s21 * m.s30;
    result = m.s00 * (m.s11 * d01 - m.s12 * d02 + m.s13 * d03) - m.s01 * (m.s10 * d01 - m.s12 * d12 + m.s13 * d13) +
        m.s02 * (m.s10 * d02 - m.s11 * d12 + m.s13 * d23) - m.s03 * (m.s10 * d03 - m.s11 * d13 + m.s12 * d23);
    return result;
}

static Mat3 M4toM3(Mat4 m) {
    Mat3 result = {m.s00, m.s01, m.s02, m.s10, m.s11, m.s12, m.s20, m.s21, m.s22};
    return result;
}

static Mat4 M3toM4(Mat3 m) {
    Mat4 result = MAT4_IDENTITY;
    result.r0.xyz = m.r0;
    result.r1.xyz = m.r1;
    result.r2.xyz = m.r2;
    return result;
}

static Mat4 M4Rotate(float theta, Vec3 axis) { return M3toM4(M3Rotate(theta, axis)); }

static Mat4 M4RotateV(Vec3 source, Vec3 dest) { return M3toM4(M3RotateV(source, dest)); }

static Mat4 M4Scale(float x, float y, float z) { return M4Diag(x, y, z, 1.f); }

static Mat4 M4ScaleV3(Vec3 v) { return M4Scale(v.x, v.y, v.z); }

static Mat4 M4ScaleS(float s) { return M4Scale(s, s, s); }

static Mat4 M4Translate(Vec3 v) {
    Mat4 result = MAT4_IDENTITY;
    result.s03 = v.x;
    result.s13 = v.y;
    result.s23 = v.z;
    return result;
}

static Mat4 M4Identity() { return MAT4_IDENTITY; }

// matrix taken from slide 15 in https://courses.grainger.illinois.edu/cs418/sp2018/slides/CS418-Lecture9-OrthoProjection.pdf
// also found in slide 21 of https://odedstein.com/teaching/hs-2026-02360216/Tutorial03.pdf
// I am a bit confused about the matrix M in some other slides (the one that sets z to zero)
static Mat4 M4Orthographic(float left, float right, float bottom, float top, float zNear, float zFar) {
    float dx = right - left, dy = top - bottom, dz = zFar - zNear;
    if (IS_ZERO(dx) || IS_ZERO(dy) || IS_ZERO(dz)) {
        return MAT4_IDENTITY;
    }
    Mat4 result = MAT4_IDENTITY;
    result.s00 = 2.0f / dx;
    result.s03 = -(right + left) / dx;
    result.s11 = 2.0f / dy;
    result.s13 = -(top + bottom) / dy;
    result.s22 = -2.0f / dz;
    result.s23 = -(zFar + zNear) / dz;
    return result;
}

static Mat4 M4Frustum(float left, float right, float bottom, float top, float zNear, float zFar) {
    float dVrt = top - bottom, dHrz = right - left, dz = zFar - zNear;
    if (IS_ZERO(dVrt) || IS_ZERO(dHrz) || IS_ZERO(dz) || zNear <= EPSILON) {
        return MAT4_IDENTITY;
    }
    Mat4 result = MAT4_ZERO;
    result.s00 = 2.0f * zNear / dHrz;
    result.s02 = (right + left) / dHrz;
    result.s11 = 2.0f * zNear / dVrt;
    result.s12 = (top + bottom) / dVrt;
    result.s22 = -(zFar + zNear) / dz;
    result.s23 = -2.0f * zNear * zFar / dz;
    result.s32 = -1.0f;
    return result;
}

// maybe a good source https://www.mathematik.uni-marburg.de/~thormae/lectures/graphics1/graphics_6_1_eng_web.html#19
static Mat4 M4Perspective(float fov, float aspect, float zNear, float zFar) {
    float top, bottom, left, right;
    top = zNear * tanf(fov / 2.0f);
    bottom = -top;
    right = top * aspect;
    left = -right;
    Mat4 result = M4Frustum(left, right, bottom, top, zNear, zFar);
    return result;
}

static Mat4 M4LookAt(Vec3 eye, Vec3 target, Vec3 up) {
    Vec3 diff = V3Sub(eye, target);
    if (IS_ZERO(V3Length(diff))) {
        return M4Translate(V3Neg(eye));
    }
    Vec3 n = V3Normalize(diff);
    Vec3 side = V3Cross(up, n);
    if (IS_ZERO(V3Length(side))) {
        Vec3 fallbackUp = (fabsf(n.y) < 0.9f) ? (Vec3){0.0f, 1.0f, 0.0f} : (Vec3){1.0f, 0.0f, 0.0f};
        side = V3Cross(fallbackUp, n);
    }
    Vec3 u = V3Normalize(side);
    Vec3 v = V3Normalize(V3Cross(n, u));
    return M4MulM4(M3toM4((Mat3){.r0 = u, .r1 = v, .r2 = n}), M4Translate(V3Neg(eye)));
}

// Helper: Build 3x3 orientation basis from camera Euler angles (pitch = x, yaw = y, roll = z)
static Mat3 GetRotationM3(Vec3 rotation) {
    Mat3 rotX = M3Rotate(rotation.x, (Vec3){1.0f, 0.0f, 0.0f});
    Mat3 rotY = M3Rotate(rotation.y, (Vec3){0.0f, 1.0f, 0.0f});
    Mat3 rotZ = M3Rotate(rotation.z, (Vec3){0.0f, 0.0f, 1.0f});
    return M3MulM3(rotY, M3MulM3(rotX, rotZ));
}

// Helper: Build 4x4 orientation basis from camera Euler angles (pitch = x, yaw = y, roll = z)
static Mat4 GetRotationM4(Vec3 rotation) {
    Mat4 rotX = M4Rotate(rotation.x, (Vec3){1.0f, 0.0f, 0.0f});
    Mat4 rotY = M4Rotate(rotation.y, (Vec3){0.0f, 1.0f, 0.0f});
    Mat4 rotZ = M4Rotate(rotation.z, (Vec3){0.0f, 0.0f, 1.0f});
    return M4MulM4(rotY, M4MulM4(rotX, rotZ));
}

#endif // MATH_HEADER
