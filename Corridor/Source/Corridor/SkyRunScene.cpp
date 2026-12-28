#include "SkyRunHUD.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Font.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "Fonts/CompositeFont.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

ASkyRunHUD::ASkyRunHUD()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.TickGroup=TG_PrePhysics;
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Shape(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Picture(TEXT("/Game/Lab/M_TutorialImage.M_TutorialImage"));
    Ink=Picture.Object;Cube=Shape.Object;
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Light(TEXT("/Game/Lab/M_LabGuide.M_LabGuide"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Brass(TEXT("/Game/Lab/M_AgedAmber.M_AgedAmber"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Steel(TEXT("/Game/Lab/M_LabFrame.M_LabFrame"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Bright(TEXT("/Game/Lab/M_LabDiffuser.M_LabDiffuser"));
    Paint={Light.Object,Brass.Object,Steel.Object,Bright.Object};
}

void ASkyRunHUD::BeginPlay()
{
    Super::BeginPlay();
    auto* Ch=PlayerOwner?PlayerOwner->GetCharacter():nullptr;
    if(!ensure(Ch && Cube && Ink && Paint.Num()==4)) return;
    SetActorHiddenInGame(false);
    for(int I=0;I<19;++I)
    {
        const FString Name=I<6?FString::Printf(TEXT("SkyBridge%d"),I):I==6?FString(TEXT("SkyJump")):
            I<15?FString::Printf(TEXT("SkyPlate%d"),I-7):I==18?FString(TEXT("SkyLip")):FString::Printf(TEXT("SkyCatch%d"),I-15);
        AActor* Piece=nullptr;
        for(TActorIterator<AActor> It(GetWorld());It;++It)
            if(It->ActorHasTag(FName(*Name))) {Piece=*It;break;}
        if(!ensureMsgf(Piece,TEXT("Missing %s"),*Name)) return;
        Deck.Add(Piece);Rest.Add(Piece->GetActorTransform());
    }
    TInlineComponentArray<USkeletalMeshComponent*> Body(Ch);
    for(auto* Mesh:Body) Mesh->SetHiddenInGame(true);
    if(auto* Cam=Ch->FindComponentByClass<UCameraComponent>())
    {
        Cam->AttachToComponent(Ch->GetCapsuleComponent(),FAttachmentTransformRules::KeepWorldTransform);
        Cam->SetRelativeLocationAndRotation(FVector(0,0,66),FRotator::ZeroRotator);
        Cam->SetFieldOfView(102);
    }
    Face=NewObject<UFont>(this);
    Face->FontCacheType=EFontCacheType::Runtime;
    auto& Fonts=Face->GetMutableInternalCompositeFont().DefaultTypeface.Fonts;
    Fonts.Emplace(FName("Regular"),FPaths::EngineContentDir()/TEXT("Slate/Fonts/DroidSansFallback.ttf"),
        EFontHinting::Default,EFontLoadingPolicy::LazyLoad);
    Fonts.Emplace(FName("Display"),FPaths::ProjectContentDir()/TEXT("GuideFonts/CorridorVector.ttf"),
        EFontHinting::Default,EFontLoadingPolicy::LazyLoad);
    auto* Move=Ch->GetCharacterMovement();
    OldBrake=Move->BrakingDecelerationFalling;OldAir=Move->AirControl;
    Move->AddTickPrerequisiteActor(this);
    MakeScene();
    bReady=true;
    LastReal=FPlatformTime::Seconds();
    Checkpoint(0);
    ResetRun();
    UE_LOG(LogTemp,Display,TEXT("SKY_READY speed=%.0f jump=%.0f gravity=%.0f"),Move->MaxWalkSpeed,Move->JumpZVelocity,Move->GetGravityZ());
}

UStaticMeshComponent* ASkyRunHUD::Bar(FVector A,FVector B,double Width,int Color,double H)
{
    auto* M=NewObject<UStaticMeshComponent>(this);
    M->SetMobility(EComponentMobility::Movable);
    M->SetStaticMesh(Cube);
    M->SetMaterial(0,Paint[Color]);
    M->SetCollisionProfileName(TEXT("NoCollision"));
    M->SetCastShadow(false);
    M->SetWorldLocationAndRotation((A+B)*.5,(B-A).Rotation());
    M->SetWorldScale3D(FVector((B-A).Size(),Width,H>0?H:Width)*.01);
    M->RegisterComponent();
    return M;
}

void ASkyRunHUD::Reveal(int First,int Count,bool Show)
{
    for(int I=First;I<First+Count;++I)
    {
        Deck[I]->SetActorEnableCollision(Show);
        Deck[I]->GetRootComponent()->SetVisibility(Show,true);
    }
}
void ASkyRunHUD::MakeScene()
{
    using namespace SkyRun;
    for(int I=0;I<19;++I)
    {
        auto* Parent=Deck[I]->GetRootComponent();
        const auto& T=Rest[I];
        const double L=T.GetScale3D().X*50,W=T.GetScale3D().Y*50;
        auto Edge=[&](FVector A,FVector B,double Width,int Color)
        {
            auto* Part=Bar(T.TransformPositionNoScale(A),T.TransformPositionNoScale(B),Width,Color);
            Part->AttachToComponent(Parent,FAttachmentTransformRules::KeepWorldTransform);
            return Part;
        };
        for(int Side:{-1,1})
        {
            const double Y=Side*(W-8);
            Edge({-L,Y,12},{L,Y,12},4,0);
            Edge({-L,Y,0},{L,Y,0},11,2);
            Edge({L-15,Y-Side*24,12},{L-3,Y,12},5,1);
        }
        if(I==6 || I==18)
        {
            for(int X:{24,38}) Edge({L-X,-W+12,13},{L-X,W-12,13},5,1);
        }
        if(I>=7 && I<15)
        {
            Lamps.Add(Edge({-L+4,-W,12},{-L+4,W,12},5,2));
            for(int S:{-1,1}) Tiles.Add(Edge({-L+14,S*(W-18),12},{-L+22,S*(W-18),12},8,1));
        }
    }
    Reveal(0,19,false);
    // Aim marks at each observation site. Four corners leave the route unobscured.
    for(int J=0;J<5;++J)
    {
        const FVector P=Sight[J]-FVector(0,0,160);
        for(int X:{-1,1}) for(int Y:{-1,1})
        {
            const FVector A=P+FVector(X*55,Y*55,0);
            Bar(A,A-FVector(28*X,0,0),3,0);
            Bar(A,A-FVector(0,28*Y,0),3,0);
        }
    }
    for(int I=0;I<11;++I)
    {
        const double X=480-I*50;
        Bar({X,2110,-858},{X-25,2110,-858},6,0,2);
    }
    for(int X:{-62,-78}) Bar({double(X),2020,-858},{double(X),2200,-858},6,1,2);
    for(int J=0;J<2;++J)
    {
        const double X=J?-1866:1036, Z=J?460:-300;
        const double A=J?-505:-960,B=J?-1090:-200;
        // A solid guide on the run-up lets players hug the rail before jumping.
        // Its inner face continues the wall at precisely the capsule tangent.
        const double Dir=J?-1.:1.,Lane=X-36*Dir,Edge=J?-400.:-1080.;
        const double Start=Edge-425*Dir,Side=X+10*Dir;
        auto* GuideWall=Bar({Side,Start,Z-13},{Side,Edge,Z-13},12,2,134);
        GuideWall->SetCollisionProfileName(TEXT("BlockAllDynamic"));
        GuideWall->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
        Bar({Side,Start,Z+55},{Side,Edge,Z+55},10,0,3);
        for(int I=0;I<8;++I)
        {
            const double Y=Start+Dir*50*I;
            Bar({Lane,Y,Z-78},{Lane,Y+27*Dir,Z-78},7,0,2);
        }
        for(int K:{20,36})
        {
            const double Y=Edge-K*Dir;
            Bar({Lane-36,Y,Z-78},{Lane+36,Y,Z-78},6,1,2);
            const double KickY=(J?-1050.:-260.)+Dir*(K-28);
            Bar({X-2*Dir,KickY,Z},{X-2*Dir,KickY,Z+160},9,1);
        }
        for(double H:{0.,150.}) Rails.Add(Bar({X,A,Z+H},{X,B,Z+H},7,0));
        for(int K=0;K<12;++K)
        {
            const double Y=FMath::Lerp(A,B,(K+.5)/12.);
            Rails.Add(Bar({X,Y-12,Z+40},{X,Y+12,Z+110},7,K>=9?3:0));
        }
    }
    for(auto& M:Rails) M->SetVisibility(false);
    // Three physical arcs along the sight rays plus a keyed fourth sector.
    auto Rim=[](double A){return Ring+FVector(204*FMath::Cos(A),0,204*FMath::Sin(A));};
    for(int I=0;I<64;++I)
    {
        const FVector A=Rim(I*PI/32),B=Rim((I+1)*PI/32);
        auto* Segment=Bar(A,B,28,2);
        Segment->SetCollisionProfileName(TEXT("BlockAllDynamic"));
        Segment->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
        // Keep the actual missing arc open until the last piece is seated.
        if(I<16)
        {
            Segment->SetVisibility(false);
            Segment->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        }
        Bands.Add(Segment);
        if(I>=16)
        {
            const double K=(SkyRun::Layers[I/16-1]-Sight[4].Y)/(Ring.Y-Sight[4].Y);
            auto* Arc=Bar(FMath::Lerp(Sight[4],A,K),FMath::Lerp(Sight[4],B,K),10*K,0);
            Arc->SetVisibility(false);Arcs.Add(Arc);
        }
    }
    // Shaft lights reach the exit in sequence after a successful landing.
    for(int I=0;I<20;++I)
    {
        const FVector P(-2520,-2100+I*230,-1360+I*114);
        Fragments.Add(Bar(P,P+FVector(0,170,0),8,2));
    }
    for(int I=0;I<12;++I) Fragments.Add(Bar({0,0,0},{28,0,0},7,I%3?1:3));
    for(int I=0;I<2;++I)
    {
        TArray<FColor> Pixels;
        Pixels.Init(FColor::Black,128*128);
        auto* T=UTexture2D::CreateTransient(128,128,PF_B8G8R8A8,NAME_None,
            TConstArrayView64<uint8>(reinterpret_cast<const uint8*>(Pixels.GetData()),128*128*4));
        T->SRGB=true;T->Filter=TF_Nearest;T->AddressX=T->AddressY=TA_Clamp;T->UpdateResource();
        Prints.Add(T);
        auto* Mesh=NewObject<UProceduralMeshComponent>(this);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetCastShadow(false);
        Mesh->RegisterComponent();
        auto* Surface=UMaterialInstanceDynamic::Create(Ink,this);
        Surface->SetTextureParameterValue(TEXT("Snapshot"),T);
        Mesh->SetMaterial(0,Surface);
        Mesh->CreateMeshSection(0,{{0,-.5,.5},{0,.5,.5},{0,.5,-.5},{0,-.5,-.5}},
            {0,1,2,0,2,3},{},{{0,0},{1,0},{1,1},{0,1}},{},{},false);
        Panels.Add(Mesh);
    }
}
void ASkyRunHUD::UpdateWorld(float Dt)
{
    Sim+=Dt;
    for(int I=0;I<12;++I)
    {
        auto* Part=Fragments[20+I].Get();
        const double T=FMath::Frac(Sim*.39+I/12.);
        const FVector Base=Stage==3?FVector(-720,2280,-770):FVector(-740,-940,-435);
        Part->SetWorldLocationAndRotation(Base+FVector(395*FMath::Sin(2*I+T),195*FMath::Cos(4*I+T),265*T-840*T*T),
            FRotator(T*410,I*37,T*535));
    }
    if(bDone) for(int I=0;I<20;++I) if(Stable>.2+I*.065) Fragments[I]->SetMaterial(0,Paint[0]);
    if(!bRace) return;
    const auto P=PlayerOwner->GetCharacter()->GetActorLocation();
    for(int I=0;I<8;++I)
    {
        const int D=I+7;
        if(Age[I]<0)
        {
            if(Stage!=2 || P.Y<620+160*I || FMath::Abs(P.X-600)>172) continue;
            Age[I]=0;
        }
        if(Age[I]>=2) continue;
        const double Prev=Age[I];Age[I]+=Dt;
        if(Prev<.55 && Age[I]>=.55) Lamps[I]->SetMaterial(0,Paint[3]);
        if(Prev<.8 && Age[I]>=.8) Deck[D]->SetActorEnableCollision(false);
        if(Age[I]>.30 && Age[I]<.83)
        {
            const double T=(Age[I]-.3)*2;
            for(int J=0;J<2;++J)
                Tiles[I*2+J]->SetRelativeLocation(FVector(-39,J?43:-43,50+400*T*(1-T)));
        }
        if(Age[I]>.8 && Prev<2.0)
        {
            const double T=FMath::Min(Age[I]-.8,1.15);
            Deck[D]->SetActorLocationAndRotation(Rest[D].GetLocation()-FVector(0,0,825*T*T),
                Rest[D].Rotator()+FRotator(-96*T,0,25*T));
        }
    }
}
void ASkyRunHUD::Upload(int Index,const TArray<FColor>& Image)
{
    if(!FApp::CanEverRender()) return;
    static FUpdateTextureRegion2D Region(0,0,0,0,128,128);
    uint8* Bytes=static_cast<uint8*>(FMemory::Malloc(128*128*4));
    FMemory::Memcpy(Bytes,Image.GetData(),128*128*4);
    Prints[Index]->UpdateTextureRegions(0,1,&Region,128*4,4,Bytes,
        [](uint8* Data,const FUpdateTextureRegion2D*){FMemory::Free(Data);});
}
