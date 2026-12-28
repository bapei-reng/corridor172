#include "SpectrumStereo.h"
#include "Engine/StaticMesh.h"
#include "StaticMeshResources.h"
#if WITH_EDITOR
#include "TextureCompiler.h"
#include "StaticMeshCompiler.h"
#endif

namespace
{
UTexture2D* StereoTexture(const TArray<FColor>& Data)
{
    auto* T=UTexture2D::CreateTransient(FSpectrumStereo::W,FSpectrumStereo::H,PF_B8G8R8A8,
        NAME_None,TConstArrayView64<uint8>(reinterpret_cast<const uint8*>(Data.GetData()),Data.Num()*4));
    T->SRGB=true;
    T->Filter=TF_Bilinear;
    T->AddressX=T->AddressY=TA_Clamp;
    T->UpdateResource();
    return T;
}
int Difference(FColor A,FColor B)
{
    return (FMath::Abs(int(A.R)-B.R)+FMath::Abs(int(A.G)-B.G)+FMath::Abs(int(A.B)-B.B))/3;
}
}

// Orthographic depth buffer of the actual toy, looking along its thin Y axis.
bool FSpectrumStereo::Make(int Id,UStaticMesh* Model,UTexture2D* Flow)
{
    if(!Model || !Flow) return false;
#if WITH_EDITOR
    FStaticMeshCompilingManager::Get().FinishCompilation({Model});
    FTextureCompilingManager::Get().FinishCompilation({Flow});
#endif
    auto* Render=Model->GetRenderData();
    auto* Source=Flow->GetPlatformData();
    if(!Render || !Render->LODResources.Num() || !Source || !Source->Mips.Num() ||
        Source->PixelFormat!=PF_B8G8R8A8) return false;
    const auto& LOD=Render->LODResources[0];
    const auto& Vertices=LOD.VertexBuffers.PositionVertexBuffer;
    const auto Indices=LOD.IndexBuffer.GetArrayView();
    const auto Bounds=Model->GetBounds();
    const double Zoom=H*.76/(2.*FMath::Max(Bounds.BoxExtent.X,Bounds.BoxExtent.Z));
    FPlate& Plate=Plates[Id];
    Plate.Relief.SetNumZeroed(W*H);
    TArray<FVector> Projected;
    Projected.Reserve(Vertices.GetNumVertices());
    for(uint32 J=0;J<Vertices.GetNumVertices();++J)
    {
        const FVector P=FVector(Vertices.VertexPosition(J))-Bounds.Origin;
        Projected.Emplace(W*.5+P.X*Zoom,H*.5-P.Z*Zoom,
            FMath::Clamp(127.-125.*P.Y/FMath::Max(1.,Bounds.BoxExtent.Y),1.,255.));
    }
    for(int K=0;K+2<Indices.Num();K+=3)
    {
        const FVector A=Projected[Indices[K]],B=Projected[Indices[K+1]],C=Projected[Indices[K+2]];
        const FVector AB=B-A,AC=C-A;
        const double Det=AB.X*AC.Y-AB.Y*AC.X;
        if(FMath::Abs(Det)<1.e-7) continue;
        const int X0=FMath::Max(0,FMath::CeilToInt(FMath::Min3(A.X,B.X,C.X)));
        const int X1=FMath::Min(W-1,FMath::FloorToInt(FMath::Max3(A.X,B.X,C.X)));
        const int Y0=FMath::Max(0,FMath::CeilToInt(FMath::Min3(A.Y,B.Y,C.Y)));
        const int Y1=FMath::Min(H-1,FMath::FloorToInt(FMath::Max3(A.Y,B.Y,C.Y)));
        for(int Y=Y0;Y<=Y1;++Y) for(int X=X0;X<=X1;++X)
        {
            const double S=((X-A.X)*AC.Y-(Y-A.Y)*AC.X)/Det;
            const double T=((Y-A.Y)*AB.X-(X-A.X)*AB.Y)/Det;
            if(S<-.00001 || T<-.00001 || S+T>1.00001) continue;
            uint8& Depth=Plate.Relief[Y*W+X];
            Depth=FMath::Max(Depth,uint8(FMath::Clamp(FMath::RoundToInt(A.Z+S*AB.Z+T*AC.Z),1,255)));
        }
    }
    // A horizontal correspondence links identical texels. Shorter separation
    // brings a point forward in parallel viewing. Different crops avoid reusing
    // a visible seam across the three exhibits.
    const int Period=Id==0?86:Id==1?102:74;
    auto& Mip=Source->Mips[0];
    if(Mip.BulkData.GetBulkDataSize()<int64(Mip.SizeX)*Mip.SizeY*4) return false;
    const FColor* Seed=static_cast<const FColor*>(Mip.BulkData.LockReadOnly());
    if(!Seed){Mip.BulkData.Unlock();return false;}
    Plate.Pixels.SetNumUninitialized(W*H);
    for(int Y=0;Y<H;++Y)
    {
        FColor* Row=Plate.Pixels.GetData()+Y*W;
        const int V=(Y*2+Id*107)%Mip.SizeY;
        for(int X=0;X<Period;++X)
        {
            const int U=(X*2+Id*312+FMath::RoundToInt(10.*FMath::Sin(Y*.061))+48)%Mip.SizeX;
            Row[X]=Seed[V*Mip.SizeX+U];
            Row[X].A=255;
        }
        for(int X=Period;X<W;++X)
        {
            const int Depth=Plate.Relief[Y*W+X-Period/2];
            const int Disparity=Depth?4+(Depth*7+127)/255:0;
            Row[X]=Row[X-Period+Disparity];
        }
    }
    Mip.BulkData.Unlock();
    Plate.Picture.Reset(StereoTexture(Plate.Pixels));
    return Plate.Picture.IsValid();
}

void FSpectrumStereo::Rebuild(int Delta)
{
    const FPlate& P=Plates[Active];
    const int Magnitude=FMath::Abs(Delta);
    // Snap only if the actual upper background rows agree. No answer offset
    // is passed to the solver, and zero displacement never earns a match.
    for(int D=FMath::Max(8,Magnitude-3);D<=Magnitude+3;++D)
    {
        int Noise=0;
        for(int Y=7;Y<39;Y+=7) for(int X=180;X<760;X+=9)
            Noise+=Difference(P.Pixels[Y*W+X],P.Pixels[Y*W+X+D]);
        if(!Noise){Delta=Delta<0?-D:D;break;}
    }
    if(Shift==Delta) return;
    Shift=Delta; IoU=0.; Pulse=.14f;
    if(!Delta) return;
    const int S=FMath::Abs(Shift);
    Out.SetNumUninitialized(W*H);
    // Integral of the actual difference image. A small neighbourhood closes
    // coincident speckles without filling the gap between boomerang blades.
    const int Stride=W+1;
    Energy.SetNumZeroed(Stride*(H+1));
    for(int Y=0;Y<H;++Y)
    {
        int Sum=0;
        for(int X=0;X<W;++X)
        {
            const int A=X-S/2,B=A+S;
            if(A>=0 && B<W) Sum+=Difference(P.Pixels[W*Y+A],P.Pixels[W*Y+B]);
            Energy[(Y+1)*Stride+X+1]=Sum+Energy[Y*Stride+X+1];
        }
    }
    int UnionCount=0,Overlap=0;
    for(int Y=0;Y<H;++Y)
    {
        const int T=FMath::Max(0,Y-2)*Stride,B=FMath::Min(H,Y+3)*Stride;
        for(int X=0;X<W;++X)
        {
            const int L=FMath::Max(0,X-2),R=FMath::Min(W,X+3);
            const int Mean=(Energy[B+R]-Energy[T+R]-Energy[B+L]+Energy[T+L])/25;
            const int I=Y*W+X;
            const bool Lit=Mean>9,Target=P.Relief[I]>0;
            UnionCount+=Lit||Target;Overlap+=Lit&&Target;
            const int Value=FMath::Min(255,Mean*3);
            Out[I]=FColor(Value*3/5,7+Value*24/25,14+Value*23/25);
        }
    }
    IoU=UnionCount?double(Overlap)/UnionCount:0.;
    if(!Preview.IsValid()) Preview.Reset(StereoTexture(Out));
    else
    {
        static FUpdateTextureRegion2D Area(0,0,0,0,W,H);
        auto* Bytes=static_cast<uint8*>(FMemory::Malloc(W*H*4));
        FMemory::Memcpy(Bytes,Out.GetData(),W*H*4);
        Preview->UpdateTextureRegions(0,1,&Area,W*4,4,Bytes,[](uint8* Data,const FUpdateTextureRegion2D*){FMemory::Free(Data);});
    }
}
void FSpectrumStereo::Begin(int Id)
{
    VisorTime=Pulse=0.f;
    Active=Id; Dragging=false; History.Reset(); Shift=0;IoU=0;
    Rebuild(Plates[Id].Saved);
}
void FSpectrumStereo::Save(int Previous)
{
    if(History.Num()>=80) History.RemoveAt(0);
    History.Add(Previous);
}
void FSpectrumStereo::Press(double X)
{
    Anchor=X; Start=Shift; Dragging=true;
}
void FSpectrumStereo::Move(double X)
{
    if(Dragging) Rebuild(FMath::Clamp(Start+FMath::RoundToInt(X-Anchor),-Limit,Limit));
}
void FSpectrumStereo::Release(double X)
{
    if(!Dragging) return;
    Move(X); Dragging=false;
    if(Start!=Shift) Save(Start);
}
void FSpectrumStereo::Reset()
{
    if(!Dragging && Shift){Save(Shift);Rebuild(0);}
}
void FSpectrumStereo::Undo()
{
    if(!Dragging && History.Num()) Rebuild(History.Pop());
}
bool FSpectrumStereo::Finish(bool Commit)
{
    FPlate& P=Plates[Active];
    const bool Attempt=Commit && Shift && !Dragging;
    const bool Pass=Attempt && Solved();
    if(Attempt)
    {
        P.Saved=Pass?0:Shift;
        P.Remaining=Pass?0.:10.;
        P.Misses=Pass?0:P.Misses+1;
        UE_LOG(LogTemp,Display,TEXT("STEREO_APPLY id=%d dx=%d IoU=%.4f pass=%d"),Active,Shift,IoU,Pass);
    }
    Active=-1;
    Dragging=false;
    return Pass;
}
void FSpectrumStereo::Tick(double Dt)
{
    for(auto& P:Plates)
        if(P.Remaining>0 && (P.Remaining=FMath::Max(0.,P.Remaining-Dt))<=0) P.Saved=0;
}
