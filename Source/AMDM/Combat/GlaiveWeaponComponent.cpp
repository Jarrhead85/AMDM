#include "Combat/GlaiveWeaponComponent.h"

#include "AMDM.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/WeaponContactComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Input/CombatInputComponent.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
    // Lab-only switch for the manual PIE check of the two-bladed proxy (D16).
    TAutoConsoleVariable<int32> LabTwoBladeProxy(
        TEXT("amdm.Lab.TwoBladeProxy"),
        0,
        TEXT("Lab only: 1 builds the two-bladed glaive proxy with a second contact zone. Applied when the weapon begins play."),
        ECVF_Cheat);
}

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

    BasePose = FTransform(FGlaiveMotion::BaseGripRotation(), FGlaiveMotion::BaseGripLocation());
    if (USkeletalMeshComponent* Mesh = Owner->FindComponentByClass<USkeletalMeshComponent>())
    {
        BasePose = FTransform(Mesh->GetBoneQuaternion(TEXT("hand_r"), EBoneSpaces::WorldSpace),
            Mesh->GetBoneLocation(TEXT("hand_r"), EBoneSpaces::WorldSpace)) * Owner->GetActorTransform().Inverse();
    }

    Pivot = NewObject<USceneComponent>(Owner, TEXT("GlaivePivot"));
    Owner->AddInstanceComponent(Pivot);
    Pivot->SetupAttachment(Owner->GetRootComponent());
    Pivot->SetRelativeLocation(BasePose.GetLocation());
    Pivot->SetRelativeRotation(BasePose.GetRotation().Rotator());
    Pivot->RegisterComponent();
    Pivot->UpdateComponentToWorld();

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
    UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (Cube)
    {
        Blade->SetStaticMesh(Cube);
    }

    if (bTwoBladeProxy || LabTwoBladeProxy.GetValueOnGameThread() != 0)
    {
        // The short blade caps the lower end of the shaft, which spans -37.5..97.5 around the grip.
        ShortBlade = NewObject<UStaticMeshComponent>(Owner, TEXT("GlaiveShortBlade"));
        Owner->AddInstanceComponent(ShortBlade);
        ShortBlade->SetupAttachment(Pivot);
        ShortBlade->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        ShortBlade->SetRelativeLocation(FVector(0.0, 0.0, -47.5));
        ShortBlade->SetRelativeScale3D(FVector(0.035, 0.18, 0.30));
        ShortBlade->RegisterComponent();
        if (Cube)
        {
            ShortBlade->SetStaticMesh(Cube);
        }
        UE_LOG(LogAMDMCombat, Log, TEXT("Two-blade proxy built: short blade at the lower shaft end"));
    }

    Motion.Reset(BasePose);
    TargetPivotTransform = BasePose * Owner->GetActorTransform();
    Pivot->SetWorldTransform(TargetPivotTransform);
    Pivot->UpdateComponentToWorld();
    Shaft->UpdateComponentToWorld();
    Blade->UpdateComponentToWorld();
    if (ShortBlade)
    {
        ShortBlade->UpdateComponentToWorld();
    }
    TargetBladeTransform = Blade->GetComponentTransform();
    ActualBladeTransform = TargetBladeTransform;

    if (UWeaponContactComponent* Contacts = Owner->FindComponentByClass<UWeaponContactComponent>())
    {
        Contacts->SetBlade(Blade);
        if (ShortBlade)
        {
            Contacts->AddBlade(ShortBlade);
        }
    }
    if (UCombatStateComponent* State = Owner->FindComponentByClass<UCombatStateComponent>())
    {
        SimulationStepHandle = State->OnSimulationStep.AddLambda([this](float StepSeconds)
        {
            SimulateStep(StepSeconds);
        });
        PhaseSegmentHandle = State->OnPhaseSegmentComplete.AddLambda([this](ECombatAttackPhase Phase, double EndProgress)
        {
            CompletePhaseSegment(Phase, EndProgress);
        });
    }
}

void UGlaiveWeaponComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (UCombatStateComponent* State = GetOwner() ? GetOwner()->FindComponentByClass<UCombatStateComponent>() : nullptr)
    {
        State->OnSimulationStep.Remove(SimulationStepHandle);
        State->OnPhaseSegmentComplete.Remove(PhaseSegmentHandle);
    }
    Super::EndPlay(EndPlayReason);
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
    ApplyMotion(CurrentPhase, State->PhaseProgress(), StepSeconds);
    const ECombatContactMode Mode = CurrentPhase == ECombatAttackPhase::Active
        ? ECombatContactMode::Full
        : (CurrentPhase == ECombatAttackPhase::Release ? ECombatContactMode::ObstacleOnly : ECombatContactMode::None);
    Contacts->ProcessWeaponMotion(StepSeconds, Mode);

    if (State->CompletionReason() == ECombatAttackPhaseReason::Obstacle && Contacts->HasObstacleTransform())
    {
        ApplyObstaclePose(Contacts->GetLastObstacleTransform());
    }
    LastSimulatedPhase = CurrentPhase;
}

void UGlaiveWeaponComponent::CompletePhaseSegment(ECombatAttackPhase Phase, double EndProgress)
{
    if (Phase != ECombatAttackPhase::Release && Phase != ECombatAttackPhase::Active)
    {
        return;
    }
    ApplyMotion(Phase, EndProgress, 0.0f);
    if (UWeaponContactComponent* Contacts = GetOwner()->FindComponentByClass<UWeaponContactComponent>())
    {
        Contacts->ProcessWeaponMotion(0.0f, Phase == ECombatAttackPhase::Active
            ? ECombatContactMode::Full : ECombatContactMode::ObstacleOnly);
    }
}

void UGlaiveWeaponComponent::ApplyObstaclePose(const FTransform& ContactPose)
{
    AActor* Owner = GetOwner();
    if (!Owner || !Pivot || !Blade)
    {
        return;
    }
    Motion.SetContactPose(ContactPose * Owner->GetActorTransform().Inverse());
    TargetPivotTransform = ContactPose;
    Pivot->SetWorldTransform(TargetPivotTransform);
    Pivot->UpdateComponentToWorld();
    TargetBladeTransform = Blade->GetRelativeTransform() * TargetPivotTransform;
    ActualBladeTransform = Blade->GetComponentTransform();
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

    const double DirectionAngle = State->TrajectoryYaw();
    FTransform LocalPose = Motion.Advance(Phase, Progress, Input->PreviewVector(), DirectionAngle, State->Amplitude(),
        StepSeconds, Input->GestureDisplacement().Length(), Input->GestureTuning);
    if (USkeletalMeshComponent* Mesh = Owner->FindComponentByClass<USkeletalMeshComponent>())
    {
        LocalPose.SetLocation(ClampGripTarget(Mesh, TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r"), LocalPose.GetLocation()));
    }
    TargetPivotTransform = LocalPose * Owner->GetActorTransform();
    Pivot->SetRelativeLocation(LocalPose.GetLocation());
    Pivot->SetWorldRotation(TargetPivotTransform.GetRotation().Rotator());
    TargetBladeTransform = Blade->GetRelativeTransform() * TargetPivotTransform;
    ActualBladeTransform = Blade->GetComponentTransform();
}

FVector UGlaiveWeaponComponent::ClampGripTarget(const USkeletalMeshComponent* Mesh, FName ShoulderBone, FName ElbowBone, FName HandBone, const FVector& Target)
{
    if (!Mesh || Target.ContainsNaN())
    {
        return Target;
    }
    const FVector Shoulder = Mesh->GetBoneLocation(ShoulderBone, EBoneSpaces::WorldSpace);
    const FVector Elbow = Mesh->GetBoneLocation(ElbowBone, EBoneSpaces::WorldSpace);
    const FVector Hand = Mesh->GetBoneLocation(HandBone, EBoneSpaces::WorldSpace);
    const double Reach = FVector::Distance(Shoulder, Elbow) + FVector::Distance(Elbow, Hand);
    const double MaxReach = FMath::IsFinite(Reach) && Reach > 1.0 ? Reach * 0.95 : 55.0;
    const FVector Offset = Target - Shoulder;
    if (!FMath::IsFinite(Offset.SizeSquared()) || Offset.SizeSquared() < 1.0)
    {
        return Target;
    }
    return Shoulder + Offset.GetClampedToMaxSize(MaxReach);
}

FVector UGlaiveWeaponComponent::GetSecondaryGripWorldLocation() const
{
    const FVector Secondary = TargetPivotTransform.TransformPosition(FVector(0.0, 0.0, 20.0));
    if (USkeletalMeshComponent* Mesh = GetOwner() ? GetOwner()->FindComponentByClass<USkeletalMeshComponent>() : nullptr)
    {
        return ClampGripTarget(Mesh, TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"), Secondary);
    }
    return Secondary;
}

FRotator UGlaiveWeaponComponent::GetSpineRotation() const
{
    const FQuat LocalRotation = GetOwner()->GetActorQuat().Inverse() * TargetPivotTransform.GetRotation();
    const FRotator LocalRotator = LocalRotation.Rotator();
    const FRotator BaseRotator = BasePose.GetRotation().Rotator();
    return FRotator(
        FMath::Clamp(LocalRotator.Pitch - BaseRotator.Pitch, -30.0, 30.0) * 0.15,
        FMath::Clamp(LocalRotator.Yaw - BaseRotator.Yaw, -60.0, 60.0) * 0.20,
        0.0);
}
