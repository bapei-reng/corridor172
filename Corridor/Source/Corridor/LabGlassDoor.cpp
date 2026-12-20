#include "LabGlassDoor.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

ALabGlassDoor::ALabGlassDoor()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("DoorOrigin")));
    Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("LeftHinge"));
    Hinge->SetupAttachment(RootComponent);
    Hinge->SetRelativeLocation(FVector(0, -60, 0));

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Glass(TEXT("/Game/Lab/M_LabClearGlass.M_LabClearGlass"));
    static ConstructorHelpers::FObjectFinder<UMaterialInterface> Frame(TEXT("/Game/Lab/M_LabFrame.M_LabFrame"));
    UStaticMesh* Mesh = Cube.Object;
    auto AddPiece = [this, Mesh](const TCHAR* Name, FVector Centre, FVector Size, bool bPane = false)
    {
        UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
        LeafParts.Add(Part);
        Part->SetupAttachment(Hinge);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetStaticMesh(Mesh);
        Part->SetMaterial(0, bPane ? Glass.Object : Frame.Object);
        Part->SetRelativeLocation(Centre);
        Part->SetRelativeScale3D(Size / 100.0);
        // The pane spans the complete leaf, so only one collider needs to rotate.
        Part->SetCollisionProfileName(bPane ? TEXT("BlockAllDynamic") : TEXT("NoCollision"));
        Part->SetGenerateOverlapEvents(false);
        Part->SetCastShadow(!bPane);
    };
    AddPiece(TEXT("Pane"), FVector(0,60,120), FVector(2,120,240), true);
    AddPiece(TEXT("HingeRail"), FVector(0,2,120), FVector(4,4,240));
    AddPiece(TEXT("LatchRail"), FVector(0,118,120), FVector(4,4,240));
    AddPiece(TEXT("TopRail"), FVector(0,60,238), FVector(4,112,4));
    AddPiece(TEXT("BottomRail"), FVector(0,60,3), FVector(4,112,6));
}

bool ALabGlassDoor::UnlockAndOpen()
{
    if (!bLocked)
    {
        return false;
    }
    bLocked = false;
    SetActorTickEnabled(true);
    return true;
}

void ALabGlassDoor::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (bLocked) return;
    Progress = FMath::Min(1.f, Progress + DeltaSeconds / FMath::Max(0.1f, OpenDuration));
    const float Swing = FMath::SmoothStep(0.f, 1.f, Progress);
    Hinge->SetRelativeRotation(FRotator(0, -90.f * Swing, 0));
    if (IsFullyOpen())
    {
        SetActorTickEnabled(false);
    }
}

void ALabGlassDoor::ResetAndLock()
{
    SetActorTickEnabled(false);
    bLocked = true;
    bShattered = false;
    Hinge->SetVisibility(true, true);
    LeafParts[0]->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
    Progress = 0.f;
    Hinge->SetRelativeRotation(FRotator::ZeroRotator);
}

bool ALabGlassDoor::Shatter()
{
    if (!bLocked || bShattered) return false;
    bLocked = false;
    bShattered = true;
    SetActorTickEnabled(false);
    Hinge->SetVisibility(false, true);
    LeafParts[0]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    return true;
}
