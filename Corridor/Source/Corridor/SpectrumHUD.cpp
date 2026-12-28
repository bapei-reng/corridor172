#include "SpectrumHUD.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Font.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "Fonts/CompositeFont.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

ASpectrumHUD::ASpectrumHUD()
{
    using namespace Spectrum;
    PrimaryActorTick.bCanEverTick=true;
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Print(TEXT("/Game/Lab/M_TutorialImage.M_TutorialImage"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Frame(TEXT("/Game/Lab/M_LabSatinSteel.M_LabSatinSteel"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Unit(TEXT("/Engine/BasicShapes/Cube.Cube"));
    ImageMaterial=Print.Object; FrameMaterial=Frame.Object; Cube=Unit.Object;
}

UTexture2D* ASpectrumHUD::Texture(const Spectrum::FSpectrumImage& Image)
{
    using namespace Spectrum;
    UTexture2D* T=UTexture2D::CreateTransient(RasterSize,RasterSize,PF_B8G8R8A8,NAME_None,
        TConstArrayView64<uint8>(reinterpret_cast<const uint8*>(Image.GetData()),SpectrumPixelCount*4));
    T->SRGB=true;
    T->Filter=TF_Nearest;
    T->AddressX=T->AddressY=TA_Clamp;
    T->UpdateResource();
    return T;
}
void ASpectrumHUD::Upload(int Index,const Spectrum::FSpectrumImage& Image)
{
    using namespace Spectrum;
    if(!Prints[Index]) {Prints[Index]=Texture(Image);return;}
    static FUpdateTextureRegion2D Region(0,0,0,0,RasterSize,RasterSize);
    uint8* Bytes=static_cast<uint8*>(FMemory::Malloc(SpectrumPixelCount*4));
    FMemory::Memcpy(Bytes,Image.GetData(),SpectrumPixelCount*4);
    Prints[Index]->UpdateTextureRegions(0,1,&Region,RasterSize*4,4,Bytes,
        [](uint8* Data,const FUpdateTextureRegion2D*){FMemory::Free(Data);});
}
UProceduralMeshComponent* ASpectrumHUD::Screen(FVector Center,double Size,int Index,bool Back)
{
    using namespace Spectrum;
    auto* Panel=NewObject<UProceduralMeshComponent>(this);
    Panel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Panel->SetCastShadow(false);
    Panel->RegisterComponent();
    const FVector R(0,Back?-Size*.5:Size*.5,0),H(0,0,Size*.5);
    auto* Surface=UMaterialInstanceDynamic::Create(ImageMaterial,this);
    Surface->SetTextureParameterValue(TEXT("Snapshot"),Prints[Index]);
    Panel->SetMaterial(0,Surface);
    Panel->CreateMeshSection(0,{Center-R+H,Center+R+H,Center+R-H,Center-R-H},
        {0,1,2,0,2,3},{},{{0,0},{1,0},{1,1},{0,1}},{},{},false);
    return Panel;
}
void ASpectrumHUD::BeginPlay()
{
    using namespace Spectrum;
    Super::BeginPlay();
    Gates.SetNum(6);
    for(TActorIterator<AActor> It(GetWorld());It;++It)
        for(int I=0;I<6;++I)
            if(It->ActorHasTag(FName(*FString::Printf(TEXT("SpectrumGate%d"),I)))) Gates[I]=*It;
    for(const auto& Gate : Gates) if(!ensure(Gate)) return;
    if(!ensure(PlayerOwner && ImageMaterial && FrameMaterial && Cube)) return;
    SetActorHiddenInGame(false);
    if(auto* Pawn=PlayerOwner->GetCharacter())
    {
        Radius=Pawn->GetCapsuleComponent()->GetScaledCapsuleRadius();
        HalfHeight=Pawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        TInlineComponentArray<USkeletalMeshComponent*> Body(Pawn);
        for(auto* Part:Body) Part->SetHiddenInGame(true);
    }
    Face=NewObject<UFont>(this);
    Face->FontCacheType=EFontCacheType::Runtime;
    for(const TCHAR* Weight:{TEXT("Medium"),TEXT("Bold")})
        Face->GetMutableInternalCompositeFont().DefaultTypeface.Fonts.Emplace(FName(Weight),
            FPaths::ProjectContentDir()/FString::Printf(TEXT("GuideFonts/NotoSC-%s.ttf"),Weight),
            EFontHinting::Default,EFontLoadingPolicy::LazyLoad);
    Face->GetMutableInternalCompositeFont().DefaultTypeface.Fonts.Emplace(FName(TEXT("Vector")),
        FPaths::ProjectContentDir()/TEXT("GuideFonts/CorridorVector.ttf"),EFontHinting::Default,EFontLoadingPolicy::LazyLoad);
    auto Beacon=[this](float Reach)
    {
        auto* Lamp=NewObject<UPointLightComponent>(this);
        Lamp->SetMobility(EComponentMobility::Movable);
        Lamp->SetCastShadows(false);
        Lamp->SetAttenuationRadius(Reach);
        Lamp->SetVisibility(false);
        Lamp->RegisterComponent();
        return Lamp;
    };
    for(int I=0;I<4;++I) Beacons.Add(Beacon(140));
    ReturnPulse=Beacon(225);
    ReturnPulse->SetIntensity(2600.f);
    ReturnPulse->SetLightColor(FLinearColor(.01f,.77f,1.f));
    Prints.SetNum(18);Screens.SetNum(14);
    for(int I=0;I<7;++I)
    {
        FSpectrumImage Data; FMask Shape;
        Sample(I,FVector(4670,140,162),Data,Shape);
        if(I!=3)
        {
            const int K=I==2?1:I;
            if(I!=2) Upload(K,Data);
            Screens[I]=Screen(FVector(SourceX(I),-229,155),220,K,I==2);
        }
        Data.Init(FColor(10,20,31),SpectrumPixelCount);
        Upload(I+7,Data);
        Screens[I+7]=Screen(FVector(GateX(I)-10,60,128),256,I+7);
        Screens[I+7]->SetVisibility(false);
    }
    Street.Build(this,PlayerOwner,ImageMaterial,FrameMaterial,Cube);
    bReady=true;
    BeginStep();
}
void ASpectrumHUD::BeginStep()
{
    using namespace Spectrum;
    bLive=bWaiting=bSavedDrag=false;
    Edit=LiveEdit=FEdit::Default(Step);
    Remaining=NoticeEnd=0;
    Eye=PlayerOwner->PlayerCameraManager->GetCameraLocation();
    Sample(Step,Eye,Source,Goal);
    Original=Source;
    ReturnPulse->SetVisibility(Step==2 || Step==3);
    Screens[Step+7]->SetVisibility(true);
    Refresh();
    UE_LOG(LogTemp,Display,TEXT("Spectrum step %d active"),Step);
}

void ASpectrumHUD::Refresh()
{
    using namespace Spectrum;
    FSpectrumImage View,Output,Ink;
    Extract(Source,Edit,Mask,&View);
    Inspect(Source,Edit.Channel,View);
    Result=Evaluate(Step,Goal,Mask,Edit,Radius,HalfHeight);
    Output.SetNumUninitialized(SpectrumPixelCount);Ink.SetNumUninitialized(SpectrumPixelCount);
    const bool Project=Edit.bPlaced && (bEdit || Remaining>0);
    for(int Y=0;Y<RasterSize;++Y) for(int X=0;X<RasterSize;++X)
    {
        const int I=Y*RasterSize+X;
        Ink[I]=Mask[I]?FColor::White:FColor::Black;
        const bool A=Goal[I]!=0,B=Result.Pixels[I]!=0;
        const bool Edge=A && (X==0||X==RasterSize-1||Y==0||Y==RasterSize-1||!Goal[I-1]||!Goal[I+1]||!Goal[I-RasterSize]||!Goal[I+RasterSize]);
        FColor C=(X%16==0||Y%16==0)?FColor(31,49,63):FColor(15,28,40);
        if(A) C=Edge?FColor(75,216,254):FColor(28,61,79);
        if(Project)
        {
            if(A && B) C=Edge?FColor(78,239,255):FColor(218,247,255);
            if(!A && B) C=(X+Y)%7<3?FColor(246,95,24):FColor(153,47,17);
            if(A && !B && (X-Y)%7==0) C=FColor(32,137,214);
        }
        Output[I]=C;
    }
    // The same binary pixels feed the sensor outlines, score and physical opening.
    int SensorIndex=0;
    if(Light(Step))
        for(auto Sensor:Sensors(Step))
        {
            const int X=Sensor.X,Y=Sensor.Y;
            const bool On=Project && SensorOn(Sensor,Result.Pixels);
            auto* Lamp=Beacons[SensorIndex++].Get();
            Lamp->SetWorldLocation(FVector(GateX(Step)-34,60+2*X-127,255-2*Y));
            Lamp->SetLightColor(Sensor.Forbidden?FLinearColor(1.f,.05f,.01f):FLinearColor(.15f,.74f,1.f));
            Lamp->SetIntensity(1450.f);
            Lamp->SetVisibility(On);
            for(int A=-8;A<=8;++A) for(int B=-8;B<=8;++B)
            {
                const int D=A*A+B*B;
                if(Sensor.Forbidden?(FMath::Abs(FMath::Abs(A)-FMath::Abs(B))<=1 && D<=64):(D>=34 && D<=56))
                    Output[(Y+B)*RasterSize+X+A]=On?(Sensor.Forbidden?FColor(255,44,13):FColor(255,210,65)):FColor(124,149,166);
            }
        }
    const int K=Step==2||Step==3?1:Step;
    if(!bEdit && Remaining>0 && Step==6)
    {
        FMask Temp;
        Sample(Step,Eye,Original,Temp);
    }
    if(!bEdit && Remaining>0 && bLive)
    {
        if(LiveEdit.Channel==3) Transform(Original,LiveEdit,View);
        else Inspect(Original,LiveEdit.Channel,View);
    }
    Upload(K,(bLive||bEdit)?View:Original);
    Upload(7+Step,Output);
    if(bEdit)
    {
        Upload(14,Original);Upload(15,View);Upload(16,Ink);Upload(17,Output);
    }
}

void ASpectrumHUD::BuildOpening()
{
    using namespace Spectrum;
    ReturnPulse->SetVisibility(false);
    Screens[Step+7]->SetVisibility(false);
    auto* Gate=Gates[Bay(Step)].Get();
    CastChecked<UStaticMeshComponent>(Gate->GetRootComponent())->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Gate->SetActorEnableCollision(false);
    Gate->SetActorHiddenInGame(true);
    // Merge identical scanline runs. Every opaque cell becomes part of a solid jamb.
    if(Door(Step))
    {
        AActor* Surround=GetWorld()->SpawnActor<AActor>();
        TArray<uint8> Used=Result.Pixels;
        for(int Y=0;Y<RasterSize;++Y) for(int X=0;X<RasterSize;++X)
        {
            if(Used[Y*RasterSize+X]) continue;
            int End=X+1,Bottom=Y;
            while(End<RasterSize && !Used[Y*RasterSize+End]) ++End;
            while(Bottom<RasterSize)
            {
                int K=X;
                while(K<End && !Used[Bottom*RasterSize+K]) ++K;
                if(K<End) break;
                for(K=X;K<End;++K) Used[Bottom*RasterSize+K]=1;
                ++Bottom;
            }
            auto* Solid=NewObject<UStaticMeshComponent>(Surround);
            Solid->SetStaticMesh(Cube);
            Solid->SetMaterial(0,FrameMaterial);
            Solid->SetWorldLocation(FVector(GateX(Step),60+X+End-RasterSize,2*RasterSize-Y-Bottom));
            Solid->SetWorldScale3D(FVector(.16,(End-X)*.02,(Bottom-Y)*.02));
            Solid->SetCollisionProfileName(TEXT("BlockAllDynamic"));
            Solid->RegisterComponent();
        }
    }
    else
        Screen(FVector(GateX(Step)-13,298,159),142,7+Step);
}

void ASpectrumHUD::Tick(float Dt)
{
    using namespace Spectrum;
    Super::Tick(Dt);
    if(!bReady || bEdit || !PlayerOwner || !PlayerOwner->GetPawn()) return;
    Street.Update(Dt);
    if(bDone) return;
    const FVector Pos=PlayerOwner->GetPawn()->GetActorLocation();
    if(ReturnPulse->IsVisible())
    {
        const double Phase=FMath::Frac(GetWorld()->GetTimeSeconds()*.37);
        ReturnPulse->SetWorldLocation(FVector(2620-740*Phase,-80-148*Phase,38));
    }
    if(bWaiting)
    {
        if(Pos.X>GateX(Step)+55)
        {
            if(Step==6)
            {
                bDone=true;
                UE_LOG(LogTemp,Display,TEXT("SPECTRUM_COMPLETE"));
            }
            else {++Step;BeginStep();}
        }
        return;
    }
    if(Remaining>0)
    {
        Remaining=FMath::Max(0.,Remaining-Dt);
        if(Remaining==0)
        {
            Edit=LiveEdit; Edit.bPlaced=false;
            bSavedDrag=false;
            if(Step==6){Sample(Step,Eye,Source,Goal);Original=Source;}
            Refresh();
        }
    }
    if(Step==6)
    {
        const FVector Now=PlayerOwner->PlayerCameraManager->GetCameraLocation();
        if(!Now.Equals(Eye,.25))
        {
            Eye=Now;
            if(Remaining==0)
            {
                Sample(Step,Eye,Source,Goal);
                Original=Source;
                Refresh();
            }
            else
            {
                FSpectrumImage Next;FMask Tmp;
                Sample(Step,Eye,Next,Tmp);
                if(bLive)
                {
                    FSpectrumImage View;
                    if(LiveEdit.Channel==3) Transform(Next,LiveEdit,View);
                    else Inspect(Next,LiveEdit.Channel,View);
                    Upload(6,View);
                }
                else Upload(6,Next);
            }
        }
    }
}
