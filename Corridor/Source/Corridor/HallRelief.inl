// Included after the shared Transfer geometry types.
struct FRelief
{
    FTriangles Mesh;
    void Plate(const Poly& Shape,double X,double Depth,FColor Rim,FColor Face)
    {
        V Mid(0,0);
        for(V P:Shape) Mid+=P;
        Mid/=Shape.Num();
        auto Vertex=[&](V P,double Offset=0.){return FVector(X+Offset,P.X,P.Y);};
        for(int I=0;I<Shape.Num();++I)
        {
            V A=Shape[I],B=Shape[(I+1)%Shape.Num()];
            V C=FMath::Lerp(A,Mid,.095),D=FMath::Lerp(B,Mid,.095);
            const FColor Edge=VentPattern::MeshColor(Rim);
            const FColor Dark=VentPattern::MeshColor(FColor(30,42,55));
            const double Light=.93+.3*(A.Y+B.Y-2*Mid.Y)/FMath::Max(1.,(A-Mid).Size()+(B-Mid).Size());
            FColor Tint=(FLinearColor::FromSRGBColor(Face)*Light).ToFColor(false);
            Mesh.Tri(Vertex(A),Vertex(B),Vertex(D,-.1*Depth),Edge);
            Mesh.Tri(Vertex(D,-.1*Depth),Vertex(C,-.1*Depth),Vertex(A),Edge);
            Mesh.Tri(Vertex(C,-.1*Depth),Vertex(D,-.1*Depth),Vertex(Mid,-.3*Depth),Tint);
            Mesh.Tri(Vertex(A),Vertex(B),Vertex(B,Depth),Dark);
            Mesh.Tri(Vertex(B,Depth),Vertex(A,Depth),Vertex(A),Dark);
            Mesh.Tri(Vertex(A,Depth),Vertex(B,Depth),Vertex(Mid,Depth),Tint);
        }
    }
    void Cable(FVector A,FVector B,double R)
    {
        FVector Y,Z;
        (B-A).GetSafeNormal().FindBestAxisVectors(Y,Z);
        auto Offset=[&](double T){return R*(Y*FMath::Cos(T)+Z*FMath::Sin(T));};
        for(int I=0;I<8;++I)
        {
            FVector C=Offset(I*PI/4.),D=Offset((I+1)*PI/4.);
            FColor Tint=VentPattern::MeshColor(I<4?FColor(72,89,100):FColor(130,147,156));
            Mesh.Tri(A+C,B+C,B+D,Tint);
            Mesh.Tri(B+D,A+D,A+C,Tint);
        }
    }
};

