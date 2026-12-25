#include "CircuitRectification.h"

THIRD_PARTY_INCLUDES_START
#include <Eigen/LU>
#include <Eigen/SVD>
THIRD_PARTY_INCLUDES_END

namespace Circuit
{
bool FHomography::Project(FVector2D Point, FVector2D& Result) const
{
    const FVector3d P(Point, 1.);
    const double W = Rows[2] | P;
    if (!FMath::IsFinite(W) || FMath::Abs(W) < 1.e-12) return false;
    Result = FVector2D(Rows[0] | P, Rows[1] | P) / W;
    return !Result.ContainsNaN();
}

// Hartley normalization: center on the centroid and scale mean distance to sqrt(2).
static bool NormalizeQuad(const FQuad& Quad, Eigen::Matrix3d& T)
{
    FVector2D Center = FVector2D::ZeroVector;
    for (auto P : Quad)
    {
        if (P.ContainsNaN()) return false;
        Center += P * .25;
    }
    double Radius = 0.;
    for (auto P : Quad) Radius += (P - Center).Size() * .25;
    if (!FMath::IsFinite(Radius) || Radius < 1.e-10) return false;
    for (int I = 0; I < 4; ++I)
    {
        const FVector2D A = Quad[(I+1)%4] - Quad[I];
        const FVector2D B = Quad[(I+2)%4] - Quad[(I+1)%4];
        if (A.X*B.Y - A.Y*B.X <= 1.e-5 * Radius * Radius) return false;
    }
    const double S = FMath::Sqrt(2.) / Radius;
    T << S, 0., -S*Center.X, 0., S, -S*Center.Y, 0., 0., 1.;
    return true;
}

static bool ExportMatrix(const Eigen::Matrix3d& H, const FQuad& Input, FHomography& Out)
{
    if (!H.allFinite()) return false;
    const double Scale = H.row(2).norm();
    if (Scale < 1.e-15) return false;
    for (int I = 0; I < 3; ++I)
        Out.Rows[I] = FVector3d(H(I,0), H(I,1), H(I,2)) / Scale;

    // The denominator is linear. Equal signs at the four vertices exclude a pole inside.
    double Sign = 0.;
    for (auto P : Input)
    {
        const double W = Out.Rows[2] | FVector3d(P, 1.);
        if (FMath::Abs(W) < 1.e-8 || Sign*W < 0.) return false;
        Sign = W;
    }
    return true;
}

bool Solve(const FQuad& Source, const FQuad& Target, FHomography& Forward, FHomography& Inverse)
{
    Eigen::Matrix3d S, T;
    if (!NormalizeQuad(Source, S) || !NormalizeQuad(Target, T)) return false;

    Eigen::Matrix<double, 8, 9> A;
    for (int I = 0; I < 4; ++I)
    {
        const Eigen::Vector3d P = S * Eigen::Vector3d(Source[I].X, Source[I].Y, 1.);
        const Eigen::Vector3d Q = T * Eigen::Vector3d(Target[I].X, Target[I].Y, 1.);
        A.row(2*I)   << P.x(), P.y(), 1., 0., 0., 0., -Q.x()*P.x(), -Q.x()*P.y(), -Q.x();
        A.row(2*I+1) << 0., 0., 0., P.x(), P.y(), 1., -Q.y()*P.x(), -Q.y()*P.y(), -Q.y();
    }
    // Thin V would drop the ninth vector, the actual null space of the 8x9 DLT.
    const Eigen::JacobiSVD<decltype(A)> SVD(A, Eigen::ComputeFullV);
    if (SVD.info() != Eigen::Success || SVD.singularValues()(7) < 1.e-9*SVD.singularValues()(0))
        return false;
    const auto H = SVD.matrixV().col(8);
    Eigen::Matrix3d Normalized;
    Normalized << H(0), H(1), H(2), H(3), H(4), H(5), H(6), H(7), H(8);
    if (FMath::Abs(Normalized.determinant()) < 1.e-12) return false;
    FHomography F, R;
    if (!ExportMatrix(T.inverse()*Normalized*S, Source, F) ||
        !ExportMatrix(S.inverse()*Normalized.inverse()*T, Target, R)) return false;
    Forward = F;
    Inverse = R;
    return true;
}
}
