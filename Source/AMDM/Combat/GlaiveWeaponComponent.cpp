#include "Combat/GlaiveWeaponComponent.h"

#include "Combat/CombatStateComponent.h"
#include "Combat/WeaponContactComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Input/CombatInputComponent.h"
#include "UObject/ConstructorHelpers.h"

UGlaiveWeaponComponent::UGlaiveWeaponComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

void UGlaiveWeaponComponent::BeginPlay()
{
    Super::BeginPlay();

    AActor* Owner = GetOwner();
    if (!Owner)
    {
        return;
    }

    Pivot = NewObject<USceneComponent>(Owner, TEXT("GlaivePivot"));
    Owner->AddInstanceComponent(Pivot);
    Pivot->SetupAttachment(Owner->GetRootComponent());
    Pivot->SetRelativeLocation(FGlaiveMotion::BaseGripLocation());
    Pivot->SetRelativeRotation(FGlaiveMotion::BaseGripRotation());
    Pivot->RegisterComponent();

    Shaft = NewObject<UStaticMeshComponent>(Owner, TEXT("GlaiveShaft"));
    Owner->AddInstanceComponent(Shaft);
    Shaft->SetupAttachment(Pivot);
    Shaft->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Shaft->SetRelativeLocation(FVector(0.0, 0.0, 30.0));
    Shaft->SetRelativeScale3D(FVector(0.025, 0.025, 1.35));
    Shaft->RegisterComponent();

    Blade = NewObject<UStaticMeshComponent>(Owner, TEXT("GlaiveBlade"));
    Owner->AddInstanceComponent(Blade);
    Blade->SetupAttachment(Pivot);
    Blade->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Blade->SetRelativeLocation(FVector(0.0, 0.0, 75.0));
    Blade->SetRelativeScale3D(FVector(0.035, 0.25, 0.42));
    Blade->RegisterComponent();

    if (UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")))
    {
        Shaft->SetStaticMesh(Cylinder);
    }
    if (UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
    {
        Blade->SetStaticMesh(Cube);
    }

    Motion.Reset(FTransform(Pivot->GetRelativeRotation(), Pivot->GetRelativeLocation()));
    TargetPivotTransform = Pivot->GetComponentTransform();
    TargetBladeTransform = Blade->GetComponentTransform();
    ActualBladeTransform = TargetBladeTransform;

    if (UWeaponContactComponent* Contacts = Owner->FindComponentByClass<UWeaponContactComponent>())
    {
        Contacts->SetBlade(Blade);
    }
    if (UCombatStateComponent* State = Owner->FindComponentByClass<UCombatStateComponent>())
    {
        State->OnSimulationStep.AddLambda([this](float StepSeconds)
        {
            SimulateStep(StepSeconds);
        });
    }
}

void UGlaiveWeaponComponent::SimulateStep(float StepSeconds)
{
    AActor* Owner = GetOwner();
    UCombatStateComponent* State = Owner ? Owner->FindComponentByClass<UCombatStateComponent>() : nullptr;
    UWeaponContactComponent* Contacts = Owner ? Owner->FindComponentByClass<UWeaponContactComponent>() : nullptr;
    if (!State || !Contacts || !Pivot || !Blade)
    {
        return;
    }

    const ECombatAttackPhase CurrentPhase = State->Phase();
    if (LastSimulatedPhase == ECombatAttackPhase::Active && CurrentPhase != ECombatAttackPhase::Active)
    {
        ApplyMotion(ECombatAttackPhase::Active, 1.0, StepSeconds);
        Contacts->ProcessWeaponMotion(StepSeconds, ECombatContactMode::Full);
    }

    ApplyMotion(CurrentPhase, State->PhaseProgress(), StepSeconds);
    const ECombatContactMode Mode = CurrentPhase == ECombatAttackPhase::Active
        ? ECombatContactMode::Full
        : (CurrentPhase == ECombatAttackPhase::Release ? ECombatContactMode::ObstacleOnly : ECombatContactMode::None);
    Contacts->ProcessWeaponMotion(StepSeconds, Mode);
    LastSimulatedPhase = CurrentPhase;
}

void UGlaiveWeaponComponent::ApplyMotion(ECombatAttackPhase Phase, double Progress, float StepSeconds)
{
    AActor* Owner = GetOwner();
    UCombatStateComponent* State = Owner ? Owner->FindComponentByClass<UCombatStateComponent>() : nullptr;
    UCombatInputComponent* Input = Owner ? Owner->FindComponentByClass<UCombatInputComponent>() : nullptr;
    if (!State || !Input)
    {
        return;
    }

    double DirectionAngle = State->TrajectoryYaw();
    if (Phase == ECombatAttackPhase::Windup)
    {
        DirectionAngle = Input->PreviewYaw();
    }
    const FTransform LocalPose = Motion.Advance(Phase, Progress, DirectionAngle, State->Amplitude(),
        StepSeconds, Input->GestureDisplacement().Length());
    TargetPivotTransform = LocalPose * Owner->GetActorTransform();
    Pivot->SetRelativeLocation(LocalPose.GetLocation());
    Pivot->SetWorldRotation(TargetPivotTransform.GetRotation().Rotator());
    TargetBladeTransform = Blade->GetRelativeTransform() * TargetPivotTransform;
    ActualBladeTransform = Blade->GetComponentTransform();
}

FVector UGlaiveWeaponComponent::GetSecondaryGripWorldLocation() const
{
    return TargetPivotTransform.TransformPosition(FVector(0.0, 0.0, -30.0));
}

FRotator UGlaiveWeaponComponent::GetSpineRotation() const
{
    const FRotator LocalRotation = TargetPivotTransform.GetRotation().Rotator();
    return FRotator(
        FMath::Clamp(LocalRotation.Pitch - 55.0, -30.0, 30.0) * 0.15,
        FMath::Clamp(LocalRotation.Yaw, -60.0, 60.0) * 0.20,
        0.0);
}
