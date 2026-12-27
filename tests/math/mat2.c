#include "../test_common.h"

static void TestMat2BasicOps(void) {
    Mat2 a = {1.0f, 2.0f, 3.0f, 4.0f};
    Mat2 b = {5.0f, 6.0f, 7.0f, 8.0f};

    EXPECT_MAT2("M2Neg", M2Neg(a), ((Mat2){-1.0f, -2.0f, -3.0f, -4.0f}));
    EXPECT_MAT2("M2Add", M2Add(a, b), ((Mat2){6.0f, 8.0f, 10.0f, 12.0f}));
    EXPECT_MAT2("M2Sub", M2Sub(b, a), ((Mat2){4.0f, 4.0f, 4.0f, 4.0f}));
    EXPECT_MAT2("M2MulS", M2MulS(a, 2.0f), ((Mat2){2.0f, 4.0f, 6.0f, 8.0f}));
    EXPECT_MAT2("M2DivS", M2DivS(((Mat2){2.0f, 4.0f, 6.0f, 8.0f}), 2.0f), a);
    EXPECT_MAT2("M2Transpose", M2Transpose(a), ((Mat2){1.0f, 3.0f, 2.0f, 4.0f}));
    EXPECT_TRUE("M2Eq equal", M2Eq(a, a));
    EXPECT_TRUE("M2Eq diff", !M2Eq(a, b));
}

static void TestMat2MulAndInverse(void) {
    Mat2 a = {1.0f, 2.0f, 3.0f, 4.0f};
    Mat2 b = {2.0f, 0.0f, 1.0f, 2.0f};
    Mat2 identity = M2Diag(1.0f, 1.0f);

    // M2MulV2: [1 2; 3 4] * (5, 6) = (17, 39)
    EXPECT_VEC2("M2MulV2 general", M2MulV2(a, (Vec2){5.0f, 6.0f}), ((Vec2){17.0f, 39.0f}));
    EXPECT_VEC2("M2MulV2 identity", M2MulV2(identity, (Vec2){3.0f, -7.0f}), ((Vec2){3.0f, -7.0f}));

    // M2MulM2: [1 2; 3 4] * [2 0; 1 2] = [4 4; 10 8]
    EXPECT_MAT2("M2MulM2 A * B", M2MulM2(a, b), ((Mat2){4.0f, 4.0f, 10.0f, 8.0f}));
    // Non-commutative: [2 0; 1 2] * [1 2; 3 4] = [2 4; 7 10]
    EXPECT_MAT2("M2MulM2 B * A", M2MulM2(b, a), ((Mat2){2.0f, 4.0f, 7.0f, 10.0f}));
    EXPECT_MAT2("M2MulM2 A * I == A", M2MulM2(a, identity), a);
    EXPECT_MAT2("M2MulM2 I * A == A", M2MulM2(identity, a), a);

    // M2Det & M2Inverse
    EXPECT_FLOAT("M2Det(A) == -2", M2Det(a), -2.0f);
    Mat2 aInv = M2Inverse(a);
    EXPECT_MAT2("M2Inverse(A)", aInv, ((Mat2){-2.0f, 1.0f, 1.5f, -0.5f}));
    EXPECT_MAT2("A * M2Inverse(A) == I", M2MulM2(a, aInv), identity);

    // Singular matrix (det == 0) should return finite zero matrix
    Mat2 singular = {1.0f, 2.0f, 2.0f, 4.0f};
    EXPECT_FLOAT("M2Det(singular) == 0", M2Det(singular), 0.0f);
    EXPECT_MAT2("M2Inverse(singular) == 0", M2Inverse(singular), ((Mat2){0.0f, 0.0f, 0.0f, 0.0f}));

    // M2Rotate +90 deg maps (1, 0) -> (0, 1)
    Mat2 rot90 = M2Rotate(PI_F * 0.5f);
    EXPECT_VEC2("M2Rotate +90 deg on (1,0)", M2MulV2(rot90, (Vec2){1.0f, 0.0f}), ((Vec2){0.0f, 1.0f}));
}

int main(void) {
    PrintSuiteHeader("Running Mat2 Unit Tests");
    TestMat2BasicOps();
    TestMat2MulAndInverse();
    return TestSummary();
}
