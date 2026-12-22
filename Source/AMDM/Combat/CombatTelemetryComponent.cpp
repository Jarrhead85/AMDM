#include "Combat/CombatTelemetryComponent.h"

#include "AMDM.h"
#include "Combat/GlaiveWeaponComponent.h"
#include "Combat/CombatLabAnimInstance.h"
#include "Combat/WeaponContactComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

UCombatTelemetryComponent::UCombatTelemetryComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
}

void UCombatTelemetryComponent::RecordMouseDelta(const FVector2D& Delta, bool bRoutedToWeapon)
{
    Snapshot.RawMouseDelta = Delta;
    Snapshot.bMouseDeltaRoutedToWeapon = bRoutedToWeapon;
}

void UCombatTelemetryComponent::SetTrackedWeapon(USceneComponent* InPivot, UStaticMeshComponent* InBlade)
{
    TrackedPivot = InPivot;
    TrackedBlade = InBlade;
}

void UCombatTelemetryComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
    Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

    AActor* Owner = GetOwner();
    UCombatInputComponent* Input = Owner ? Owner->FindComponentByClass<UCombatInputComponent>() : nullptr;
    UCombatStateComponent* State = Owner ? Owner->FindComponentByClass<UCombatStateComponent>() : nullptr;
    UWeaponContactComponent* Contacts = Owner ? Owner->FindComponentByClass<UWeaponContactComponent>() : nullptr;
    if (!Input || !State)
    {
        return;
    }

    Snapshot.NormalizedGestureDelta = Input->LastInputDelta();
    Snapshot.AccumulatedGesture = Input->GestureDisplacement();
    Snapshot.Context = Input->Owner();
    Snapshot.PreviewYaw = FMath::RadiansToDegrees(FMath::Atan2(Input->PreviewVector().Y, Input->PreviewVector().X));
    Snapshot.Amplitude = Input->LastAmplitude();
    Snapshot.Phase = State->Phase();
    Snapshot.PhaseProgress = State->PhaseProgress();
    Snapshot.FrameTimeMs = DeltaTime > 0.0f ? static_cast<double>(DeltaTime) * 1000.0 : 0.0;
    Snapshot.FPS = DeltaTime > 0.0f ? 1.0 / static_cast<double>(DeltaTime) : 0.0;

    UGlaiveWeaponComponent* Weapon = Owner->FindComponentByClass<UGlaiveWeaponComponent>();
    if (Weapon)
    {
        Snapshot.TargetBladeTransform = Weapon->GetTargetBladeTransform();
        Snapshot.ActualBladeTransform = Weapon->GetActualBladeTransform();
        if (USkeletalMeshComponent* Mesh = Owner->FindComponentByClass<USkeletalMeshComponent>())
        {
            if (UCombatLabAnimInstance* Anim = Cast<UCombatLabAnimInstance>(Mesh->GetAnimInstance()))
            {
                Snapshot.PrimaryHandGapCm = FVector::Distance(Anim->RightHandTarget,
                    Mesh->GetBoneLocation(TEXT("hand_r"), EBoneSpaces::WorldSpace));
                Snapshot.SecondaryHandGapCm = FVector::Distance(Anim->LeftHandTarget,
                    Mesh->GetBoneLocation(TEXT("hand_l"), EBoneSpaces::WorldSpace));
            }
        }
    }
    else if (TrackedPivot.IsValid() && TrackedBlade.IsValid())
    {
        const FTransform RelativeBlade(
            TrackedBlade->GetRelativeRotation(),
            TrackedBlade->GetRelativeLocation(),
            TrackedBlade->GetRelativeScale3D());
        Snapshot.TargetBladeTransform = RelativeBlade * TrackedPivot->GetComponentTransform();
        Snapshot.ActualBladeTransform = TrackedBlade->GetComponentTransform();
    }

    if (GEngine && GetWorld() && GetWorld()->IsGameWorld())
    {
        const FRotator TargetRotation = Snapshot.TargetBladeTransform.GetRotation().Rotator();
        const FRotator ActualRotation = Snapshot.ActualBladeTransform.GetRotation().Rotator();
        const FString TargetText = FString::Printf(TEXT("%.1f,%.1f,%.1f | %.1f,%.1f,%.1f"),
            Snapshot.TargetBladeTransform.GetLocation().X, Snapshot.TargetBladeTransform.GetLocation().Y, Snapshot.TargetBladeTransform.GetLocation().Z,
            TargetRotation.Pitch, TargetRotation.Yaw, TargetRotation.Roll);
        const FString ActualText = FString::Printf(TEXT("%.1f,%.1f,%.1f | %.1f,%.1f,%.1f"),
            Snapshot.ActualBladeTransform.GetLocation().X, Snapshot.ActualBladeTransform.GetLocation().Y, Snapshot.ActualBladeTransform.GetLocation().Z,
            ActualRotation.Pitch, ActualRotation.Yaw, ActualRotation.Roll);
        const FString WeaponStatus = Contacts
            ? FString::Printf(TEXT("AttackId:%u Targets:%d Light:%d Zones:%d Gate:%s"), Contacts->AttackId(),
                Contacts->ContactCount(), Contacts->LightContactCount(), Contacts->ZoneCount(),
                State->CanApplyDamage() ? TEXT("Active") : TEXT("Closed"))
            : TEXT("No contact component");

        GEngine->AddOnScreenDebugMessage(1000, 0.0f, FColor::Cyan,
            FString::Printf(TEXT("P3 DIAG | RawMouse: %.2f, %.2f | Normalized: %.4f, %.4f | Accum: %.4f, %.4f (%.4f)\n"
                "Context: %s | PreviewYaw: %.2f | Amplitude: %s | Phase: %s %.1f%%\n"
                "Target: %s\nActual: %s\n%s | FPS: %.1f | Frame: %.2f ms | HandsGap: %.1f/%.1f cm | Mouse->Weapon: %s"),
                Snapshot.RawMouseDelta.X, Snapshot.RawMouseDelta.Y,
                Snapshot.NormalizedGestureDelta.X, Snapshot.NormalizedGestureDelta.Y,
                Snapshot.AccumulatedGesture.X, Snapshot.AccumulatedGesture.Y, Snapshot.AccumulatedGesture.Length(),
                *StaticEnum<ECombatInputContext>()->GetNameStringByValue(static_cast<int64>(Snapshot.Context)),
                Snapshot.PreviewYaw,
                *StaticEnum<ECombatGestureAmplitude>()->GetNameStringByValue(static_cast<int64>(Snapshot.Amplitude)),
                *StaticEnum<ECombatAttackPhase>()->GetNameStringByValue(static_cast<int64>(Snapshot.Phase)),
                Snapshot.PhaseProgress * 100.0,
                *TargetText, *ActualText, *WeaponStatus, Snapshot.FPS, Snapshot.FrameTimeMs,
                Snapshot.PrimaryHandGapCm, Snapshot.SecondaryHandGapCm,
                Snapshot.bMouseDeltaRoutedToWeapon ? TEXT("yes") : TEXT("no")));
    }

    LogAccumulator += DeltaTime;
    if (LogAccumulator >= 1.0f && (Snapshot.RawMouseDelta.SizeSquared() > 0.0 || Snapshot.Phase != ECombatAttackPhase::Idle))
    {
        LogAccumulator = 0.0f;
        UE_LOG(LogAMDMCombat, Log, TEXT("PIE Telemetry: Raw=(%.2f,%.2f) Normalized=(%.4f,%.4f) Accum=(%.4f,%.4f) Context=%d PreviewYaw=%.2f Phase=%d Progress=%.3f FPS=%.1f FrameMs=%.2f HandsGap=%.1f/%.1f MouseToWeapon=%d"),
            Snapshot.RawMouseDelta.X, Snapshot.RawMouseDelta.Y,
            Snapshot.NormalizedGestureDelta.X, Snapshot.NormalizedGestureDelta.Y,
            Snapshot.AccumulatedGesture.X, Snapshot.AccumulatedGesture.Y,
            static_cast<int32>(Snapshot.Context), Snapshot.PreviewYaw,
            static_cast<int32>(Snapshot.Phase), Snapshot.PhaseProgress, Snapshot.FPS,
            Snapshot.FrameTimeMs, Snapshot.PrimaryHandGapCm, Snapshot.SecondaryHandGapCm,
            Snapshot.bMouseDeltaRoutedToWeapon ? 1 : 0);
    }
}
