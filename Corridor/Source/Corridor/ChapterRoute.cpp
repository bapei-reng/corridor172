#include "ChapterRoute.h"

#include "Corridor.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

namespace ChapterOne
{
    // The guard corridor is already part of L_Hall. SkyRun owns its five segments.
    enum class EArrival { Normal, White, WithCompanion };
    struct FRoom
    {
        const TCHAR* Name;
        EArrival Arrival = EArrival::Normal;
    };

    static constexpr FRoom Rooms[] = {
        {TEXT("L_Intro")},
        {TEXT("L_LabCorridor")},
        {TEXT("L_Circuit"), EArrival::White},
        {TEXT("L_Reflection"), EArrival::White},
        {TEXT("L_Hall")},
        {TEXT("L_NegativeSpace"), EArrival::WithCompanion},
        {TEXT("L_Sequence"), EArrival::WithCompanion},
        {TEXT("L_ImpossibleBridge"), EArrival::WithCompanion},
        {TEXT("L_DualProjection"), EArrival::WithCompanion},
        {TEXT("L_MotionLift")},
        {TEXT("L_HoseObstacle")},
        {TEXT("L_RotationCenter")},
        {TEXT("L_SkyRun")}
    };

    static void Open(const UObject* Context, int32 Index, const FString& Options = FString())
    {
        const FString Map = FString(TEXT("/Game/Maps/")) + Rooms[Index].Name;
        UE_LOG(LogCorridor, Display, TEXT("Chapter 1 [%02d/%02d] %s -> %s %s"),
            Index + 1, int32(UE_ARRAY_COUNT(Rooms)), *UGameplayStatics::GetCurrentLevelName(Context),
            *Map, *Options);
        UGameplayStatics::OpenLevel(Context, FName(*Map), true, Options);
    }

    void Advance(const UObject* Context, bool bFollower)
    {
        UWorld* World = Context->GetWorld();
        if (!World || World->bIsTearingDown) return;

        FString Current = UGameplayStatics::GetCurrentLevelName(Context, true);
        if (Current == TEXT("L_Guard")) Current = TEXT("L_Hall");
        for (int32 I = 0; I + 1 < UE_ARRAY_COUNT(Rooms); ++I)
        {
            if (Current != Rooms[I].Name) continue;

            // Absolute travel resets URL options, so explicitly carry only the
            // arrival effect or the companion the player picked up in the hall.
            FString Options;
            const EArrival Arrival = Rooms[I + 1].Arrival;
            if (Arrival == EArrival::White)
                Options = TEXT("WhiteArrival");
            else if (Arrival == EArrival::WithCompanion && (bFollower || World->URL.HasOption(TEXT("Follower"))))
                Options = TEXT("Follower");

            Open(Context, I + 1, Options);
            return;
        }
    }

    void RecoverAtStation(APlayerController* Player)
    {
        // Each station has an open edge just behind the spawn. Backing up for
        // a wider shot must not strand the player below the room.
        ACharacter* Character = Player->GetCharacter();
        if (!Character || Character->GetActorLocation().Z >= -150.) return;
        TActorIterator<APlayerStart> Start(Player->GetWorld());
        if (!Start) return;
        Character->GetCharacterMovement()->StopMovementImmediately();
        Character->SetActorLocation(Start->GetActorLocation(), false, nullptr, ETeleportType::TeleportPhysics);
        Player->SetControlRotation(Start->GetActorRotation());
    }

    void FinishStation(UObject* Context)
    {
        // These two stations have a shutter against a solid wall. Give the
        // player time to see the result, then leave without crossing the wall.
        FTimerHandle Handle;
        Context->GetWorld()->GetTimerManager().SetTimer(Handle,
            FTimerDelegate::CreateWeakLambda(Context, [Context]() { Advance(Context); }), 1.8f, false);
    }

    void Restart(const UObject* Context)
    {
        Open(Context, 0);
    }
}
