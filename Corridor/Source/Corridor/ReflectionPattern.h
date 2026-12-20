#pragma once
#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "VentPattern.h"

// All geometry and the three scored landmarks share the same reprojection.
// Coordinates are in centimetres on the wall, with +Y on screen pointing up.
struct FReflectionPattern
{
    using Point=FVector2D;
    using Shape=TArray<Point>;
    static constexpr double WallX=799.;
    Shape Initial,Pose,Shown,Goal;
    TArray<FColor> Colors;
    TArray<double> Depths;
    TWeakObjectPtr<AActor> Lift;
    TWeakObjectPtr<UProceduralMeshComponent> Mesh;
    bool Solved=false;
    double Rise=0;
    int Matches=0;
    static constexpr int FirstFeature=4,FirstVertex=7;
    static int Score(const Shape& P,const Shape& Target)
    {
        int Count=0;
        for(int I=FirstFeature;I<FirstVertex;++I)
            Count+=(P[I]-Target[I]).SizeSquared()<=25.+1.e-7;
        return Count;
    }
    void Init(AActor* Door,UProceduralMeshComponent* Surface)
    {
        Lift=Door;
        Mesh=Surface;
        // The first four points bound the complete source panel.
        Shape Local={{-70,-70},{70,-70},{70,70},{-70,70},{-40,40},{40,-40},{37,0}};
        auto Tri=[&](Point A,Point B,Point C,FColor Color,double D){
            Local.Append({A,B,C});
            Colors.Add(VentPattern::MeshColor(Color));
            Depths.Add(D);
        };
        auto Stroke=[&](Point A,Point B,double Width,FColor Color,double D){
            Point T=(B-A).GetSafeNormal();
            Point N=Point(-T.Y,T.X)*(.5*Width);
            Tri(A-N,A+N,B+N,Color,D);Tri(A-N,B+N,B-N,Color,D);
        };
        auto Edge=[&](const Shape& Loop,double W,FColor Color,double D){
            for(int I=0;I<Loop.Num();++I) Stroke(Loop[I],Loop[(I+1)%Loop.Num()],W,Color,D);
        };
        auto Fill=[&](const Shape& Loop,FColor Color,double D){
            for(int I=2;I<Loop.Num();++I) Tri(Loop[0],Loop[I-1],Loop[I],Color,D);
        };
        auto Oct=[](double R)->Shape{
            return {{-R+10,-R},{R-10,-R},{R,-R+10},{R,R-10},{R-10,R},{-R+10,R},{-R,R-10},{-R,-R+10}};
        };
        auto Disc=[](Point C,double R){
            Shape P;
            for(int I=0;I<40;++I) P.Add(C+Point(R,0).GetRotated(I*9.));
            return P;
        };
        const FColor Void(9,17,24),Steel(76,92,102),Silver(181,196,201),Blue(31,166,255),Core(135,226,255);
        const Point Circle=Local[4],Triangle=Local[5],Branch=Local[6];
        Shape Round=Disc(Circle,15),Delta;
        for(int I=0;I<3;++I) Delta.Add(Triangle+Point(19,0).GetRotated(-45.+120*I));
        Shape Spur={{12,-6},{62,-6},{62,6},{12,6}};
        auto Channel=[&](double W,FColor Color,double D){
            Stroke(Circle,Triangle,W,Color,D);
            Stroke({-2,0},Branch,W,Color,D+.005);
        };
        Fill(Oct(70),Void,0);
        Fill(Oct(68),Steel,.02);
        Edge(Oct(67),1.4,Silver,.04);
        Edge(Oct(61),.65,Void,.06);
        for(int I:{-1,1}) for(int J:{-1,1})
        {
            Point P(I*56,J*56);
            Fill(Disc(P,2.4),Void,.08);
            Stroke(P-Point(1.6,0),P+Point(1.6,0),.8,Silver,.09);
        }
        Channel(11,Silver,.11);
        Channel(8,Void,.14);
        for(const auto* Loop:{&Round,&Delta,&Spur})
        {
            Edge(*Loop,4,Silver,.17);
            Fill(*Loop,Void,.20);
            Edge(*Loop,1.4,FColor(33,47,55),.23);
        }
        const int TargetStart=Local.Num();
        Edge(Oct(69),1.4,Blue,.44);
        Channel(1.5,Blue,.46);
        for(const auto* Loop:{&Round,&Delta,&Spur})
        {
            Edge(*Loop,3.2,Blue,.48);
            Edge(*Loop,1.15,Core,.51);
        }
        for(int I=0;I<Local.Num();++I)
        {
            const Point P=Local[I];
            const Point Q(115-P.X,150+P.Y);
            if(I<FirstVertex) Goal.Add(Q);
            if(I<TargetStart) Initial.Add(Point(-115+P.X,150+P.Y));
            else TargetMesh.Add(Q);
        }
        Pose=Initial;
        Display(Pose);
    }
    Shape TargetMesh;
    void Display(const Shape& P)
    {
        if(Shown==P) return;
        Shown=P;
        Matches=Score(P,Goal);
        TArray<FVector> Vertices;
        TArray<int32> Indices;
        TArray<FColor> Tints;
        auto Append=[&](Point Q){
            const int K=Vertices.Num()/3;
            Indices.Add(Vertices.Num());
            Vertices.Add(FVector(WallX-Depths[K],Q.X,Q.Y));
            Tints.Add(Colors[K]);
        };
        for(int I=FirstVertex;I<P.Num();++I) Append(P[I]);
        for(Point Q:TargetMesh) Append(Q);
        if(Mesh->GetNumSections()) Mesh->UpdateMeshSection(0,Vertices,{}, {},Tints,{});
        else Mesh->CreateMeshSection(0,Vertices,Indices,{}, {},Tints,{},false);
    }
    void Advance(float Dt)
    {
        if(!Solved || Rise>=236. || !Lift.IsValid()) return;
        Rise=FMath::Min(236.,Rise+Dt*155.);
        Lift->SetActorLocation(FVector(400,310,115+Rise));
    }
};

