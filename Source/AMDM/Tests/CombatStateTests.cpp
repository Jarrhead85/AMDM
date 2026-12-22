#include "CoreMinimal.h"
#include "AMDM.h"
#include "Misc/AutomationTest.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/GlaiveMotion.h"
#include "Combat/WeaponContactComponent.h"
#include "Combat/CombatLabCharacter.h"
#include "Combat/GlaiveWeaponComponent.h"
#include "Combat/CombatLabAnimInstance.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGlaiveMotionContinuityTest, "AMDM.P3.Motion.PhaseTrajectoryContinuity",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::EngineFilter)

bool FGlaiveMotionContinuityTest::RunTest(const FString& Parameters)
{
    for (int32 Sector = 0; Sector < 8; ++Sector)
    {
        const double Yaw = Sector * 45.0;
        FGlaiveMotion Motion;
        Motion.Reset(FTransform::Identity);
        const FTransform Prepared = Motion.Advance(ECombatAttackPhase::Release, 1.0, Yaw,
            ECombatGestureAmplitude::Long, 1.0 / 60.0);
        const FTransform ActiveStart = Motion.Advance(ECombatAttackPhase::Active, 0.0, Yaw,
            ECombatGestureAmplitude::Long, 1.0 / 60.0);
        TestTrue(TEXT("Release joins active without a pose jump"), Prepared.Equals(ActiveStart, 0.001));

        const FVector BladeTip(0.0, 0.0, 135.0);
        FTransform Previous = ActiveStart;
        for (int32 Step = 1; Step <= 60; ++Step)
        {
            const FTransform Current = Motion.Advance(ECombatAttackPhase::Active, Step / 60.0, Yaw,
                ECombatGestureAmplitude::Long, 1.0 / 60.0);
            TestFalse(TEXT("Trajectory has finite transforms"), Current.ContainsNaN());
            TestTrue(TEXT("Grip remains in the reachable local workspace"), Current.GetLocation().Size() > 20.0 && Current.GetLocation().Size() < 180.0);
            TestTrue(TEXT("Blade tip keeps moving during active"),
                !Previous.TransformPosition(BladeTip).Equals(Current.TransformPosition(BladeTip), 0.001));
            TestTrue(TEXT("Adjacent samples are continuous"),
                Previous.GetRotation().AngularDistance(Current.GetRotation()) < FMath::DegreesToRadians(5.0));
            Previous = Current;
        }
        const FTransform RecoveryStart = Motion.Advance(ECombatAttackPhase::Recovery, 0.0, Yaw,
            ECombatGestureAmplitude::Long, 1.0 / 60.0);
        TestTrue(TEXT("Active joins recovery without a pose jump"), Previous.Equals(RecoveryStart, 0.001));
        const FTransform RecoveryEnd = Motion.Advance(ECombatAttackPhase::Recovery, 1.0, Yaw,
            ECombatGestureAmplitude::Long, 1.0 / 60.0);
        const FTransform Idle = Motion.Advance(ECombatAttackPhase::Idle, 0.0, Yaw,
            ECombatGestureAmplitude::Long, 1.0);
        TestTrue(TEXT("Recovery returns to the idle pose"), RecoveryEnd.Equals(Idle, 0.001));
    }

    auto WindupPose = [](double Yaw, double GestureLength)
    {
        FGlaiveMotion Motion;
        Motion.Reset(FTransform::Identity);
        return Motion.Advance(ECombatAttackPhase::Windup, 0.0, Yaw,
            ECombatGestureAmplitude::None, 1.0, GestureLength);
    };
    const FTransform Rest = WindupPose(0.0, 0.0);
    const FTransform SmallRadialGesture = WindupPose(0.0, 0.02);
    const FTransform LargerRadialGesture = WindupPose(0.0, 0.04);
    const double SmallPullback = Rest.GetRotation().AngularDistance(SmallRadialGesture.GetRotation());
    const double LargerPullback = Rest.GetRotation().AngularDistance(LargerRadialGesture.GetRotation());
    TestTrue(TEXT("A small radial gesture turns the blade before the commit dead zone"),
        SmallPullback > FMath::DegreesToRadians(0.1));
    TestTrue(TEXT("Radial blade motion is continuous with gesture length"), LargerPullback > SmallPullback);
    const FTransform MediumRadialGesture = WindupPose(0.0, 0.45);
    const FTransform HighRadialGesture = WindupPose(0.0, 0.9);
    const FTransform LongerRadialGesture = WindupPose(0.0, 1.8);
    TestTrue(TEXT("Windup does not saturate at the old medium threshold"),
        MediumRadialGesture.GetRotation().AngularDistance(HighRadialGesture.GetRotation()) > FMath::DegreesToRadians(0.1));
    TestTrue(TEXT("Windup retains radial response at long lengths"),
        HighRadialGesture.GetRotation().AngularDistance(LongerRadialGesture.GetRotation()) > FMath::DegreesToRadians(0.1));
    TestTrue(TEXT("Zero-length windup remains at rest"), Rest.Equals(FTransform(FGlaiveMotion::BaseGripRotation(), FGlaiveMotion::BaseGripLocation()), 0.001));
    TestTrue(TEXT("Windup keeps the grip in the reachable local workspace"),
        Rest.GetLocation().Size() > 20.0 && Rest.GetLocation().Size() < 180.0 &&
        SmallRadialGesture.GetLocation().Size() > 20.0 && SmallRadialGesture.GetLocation().Size() < 180.0 &&
        LargerRadialGesture.GetLocation().Size() > 20.0 && LargerRadialGesture.GetLocation().Size() < 180.0);

    const FVector RestDirection = Rest.GetRotation().GetAxisZ();
    const FVector RightDirection = WindupPose(0.0, 0.0).GetRotation().GetAxisZ();
    const FVector LeftDirection = WindupPose(180.0, 0.0).GetRotation().GetAxisZ();
    const FVector UpDirection = WindupPose(-90.0, 0.0).GetRotation().GetAxisZ();
    const FVector DownDirection = WindupPose(90.0, 0.0).GetRotation().GetAxisZ();
    TestTrue(TEXT("Horizontal gestures preserve blade height"),
        FMath::IsNearlyEqual(RightDirection.Z, LeftDirection.Z, 1.e-9));
    TestTrue(TEXT("Horizontal gestures sweep across the character"),
        FVector::DistSquared2D(RightDirection, LeftDirection) > 0.1);
    TestTrue(TEXT("Up gesture raises the blade"), UpDirection.Z > RestDirection.Z + 0.1);
    TestTrue(TEXT("Down gesture lowers the blade"), DownDirection.Z < RestDirection.Z - 0.1);

    auto ActivePose = [](double Yaw, double Progress)
    {
        FGlaiveMotion Motion;
        Motion.Reset(FTransform::Identity);
        Motion.Advance(ECombatAttackPhase::Release, 1.0, Yaw, ECombatGestureAmplitude::Long, 1.0 / 60.0);
        return Motion.Advance(ECombatAttackPhase::Active, Progress, Yaw, ECombatGestureAmplitude::Long, 1.0 / 60.0);
    };
    const FVector RightStart = ActivePose(0.0, 0.0).GetRotation().GetAxisZ();
    const FVector RightEnd = ActivePose(0.0, 1.0).GetRotation().GetAxisZ();
    TestTrue(TEXT("Horizontal attack stays in the horizontal plane"),
        FMath::IsNearlyEqual(RightStart.Z, RightEnd.Z, 1.e-9));
    const FVector DownStart = ActivePose(90.0, 0.0).GetRotation().GetAxisZ();
    const FVector DownEnd = ActivePose(90.0, 1.0).GetRotation().GetAxisZ();
    TestTrue(TEXT("Down attack cuts downward"), DownStart.Z > DownEnd.Z + 1.0);
    TestTrue(TEXT("Down attack does not turn sideways"),
        FMath::IsNearlyZero(DownStart.Y) && FMath::IsNearlyZero(DownEnd.Y));
    const FVector UpStart = ActivePose(-90.0, 0.0).GetRotation().GetAxisZ();
    const FVector UpEnd = ActivePose(-90.0, 1.0).GetRotation().GetAxisZ();
    TestTrue(TEXT("Up attack cuts upward"), UpEnd.Z > UpStart.Z + 0.1);
    TestTrue(TEXT("Up attack does not turn sideways"),
        FMath::IsNearlyZero(UpStart.Y) && FMath::IsNearlyZero(UpEnd.Y));

    double PreviousArcDegrees = 0.0;
    for (const ECombatGestureAmplitude Amplitude : {ECombatGestureAmplitude::Short,
        ECombatGestureAmplitude::Medium, ECombatGestureAmplitude::Long})
    {
        FGlaiveMotion Motion;
        Motion.Reset(FTransform::Identity);
        const FTransform Start = Motion.Advance(ECombatAttackPhase::Release, 1.0, 0.0,
            Amplitude, 1.0 / 60.0);
        const FTransform End = Motion.Advance(ECombatAttackPhase::Active, 1.0, 0.0,
            Amplitude, 1.0 / 60.0);
        const double ArcDegrees = FMath::RadiansToDegrees(Start.GetRotation().AngularDistance(End.GetRotation()));
        TestTrue(TEXT("Amplitudes produce increasing physical swing arcs"), ArcDegrees > PreviousArcDegrees + 10.0);
        PreviousArcDegrees = ArcDegrees;
    }

    UCombatStateComponent* State = NewObject<UCombatStateComponent>();
    State->BeginAttack();
    State->CommitAttack(ECombatGestureDirection::Right, ECombatGestureAmplitude::Medium);
    State->AdvanceTime(0.06f);
    TestTrue(TEXT("Motion uses actual phase elapsed time"), FMath::IsNearlyEqual(State->PhaseProgress(), 0.5, 1.e-5));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatAmplitudeTimingsTest, "AMDM.P2.Combat.AmplitudePhaseDurations",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::EngineFilter)

bool FCombatAmplitudeTimingsTest::RunTest(const FString& Parameters)
{
    struct FTimingSample
    {
        ECombatGestureAmplitude Amplitude;
        float Release;
        float Active;
        float Recovery;
    };
    const FTimingSample Samples[] =
    {
        {ECombatGestureAmplitude::Short, 0.10f, 0.12f, 0.22f},
        {ECombatGestureAmplitude::Medium, 0.12f, 0.18f, 0.30f},
        {ECombatGestureAmplitude::Long, 0.15f, 0.24f, 0.40f}
    };
    for (const FTimingSample& Sample : Samples)
    {
        UCombatStateComponent* State = NewObject<UCombatStateComponent>();
        TestTrue(TEXT("Begin amplitude attack"), State->BeginAttack());
        TestTrue(TEXT("Commit amplitude attack"), State->CommitAttack(ECombatGestureDirection::Right, Sample.Amplitude));
        State->AdvanceTime(Sample.Release + 0.0001f);
        TestEqual(TEXT("Release duration is amplitude-specific"), State->Phase(), ECombatAttackPhase::Active);
        TestTrue(TEXT("Active starts at zero progress"), State->PhaseProgress() < 0.001);
        State->AdvanceTime(Sample.Active + 0.0001f);
        TestEqual(TEXT("Active duration is amplitude-specific"), State->Phase(), ECombatAttackPhase::Recovery);
        State->AdvanceTime(Sample.Recovery + 0.0001f);
        TestEqual(TEXT("Recovery duration is amplitude-specific"), State->Phase(), ECombatAttackPhase::Idle);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatPhasesTest, "AMDM.P1.Combat.PhasesDirectionsAndDamageGate",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::EngineFilter)

bool FCombatPhasesTest::RunTest(const FString& Parameters)
{
    UCombatStateComponent* State = NewObject<UCombatStateComponent>();
    TestTrue(TEXT("Begin enters windup"), State->BeginAttack());
    TestEqual(TEXT("Windup"), State->Phase(), ECombatAttackPhase::Windup);
    TestFalse(TEXT("No damage in windup"), State->CanApplyDamage());
    TestTrue(TEXT("Windup can be cancelled"), State->CancelAttack());
    TestTrue(TEXT("Begin after cancel"), State->BeginAttack());
    TestFalse(TEXT("Invalid direction cannot commit"), State->CommitAttack(ECombatGestureDirection::None));
    TestTrue(TEXT("Right commits"), State->CommitAttack(ECombatGestureDirection::Right));
    TestFalse(TEXT("Cancel is forbidden after commit"), State->CancelAttack());
    TestFalse(TEXT("No damage in release"), State->CanApplyDamage());
    State->AdvanceTime(0.121f);
    TestEqual(TEXT("Release advances to active"), State->Phase(), ECombatAttackPhase::Active);
    TestTrue(TEXT("Damage gate opens only in active"), State->CanApplyDamage());
    State->AdvanceTime(0.18f);
    TestEqual(TEXT("Active advances to recovery"), State->Phase(), ECombatAttackPhase::Recovery);
    TestFalse(TEXT("No damage in recovery"), State->CanApplyDamage());
    State->AdvanceTime(0.30f);
    TestEqual(TEXT("Recovery advances to idle"), State->Phase(), ECombatAttackPhase::Idle);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatFourDirectionsTest, "AMDM.P1.Combat.FourDirections",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::EngineFilter)

bool FCombatFourDirectionsTest::RunTest(const FString& Parameters)
{
    const ECombatGestureDirection Directions[] =
    {
        ECombatGestureDirection::Right, ECombatGestureDirection::Down,
        ECombatGestureDirection::Left, ECombatGestureDirection::Up
    };
    UCombatStateComponent* State = NewObject<UCombatStateComponent>();
    for (const ECombatGestureDirection Direction : Directions)
    {
        TestTrue(TEXT("Begin"), State->BeginAttack());
        TestTrue(TEXT("Commit"), State->CommitAttack(Direction));
        TestEqual(TEXT("Direction remains stable"), State->Direction(), Direction);
        State->AdvanceTime(1.0f);
        TestEqual(TEXT("Return to idle"), State->Phase(), ECombatAttackPhase::Idle);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatPhaseEventsTest, "AMDM.P1.Combat.AllPhaseEventsOnLargeDelta",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::EngineFilter)

bool FCombatPhaseEventsTest::RunTest(const FString& Parameters)
{
    UCombatStateComponent* State = NewObject<UCombatStateComponent>();
    TArray<ECombatAttackPhase> Phases;
    State->OnPhaseChanged.AddLambda([&Phases](ECombatAttackPhase Phase, ECombatGestureDirection)
    {
        Phases.Add(Phase);
    });
    State->BeginAttack();
    State->CommitAttack(ECombatGestureDirection::Up);
    State->AdvanceTime(1.0f);
    const ECombatAttackPhase Expected[] =
    {
        ECombatAttackPhase::Windup, ECombatAttackPhase::Release,
        ECombatAttackPhase::Active, ECombatAttackPhase::Recovery, ECombatAttackPhase::Idle
    };
    const int32 ExpectedCount = static_cast<int32>(UE_ARRAY_COUNT(Expected));
    TestEqual(TEXT("All transitions observed"), Phases.Num(), ExpectedCount);
    if (Phases.Num() == ExpectedCount)
    {
        for (int32 Index = 0; Index < Phases.Num(); ++Index)
        {
            TestEqual(TEXT("Ordered transition"), Phases[Index], Expected[Index]);
        }
    }
    return true;
}

namespace
{
    AActor* SpawnContactTestBox(UWorld* World, const FVector& Location, const FVector& Extent, bool bTarget)
    {
        AActor* Actor = World->SpawnActor<AActor>();
        UBoxComponent* Box = NewObject<UBoxComponent>(Actor);
        Actor->SetRootComponent(Box);
        Box->SetBoxExtent(Extent);
        Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Box->SetCollisionResponseToAllChannels(ECR_Ignore);
        Box->SetCollisionResponseToChannel(ECC_GameTraceChannel1, bTarget ? ECR_Overlap : ECR_Block);
        Box->RegisterComponent();
        Actor->SetActorLocation(Location);
        if (bTarget)
        {
            Actor->Tags.Add(TEXT("CombatTarget"));
        }
        return Actor;
    }

    UStaticMeshComponent* SpawnContactBladeMesh(AActor* Owner, FName Name, const FVector& Scale)
    {
        UStaticMeshComponent* Blade = NewObject<UStaticMeshComponent>(Owner, Name);
        Blade->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
        Blade->SetWorldScale3D(Scale);
        Blade->RegisterComponent();
        return Blade;
    }

    // Moves a blade without touching its scale: SetWorldTransform resets it to 1.
    void MoveContactBlade(UStaticMeshComponent* Blade, const FVector& Location, const FQuat& Rotation = FQuat::Identity)
    {
        Blade->SetWorldLocationAndRotation(Location, Rotation);
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatWallAndDedupTest, "AMDM.P3.Contacts.WallAndTargetDedup100",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::EngineFilter)

bool FCombatWallAndDedupTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::None, false);
    AActor* Owner = World->SpawnActor<AActor>();
    UCombatStateComponent* State = NewObject<UCombatStateComponent>(Owner);
    State->RegisterComponent();
    UWeaponContactComponent* Contacts = NewObject<UWeaponContactComponent>(Owner);
    Contacts->RegisterComponent();
    Contacts->BeginPlay();
    AActor* Wall = SpawnContactTestBox(World, FVector(100.0, 0.0, 0.0), FVector(10.0, 100.0, 100.0), false);
    AActor* Target = SpawnContactTestBox(World, FVector(200.0, 0.0, 0.0), FVector(20.0, 20.0, 20.0), true);

    for (int32 Repeat = 0; Repeat < 100; ++Repeat)
    {
        TestTrue(TEXT("Begin wall attack"), State->BeginAttack());
        TestTrue(TEXT("Commit wall attack"), State->CommitAttack(ECombatGestureDirection::Right));
        State->AdvanceTime(0.121f);
        Contacts->TraceSegment(FVector::ZeroVector, FVector(300.0, 0.0, 0.0), FVector(5.0), FQuat::Identity);
        TestEqual(TEXT("Wall blocks target"), Contacts->ContactCount(), 0);
        TestEqual(TEXT("Obstacle enters recovery"), State->Phase(), ECombatAttackPhase::Recovery);
        State->AdvanceTime(1.0f);
    }

    Wall->SetActorLocation(FVector(500.0, 0.0, 0.0));
    State->BeginAttack();
    State->CommitAttack(ECombatGestureDirection::Right);
    State->AdvanceTime(0.121f);
    const uint32 FirstAttackId = Contacts->AttackId();
    Contacts->TraceSegment(FVector::ZeroVector, FVector(300.0, 0.0, 0.0), FVector(5.0), FQuat::Identity);
    Contacts->TraceSegment(FVector::ZeroVector, FVector(300.0, 0.0, 0.0), FVector(5.0), FQuat::Identity);
    TestTrue(TEXT("Unblocked target is hit"), Contacts->HitTarget(Target));
    TestEqual(TEXT("Repeated sweep cannot duplicate target"), Contacts->ContactCount(), 1);
    State->AdvanceTime(1.0f);
    State->BeginAttack();
    State->CommitAttack(ECombatGestureDirection::Right);
    TestTrue(TEXT("New attack has a new id"), Contacts->AttackId() != FirstAttackId);
    TestEqual(TEXT("New attack resets dedup ledger"), Contacts->ContactCount(), 0);

    World->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatContactWindowsAndAngularSweepTest, "AMDM.P3.Contacts.ObstacleDamageWindowsAndAngularSweep",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::EngineFilter)

bool FCombatContactWindowsAndAngularSweepTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::None, false);
    AActor* Owner = World->SpawnActor<AActor>();
    UCombatStateComponent* State = NewObject<UCombatStateComponent>(Owner);
    State->RegisterComponent();
    UWeaponContactComponent* Contacts = NewObject<UWeaponContactComponent>(Owner);
    Contacts->RegisterComponent();
    Contacts->BeginPlay();

    AActor* Wall = SpawnContactTestBox(World, FVector(100.0, 0.0, 0.0), FVector(10.0, 100.0, 100.0), false);
    AActor* DamageTarget = SpawnContactTestBox(World, FVector(200.0, 0.0, 0.0), FVector(20.0), true);
    TestTrue(TEXT("Begin release"), State->BeginAttack());
    TestTrue(TEXT("Commit release"), State->CommitAttack(ECombatGestureDirection::Right, ECombatGestureAmplitude::Long));
    Contacts->TraceSegment(FVector::ZeroVector, FVector(300.0, 0.0, 0.0), FVector(5.0), FQuat::Identity);
    TestEqual(TEXT("Release obstacle does not register damage target"), Contacts->ContactCount(), 0);
    TestEqual(TEXT("Release obstacle enters recovery"), State->Phase(), ECombatAttackPhase::Recovery);
    State->AdvanceTime(1.0f);

    UStaticMeshComponent* Blade = NewObject<UStaticMeshComponent>(Owner);
    Blade->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
    Blade->SetWorldScale3D(FVector(0.035, 0.25, 0.42));
    Blade->RegisterComponent();
    Contacts->SetBlade(Blade);
    // Beside the thin blade (half-width 12.5): untouched at 0 and 180 degrees, reached mid-arc only.
    AActor* AngularTarget = SpawnContactTestBox(World, FVector(14.0, 0.0, 0.0), FVector(3.0), true);

    TestTrue(TEXT("Begin angular attack"), State->BeginAttack());
    TestTrue(TEXT("Commit angular attack"), State->CommitAttack(ECombatGestureDirection::Right, ECombatGestureAmplitude::Long));
    State->AdvanceTime(0.151f);
    TestEqual(TEXT("Angular test is active"), State->Phase(), ECombatAttackPhase::Active);
    MoveContactBlade(Blade, FVector::ZeroVector);
    Contacts->ProcessWeaponMotion(1.0f / 120.0f, ECombatContactMode::Full);
    MoveContactBlade(Blade, FVector::ZeroVector, FQuat(FVector::ZAxisVector, PI));
    Contacts->ProcessWeaponMotion(1.0f / 120.0f, ECombatContactMode::Full);
    TestTrue(TEXT("Angular blade motion is swept"), Contacts->HitTarget(AngularTarget));
    TestFalse(TEXT("Angular sweep does not hit damage target behind the path"), Contacts->HitTarget(DamageTarget));
    World->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatFramePartitionTest, "AMDM.P3.Contacts.FramePartition30_60_120",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::EngineFilter)

bool FCombatFramePartitionTest::RunTest(const FString& Parameters)
{
    FTransform ReferencePose = FTransform::Identity;
    int32 ReferenceContacts = 0;
    bool bHasReference = false;
    for (const int32 FPS : {30, 60, 120})
    {
        UWorld* PartitionWorld = UWorld::CreateWorld(EWorldType::None, false);
        ACombatLabCharacter* Character = PartitionWorld->SpawnActor<ACombatLabCharacter>();
        UGlaiveWeaponComponent* Weapon = Character->GetGlaiveWeapon();
        Weapon->BeginPlay();
        UCombatStateComponent* State = Character->GetCombatState();
        UWeaponContactComponent* Contacts = Character->FindComponentByClass<UWeaponContactComponent>();
        Contacts->BeginPlay();
        TestTrue(TEXT("Begin partition attack"), State->BeginAttack());
        TestTrue(TEXT("Commit partition attack"), State->CommitAttack(ECombatGestureDirection::Right, ECombatGestureAmplitude::Long));
        State->AdvanceTime(0.151f);
        SpawnContactTestBox(PartitionWorld, Weapon->GetActualBladeTransform().GetLocation(), FVector(10.0), true);
        for (int32 Frame = 0; Frame < FPS; ++Frame)
        {
            State->AdvanceTime(1.0f / FPS);
        }

        const FTransform Pose = Weapon->GetActualBladeTransform();
        const int32 ContactCount = Contacts->ContactCount();
        TestFalse(TEXT("Final pose is finite"), Pose.ContainsNaN());
        if (!bHasReference)
        {
            ReferencePose = Pose;
            ReferenceContacts = ContactCount;
            TestTrue(TEXT("Reference gesture produces a contact"), ContactCount > 0);
            bHasReference = true;
        }
        else
        {
            TestTrue(TEXT("Final position matches the 30 FPS partition"), ReferencePose.GetLocation().Equals(Pose.GetLocation(), 0.01));
            TestTrue(TEXT("Final rotation matches the 30 FPS partition"),
                FMath::RadiansToDegrees(ReferencePose.GetRotation().AngularDistance(Pose.GetRotation())) < 0.01);
            TestEqual(TEXT("Contact result matches the 30 FPS partition"), ContactCount, ReferenceContacts);
        }
        PartitionWorld->DestroyWorld(false);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatPhaseAlignedSubstepsTest, "AMDM.P3.Contacts.SubstepsSplitAtPhaseBoundaries",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::EngineFilter)

bool FCombatPhaseAlignedSubstepsTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::None, false);
    AActor* Owner = World->SpawnActor<AActor>();
    UCombatStateComponent* State = NewObject<UCombatStateComponent>(Owner);
    State->RegisterComponent();

    TArray<float> Steps;
    TArray<ECombatAttackPhase> SegmentEnds;
    FDelegateHandle StepHandle = State->OnSimulationStep.AddLambda([&Steps](float StepSeconds)
    {
        Steps.Add(StepSeconds);
    });
    FDelegateHandle SegmentHandle = State->OnPhaseSegmentComplete.AddLambda(
        [&SegmentEnds](ECombatAttackPhase Phase, double)
    {
        SegmentEnds.Add(Phase);
    });

    TestTrue(TEXT("Begin aligned attack"), State->BeginAttack());
    TestTrue(TEXT("Commit aligned attack"), State->CommitAttack(ECombatGestureDirection::Right, ECombatGestureAmplitude::Medium));
    constexpr float Frame = 0.121f;
    State->AdvanceTime(Frame);

    float Total = 0.0f;
    int32 ClippedSteps = 0;
    for (const float Step : Steps)
    {
        Total += Step;
        if (Step < (1.0f / 120.0f) - 1.e-5f)
        {
            ++ClippedSteps;
        }
    }
    TestTrue(TEXT("All simulated time is accounted for"), FMath::IsNearlyEqual(Total, Frame, 1.e-4f));
    TestTrue(TEXT("Release substep is clipped at its exact boundary"), ClippedSteps >= 1);
    TestEqual(TEXT("Release segment is completed exactly once"), SegmentEnds.Num(), 1);
    TestEqual(TEXT("Completed segment is Release"), SegmentEnds.Num() == 1 ? SegmentEnds[0] : ECombatAttackPhase::Idle,
        ECombatAttackPhase::Release);
    TestEqual(TEXT("Attack continues into Active"), State->Phase(), ECombatAttackPhase::Active);

    State->OnSimulationStep.Remove(StepHandle);
    State->OnPhaseSegmentComplete.Remove(SegmentHandle);
    World->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatArtificialFrameDelayTest, "AMDM.P3.Contacts.ArtificialFrameDelays",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::EngineFilter)

bool FCombatArtificialFrameDelayTest::RunTest(const FString& Parameters)
{
    FTransform ReferencePoses[3];
    int32 ReferenceCounts[3] = {0, 0, 0};

    const TArray<float> DelayedFrames = {0.2f, 0.001f, 0.099f, 0.05f, 0.15f, 0.0005f, 0.0495f, 0.45f};
    for (int32 Mode = 0; Mode < 2; ++Mode)
    {
        UWorld* World = UWorld::CreateWorld(EWorldType::None, false);
        ACombatLabCharacter* Character = World->SpawnActor<ACombatLabCharacter>();
        UGlaiveWeaponComponent* Weapon = Character->GetGlaiveWeapon();
        Weapon->BeginPlay();
        UCombatStateComponent* State = Character->GetCombatState();
        UWeaponContactComponent* Contacts = Character->FindComponentByClass<UWeaponContactComponent>();
        Contacts->BeginPlay();
        TestTrue(TEXT("Begin delayed attack"), State->BeginAttack());
        TestTrue(TEXT("Commit delayed attack"), State->CommitAttack(ECombatGestureDirection::Right, ECombatGestureAmplitude::Long));
        SpawnContactTestBox(World, Weapon->GetActualBladeTransform().GetLocation() + FVector(0.0, 5.0, 0.0),
            FVector(12.0), true);

        float Elapsed = 0.0f;
        int32 Samples = 0;
        auto Sample = [&]()
        {
            const FTransform Pose = Weapon->GetActualBladeTransform();
            const int32 Count = Contacts->ContactCount();
            if (Mode == 0)
            {
                ReferencePoses[Samples] = Pose;
                ReferenceCounts[Samples] = Count;
            }
            else
            {
                TestTrue(TEXT("Delayed trajectory position matches uniform frames"),
                    ReferencePoses[Samples].GetLocation().Equals(Pose.GetLocation(), 0.01));
                TestTrue(TEXT("Delayed trajectory rotation matches uniform frames"),
                    FMath::RadiansToDegrees(ReferencePoses[Samples].GetRotation().AngularDistance(Pose.GetRotation())) < 0.01);
                TestEqual(TEXT("Contact sequence matches uniform frames"), Count, ReferenceCounts[Samples]);
            }
            ++Samples;
        };

        if (Mode == 0)
        {
            for (int32 Frame = 0; Frame < 60; ++Frame)
            {
                State->AdvanceTime(1.0f / 60.0f);
                Elapsed += 1.0f / 60.0f;
                if (FMath::IsNearlyEqual(Elapsed, 0.3f, 1.e-4f) || FMath::IsNearlyEqual(Elapsed, 0.5f, 1.e-4f) ||
                    Frame == 59)
                {
                    Sample();
                }
            }
        }
        else
        {
            for (const float Delay : DelayedFrames)
            {
                State->AdvanceTime(Delay);
                Elapsed += Delay;
                if (FMath::IsNearlyEqual(Elapsed, 0.3f, 1.e-4f) || FMath::IsNearlyEqual(Elapsed, 0.5f, 1.e-4f) ||
                    FMath::IsNearlyEqual(Elapsed, 1.0f, 1.e-4f))
                {
                    Sample();
                }
            }
        }
        TestEqual(TEXT("Three comparable samples are recorded"), Samples, 3);
        World->DestroyWorld(false);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatNaturalSegmentTest, "AMDM.P3.Contacts.NaturalSegmentBeforeRecovery",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::EngineFilter)

bool FCombatNaturalSegmentTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::None, false);
    ACombatLabCharacter* Character = World->SpawnActor<ACombatLabCharacter>();
    UGlaiveWeaponComponent* Weapon = Character->GetGlaiveWeapon();
    Weapon->BeginPlay();
    UCombatStateComponent* State = Character->GetCombatState();
    UWeaponContactComponent* Contacts = Character->FindComponentByClass<UWeaponContactComponent>();
    Contacts->BeginPlay();

    TestTrue(TEXT("Begin natural attack"), State->BeginAttack());
    TestTrue(TEXT("Commit natural attack"), State->CommitAttack(ECombatGestureDirection::Right, ECombatGestureAmplitude::Long));
    State->AdvanceTime(0.151f + 0.24f);
    TestEqual(TEXT("Natural completion enters recovery"), State->Phase(), ECombatAttackPhase::Recovery);
    TestEqual(TEXT("Completion reason is time"), State->CompletionReason(), ECombatAttackPhaseReason::TimeElapsed);
    TestFalse(TEXT("Natural completion has no obstacle transform"), Contacts->HasObstacleTransform());
    TestFalse(TEXT("Final active pose is finite"), Weapon->GetActualBladeTransform().ContainsNaN());
    World->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatObstacleRecoveryPoseTest, "AMDM.P3.Contacts.ObstacleStartsRecoveryAtContact",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::EngineFilter)

bool FCombatObstacleRecoveryPoseTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::None, false);
    ACombatLabCharacter* Character = World->SpawnActor<ACombatLabCharacter>();
    UGlaiveWeaponComponent* Weapon = Character->GetGlaiveWeapon();
    Weapon->BeginPlay();
    UCombatStateComponent* State = Character->GetCombatState();
    UWeaponContactComponent* Contacts = Character->FindComponentByClass<UWeaponContactComponent>();
    Contacts->BeginPlay();
    TestTrue(TEXT("Begin obstacle attack"), State->BeginAttack());
    TestTrue(TEXT("Commit obstacle attack"), State->CommitAttack(ECombatGestureDirection::Right, ECombatGestureAmplitude::Long));
    State->AdvanceTime(0.151f);
    State->AdvanceTime(0.12f);
    SpawnContactTestBox(World, Weapon->GetActualBladeTransform().TransformPosition(FVector(0.0, 0.0, 40.0)), FVector(10.0, 100.0, 100.0), false);
    State->AdvanceTime(0.24f);
    TestEqual(TEXT("Obstacle enters recovery"), State->Phase(), ECombatAttackPhase::Recovery);
    TestEqual(TEXT("Completion reason is obstacle"), State->CompletionReason(), ECombatAttackPhaseReason::Obstacle);
    TestTrue(TEXT("Obstacle contact transform recorded"), Contacts->HasObstacleTransform());
    TestTrue(TEXT("Obstacle contact time is within the sweep"), Contacts->GetLastObstacleContactTime() >= 0.0 && Contacts->GetLastObstacleContactTime() < 1.0);
    UE_LOG(LogAMDMCombat, Log, TEXT("Obstacle pose: %s vs %s"), *Weapon->GetActualBladeTransform().ToString(), *Contacts->GetLastObstacleTransform().ToString());
    TestTrue(TEXT("Recovery starts at the contact position"), Weapon->GetRecoveryStartPose().GetLocation().Equals(Contacts->GetLastObstacleTransform().GetLocation(), 0.1));
    TestTrue(TEXT("Recovery starts at the contact rotation"),
        FMath::RadiansToDegrees(Weapon->GetRecoveryStartPose().GetRotation().AngularDistance(Contacts->GetLastObstacleTransform().GetRotation())) < 0.5);

    FGlaiveMotion ExpectedMotion;
    ExpectedMotion.Reset(FTransform::Identity);
    const FTransform FinalActive = ExpectedMotion.Advance(ECombatAttackPhase::Active, 1.0, 0.0,
        ECombatGestureAmplitude::Long, 1.0 / 60.0);
    TestFalse(TEXT("Obstacle does not force the final active pose"), Weapon->GetActualBladeTransform().Equals(FinalActive, 0.01));
    World->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatLateActiveSegmentTest, "AMDM.P3.Contacts.LateActiveSegment",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::EngineFilter)

bool FCombatLateActiveSegmentTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::None, false);
    ACombatLabCharacter* Character = World->SpawnActor<ACombatLabCharacter>();
    UGlaiveWeaponComponent* Weapon = Character->GetGlaiveWeapon();
    Weapon->BeginPlay();
    UCombatStateComponent* State = Character->GetCombatState();
    UWeaponContactComponent* Contacts = Character->FindComponentByClass<UWeaponContactComponent>();
    Contacts->BeginPlay();

    TestTrue(TEXT("Begin late active attack"), State->BeginAttack());
    TestTrue(TEXT("Commit late active attack"), State->CommitAttack(ECombatGestureDirection::Right, ECombatGestureAmplitude::Long));
    State->AdvanceTime(0.151f + 0.23f);
    AActor* LateTarget = SpawnContactTestBox(World, Weapon->GetActualBladeTransform().GetLocation(), FVector(10.0), true);
    State->AdvanceTime(0.01f);
    TestTrue(TEXT("Late active segment registers the target"), Contacts->HitTarget(LateTarget));
    TestEqual(TEXT("Late active segment has one contact"), Contacts->ContactCount(), 1);
    TestEqual(TEXT("Late active segment completes naturally"), State->CompletionReason(), ECombatAttackPhaseReason::TimeElapsed);
    World->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatHandTransformTest, "AMDM.P3.Animation.HandTransformMatchesGrip",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::EngineFilter)

bool FCombatHandTransformTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::None, false);
    ACombatLabCharacter* Character = World->SpawnActor<ACombatLabCharacter>();
    UGlaiveWeaponComponent* Weapon = Character->GetGlaiveWeapon();
    Weapon->BeginPlay();
    USkeletalMeshComponent* Mesh = Character->GetMesh();
    UCombatLabAnimInstance* Anim = Cast<UCombatLabAnimInstance>(Mesh->GetAnimInstance());
    TestNotNull(TEXT("Combat anim instance exists"), Anim);
    if (!Anim)
    {
        World->DestroyWorld(false);
        return false;
    }
    Anim->NativeUpdateAnimation(1.0f / 60.0f);
    TestTrue(TEXT("Right hand target matches the grip"), Anim->RightHandTarget.Equals(Weapon->GetPrimaryGripWorldLocation(), 0.01));
    TestTrue(TEXT("Left hand target matches the secondary grip"), Anim->LeftHandTarget.Equals(Weapon->GetSecondaryGripWorldLocation(), 0.01));
    TestTrue(TEXT("Right hand orientation matches the grip"),
        FMath::RadiansToDegrees(FQuat(Anim->RightHandRotation).AngularDistance(FQuat(Weapon->GetPrimaryGripWorldRotation()))) < 1.0);
    TestTrue(TEXT("Left hand orientation matches the secondary grip"),
        FMath::RadiansToDegrees(FQuat(Anim->LeftHandRotation).AngularDistance(FQuat(Weapon->GetSecondaryGripWorldRotation()))) < 1.0);
    TestTrue(TEXT("Spine rotation is finite"), !Anim->SpineRotation.ContainsNaN());
    World->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatPreviewVectorTest, "AMDM.P2.Input.PreviewVectorContinuousAndTunable",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::EngineFilter)

bool FCombatPreviewVectorTest::RunTest(const FString& Parameters)
{
    UCombatInputComponent* Input = NewObject<UCombatInputComponent>();
    UCombatGestureSettings* Tuning = NewObject<UCombatGestureSettings>();
    Tuning->PreviewResponseScale = 0.08;
    Tuning->PullbackResponseScale = 0.20;
    Input->GestureTuning = Tuning;
    TestTrue(TEXT("Begin continuous preview"), Input->BeginAttack());
    TestTrue(TEXT("Add near-left preview"), Input->AddGestureDelta(FVector2D(-0.4, 0.001)));
    const FVector2D First = Input->PreviewVector();
    TestTrue(TEXT("Add near-left mirrored preview"), Input->AddGestureDelta(FVector2D(0.0, -0.002)));
    const FVector2D Second = Input->PreviewVector();
    TestTrue(TEXT("Preview vector does not wrap at 180 degrees"), FVector2D::Distance(First, Second) < 0.01);

    FGlaiveMotion FirstMotion;
    const FTransform FirstPose = FirstMotion.Advance(ECombatAttackPhase::Windup, 0.0, First, 0.0,
        ECombatGestureAmplitude::None, 1.0 / 60.0, 0.0, Tuning);
    FGlaiveMotion SecondMotion;
    const FTransform SecondPose = SecondMotion.Advance(ECombatAttackPhase::Windup, 0.0, Second, 0.0,
        ECombatGestureAmplitude::None, 1.0 / 60.0, 0.0, Tuning);
    TestTrue(TEXT("Windup pose does not jump at 180 degrees"),
        FirstPose.GetRotation().AngularDistance(SecondPose.GetRotation()) < FMath::DegreesToRadians(5.0));
    TestTrue(TEXT("Preview uses the configured response scale"),
        FMath::IsNearlyEqual(First.Length(), 0.4 * (0.4 / (0.4 + 0.08)), 0.01));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatMenuLifecycleTest, "AMDM.P0.Input.MenuAndDelegateLifecycle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::EngineFilter)

bool FCombatMenuLifecycleTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::None, false);
    ACombatLabCharacter* Character = World->SpawnActor<ACombatLabCharacter>();
    UCombatInputComponent* Input = Character->GetCombatInput();
    UCombatStateComponent* State = Character->GetCombatState();
    TestTrue(TEXT("Menu action works while paused"), Character->IsMenuInputEnabledWhenPaused());
    TestTrue(TEXT("Begin attack state"), State->BeginAttack());
    TestTrue(TEXT("Begin committed gesture"), Input->BeginAttack());
    TestTrue(TEXT("Add committed gesture"), Input->AddGestureDelta(FVector2D(0.5, 0.0)));
    TestTrue(TEXT("Commit gesture"), Input->ReleaseAttack());
    TestTrue(TEXT("Commit attack"), State->CommitAttack(Input->LastDirection(), Input->LastAmplitude()));
    TestFalse(TEXT("Q cannot cancel a committed attack"), State->CancelAttack());
    TestEqual(TEXT("Committed attack remains in release"), State->Phase(), ECombatAttackPhase::Release);
    Character->DispatchBeginPlay();
    TestTrue(TEXT("Phase delegate is bound"), State->OnPhaseChanged.IsBound());
    Character->EndPlay(EEndPlayReason::Type::Destroyed);
    TestFalse(TEXT("Phase delegate is unbound on end play"), State->OnPhaseChanged.IsBound());
    World->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatTwoBladeZonesTest, "AMDM.P3.Contacts.TwoBladeZonesShareDedup",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::EngineFilter)

bool FCombatTwoBladeZonesTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::None, false);
    AActor* Owner = World->SpawnActor<AActor>();
    UCombatStateComponent* State = NewObject<UCombatStateComponent>(Owner);
    State->RegisterComponent();
    UWeaponContactComponent* Contacts = NewObject<UWeaponContactComponent>(Owner);
    Contacts->RegisterComponent();
    Contacts->BeginPlay();

    UStaticMeshComponent* LongBlade = SpawnContactBladeMesh(Owner, TEXT("LongBlade"), FVector(0.035, 0.25, 0.42));
    UStaticMeshComponent* ShortBlade = SpawnContactBladeMesh(Owner, TEXT("ShortBlade"), FVector(0.035, 0.18, 0.44));
    Contacts->SetBlade(LongBlade);
    Contacts->AddBlade(ShortBlade);
    Contacts->AddBlade(ShortBlade);
    TestEqual(TEXT("Two contact zones are registered"), Contacts->ZoneCount(), 2);
    TestEqual(TEXT("Repeated AddBlade does not duplicate a zone"), Contacts->ZoneCount(), 2);

    auto StartSwing = [&]()
    {
        TestTrue(TEXT("Begin two-blade attack"), State->BeginAttack());
        TestTrue(TEXT("Commit two-blade attack"), State->CommitAttack(ECombatGestureDirection::Right, ECombatGestureAmplitude::Long));
        State->AdvanceTime(0.151f);
        TestEqual(TEXT("Two-blade test is active"), State->Phase(), ECombatAttackPhase::Active);
    };
    auto MoveZones = [&](const FVector& LongLocation, const FVector& ShortLocation, const FQuat& Rotation = FQuat::Identity)
    {
        MoveContactBlade(LongBlade, LongLocation, Rotation);
        MoveContactBlade(ShortBlade, ShortLocation, Rotation);
        Contacts->ProcessWeaponMotion(1.0f / 120.0f, ECombatContactMode::Full);
    };

    // Both zones crossing one target in one attack register a single contact.
    AActor* SharedTarget = SpawnContactTestBox(World, FVector::ZeroVector, FVector(40.0), true);
    StartSwing();
    MoveZones(FVector(120.0, 0.0, 0.0), FVector(-120.0, 0.0, 0.0));
    MoveZones(FVector(20.0, 0.0, 0.0), FVector(-20.0, 0.0, 0.0));
    TestTrue(TEXT("Shared target is hit"), Contacts->HitTarget(SharedTarget));
    TestEqual(TEXT("Both blades passing one target register a single contact"), Contacts->ContactCount(), 1);
    // Both blades turn on the spot over the target: same (AttackId, target) pair, no second entry.
    MoveZones(FVector(20.0, 0.0, 0.0), FVector(-20.0, 0.0, 0.0), FQuat(FVector::YAxisVector, PI));
    TestEqual(TEXT("Two-blade turn on the target does not duplicate the contact"), Contacts->ContactCount(), 1);
    MoveZones(FVector(120.0, 0.0, 0.0), FVector(-120.0, 0.0, 0.0));
    MoveZones(FVector(20.0, 0.0, 0.0), FVector(-20.0, 0.0, 0.0));
    TestEqual(TEXT("Repeated pass over the same target does not duplicate"), Contacts->ContactCount(), 1);
    TestEqual(TEXT("Two-blade pass is not interrupted"), State->Phase(), ECombatAttackPhase::Active);
    State->AdvanceTime(1.0f);

    // Distinct targets per zone are both registered in one attack.
    AActor* LongTarget = SpawnContactTestBox(World, FVector(500.0, 0.0, 0.0), FVector(20.0), true);
    AActor* ShortTarget = SpawnContactTestBox(World, FVector(-500.0, 0.0, 0.0), FVector(20.0), true);
    SharedTarget->SetActorLocation(FVector(0.0, 800.0, 0.0));
    StartSwing();
    MoveZones(FVector(380.0, 0.0, 0.0), FVector(-380.0, 0.0, 0.0));
    MoveZones(FVector(520.0, 0.0, 0.0), FVector(-520.0, 0.0, 0.0));
    TestTrue(TEXT("Long zone registers its own target"), Contacts->HitTarget(LongTarget));
    TestTrue(TEXT("Short zone registers its own target"), Contacts->HitTarget(ShortTarget));
    TestEqual(TEXT("Two zones register two distinct targets"), Contacts->ContactCount(), 2);
    State->AdvanceTime(1.0f);

    // A solid obstacle on the short zone path stops the whole attack before the target.
    AActor* ShortWall = SpawnContactTestBox(World, FVector(-650.0, 0.0, 0.0), FVector(10.0, 100.0, 100.0), false);
    AActor* BehindShortWall = SpawnContactTestBox(World, FVector(-600.0, 0.0, 0.0), FVector(15.0), true);
    StartSwing();
    MoveZones(FVector(200.0, 0.0, 0.0), FVector(-700.0, 0.0, 0.0));
    MoveZones(FVector(20.0, 0.0, 0.0), FVector(-560.0, 0.0, 0.0));
    TestEqual(TEXT("Short zone obstacle enters recovery"), State->Phase(), ECombatAttackPhase::Recovery);
    TestEqual(TEXT("Short zone obstacle reason"), State->CompletionReason(), ECombatAttackPhaseReason::Obstacle);
    TestTrue(TEXT("Short zone obstacle transform is recorded"), Contacts->HasObstacleTransform());
    TestFalse(TEXT("Target behind the short zone obstacle is not hit"), Contacts->HitTarget(BehindShortWall));
    TestEqual(TEXT("Blocked attack registers no contacts"), Contacts->ContactCount(), 0);
    State->AdvanceTime(1.0f);

    // Cross-zone order: the short blade meets a wall at 36% of the step, the long blade would
    // reach its target at 59%. The earlier obstacle blocks the later contact of the other blade.
    AActor* OrderTarget = SpawnContactTestBox(World, FVector(200.0, 0.0, 0.0), FVector(20.0), true);
    AActor* OrderWall = SpawnContactTestBox(World, FVector(-100.0, 0.0, 0.0), FVector(10.0, 100.0, 100.0), false);
    StartSwing();
    MoveZones(FVector::ZeroVector, FVector::ZeroVector);
    MoveZones(FVector(300.0, 0.0, 0.0), FVector(-300.0, 0.0, 0.0));
    TestEqual(TEXT("Earlier obstacle on one blade ends the attack"), State->Phase(), ECombatAttackPhase::Recovery);
    TestEqual(TEXT("Cross-zone obstacle reason"), State->CompletionReason(), ECombatAttackPhaseReason::Obstacle);
    TestFalse(TEXT("Target reached later by the other blade is not registered"), Contacts->HitTarget(OrderTarget));
    TestEqual(TEXT("Obstacle-first step registers no target"), Contacts->ContactCount(), 0);
    State->AdvanceTime(1.0f);

    OrderTarget->SetActorLocation(FVector(100.0, 0.0, 0.0));
    OrderWall->SetActorLocation(FVector(-200.0, 0.0, 0.0));
    StartSwing();
    MoveZones(FVector::ZeroVector, FVector::ZeroVector);
    MoveZones(FVector(300.0, 0.0, 0.0), FVector(-300.0, 0.0, 0.0));
    TestTrue(TEXT("Target reached before the obstacle keeps its contact"), Contacts->HitTarget(OrderTarget));
    TestEqual(TEXT("Target-first step registers exactly one contact"), Contacts->ContactCount(), 1);
    TestEqual(TEXT("Later obstacle still ends the attack"), State->Phase(), ECombatAttackPhase::Recovery);
    TestEqual(TEXT("Target-first completion reason"), State->CompletionReason(), ECombatAttackPhaseReason::Obstacle);
    State->AdvanceTime(1.0f);

    // Indicative backend cost only (nullrhi automation, no rendering). A 50-unit frame is about
    // one 30 FPS frame of a Long swing; the same motion is swept with one zone and then two.
    auto SweepCostMs = [&]()
    {
        MoveContactBlade(LongBlade, FVector(0.0, 0.0, 2000.0));
        MoveContactBlade(ShortBlade, FVector(0.0, 0.0, 2000.0));
        Contacts->ProcessWeaponMotion(1.0f / 120.0f, ECombatContactMode::Full);
        constexpr int32 Frames = 200;
        const double StartSeconds = FPlatformTime::Seconds();
        for (int32 Frame = 0; Frame < Frames; ++Frame)
        {
            const double X = Frame % 2 == 0 ? 50.0 : 0.0;
            MoveContactBlade(LongBlade, FVector(X, 0.0, 2000.0));
            MoveContactBlade(ShortBlade, FVector(X, 0.0, 2000.0));
            Contacts->ProcessWeaponMotion(1.0f / 120.0f, ECombatContactMode::Full);
        }
        return (FPlatformTime::Seconds() - StartSeconds) * 1000.0 / Frames;
    };
    Contacts->SetBlade(LongBlade);
    const double OneZoneMs = SweepCostMs();
    Contacts->AddBlade(ShortBlade);
    const double TwoZoneMs = SweepCostMs();
    UE_LOG(LogAMDMCombat, Log, TEXT("Sweep cost per 50-unit frame: one zone %.4f ms, two zones %.4f ms (nullrhi automation, indicative only)"),
        OneZoneMs, TwoZoneMs);

    World->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatFurnitureCategoriesTest, "AMDM.P3.Contacts.FurnitureHardnessCategories",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::EngineFilter)

bool FCombatFurnitureCategoriesTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::None, false);
    AActor* Owner = World->SpawnActor<AActor>();
    UCombatStateComponent* State = NewObject<UCombatStateComponent>(Owner);
    State->RegisterComponent();
    UWeaponContactComponent* Contacts = NewObject<UWeaponContactComponent>(Owner);
    Contacts->RegisterComponent();
    Contacts->BeginPlay();
    UStaticMeshComponent* Blade = SpawnContactBladeMesh(Owner, TEXT("FurnitureBlade"), FVector(0.035, 0.25, 0.42));
    Contacts->SetBlade(Blade);

    AActor* SolidActor = SpawnContactTestBox(World, FVector(0.0, 0.0, -5000.0), FVector(5.0), false);
    AActor* LightActor = SpawnContactTestBox(World, FVector(0.0, 200.0, -5000.0), FVector(5.0), false);
    LightActor->Tags.Add(TEXT("AMDM.Hardness.Light"));
    TestEqual(TEXT("Untagged blocker is solid furniture"), UWeaponContactComponent::HardnessOf(SolidActor), ECombatObstacleHardness::Solid);
    TestEqual(TEXT("AMDM.Hardness.Light tag marks light furniture"), UWeaponContactComponent::HardnessOf(LightActor), ECombatObstacleHardness::Light);
    TestEqual(TEXT("Missing actor is treated as solid"), UWeaponContactComponent::HardnessOf(nullptr), ECombatObstacleHardness::Solid);

    auto Park = [](AActor* Prop) { Prop->SetActorLocation(FVector(0.0, 0.0, -5000.0)); };
    auto ResetSwing = [&]()
    {
        TestTrue(TEXT("Begin furniture attack"), State->BeginAttack());
        TestTrue(TEXT("Commit furniture attack"), State->CommitAttack(ECombatGestureDirection::Right, ECombatGestureAmplitude::Long));
        State->AdvanceTime(0.151f);
        MoveContactBlade(Blade, FVector::ZeroVector);
        Contacts->ProcessWeaponMotion(1.0f / 120.0f, ECombatContactMode::Full);
    };
    auto SweepTo = [&](const FVector& Location)
    {
        MoveContactBlade(Blade, Location);
        Contacts->ProcessWeaponMotion(1.0f / 120.0f, ECombatContactMode::Full);
    };

    // Untagged blocking furniture stops the swing exactly like a wall.
    AActor* Table = SpawnContactTestBox(World, FVector(100.0, 0.0, 0.0), FVector(10.0, 50.0, 50.0), false);
    AActor* BehindTable = SpawnContactTestBox(World, FVector(160.0, 0.0, 0.0), FVector(15.0), true);
    ResetSwing();
    SweepTo(FVector(200.0, 0.0, 0.0));
    TestEqual(TEXT("Solid furniture stops the swing"), State->Phase(), ECombatAttackPhase::Recovery);
    TestEqual(TEXT("Solid furniture is an obstacle"), State->CompletionReason(), ECombatAttackPhaseReason::Obstacle);
    TestTrue(TEXT("Solid furniture records the contact transform"), Contacts->HasObstacleTransform());
    TestFalse(TEXT("No contact through solid furniture"), Contacts->HitTarget(BehindTable));
    State->AdvanceTime(1.0f);

    // Light furniture records one contact per attack but does not interrupt the swing.
    Park(Table);
    AActor* Stool = SpawnContactTestBox(World, FVector(100.0, 0.0, 0.0), FVector(10.0, 50.0, 50.0), false);
    Stool->Tags.Add(TEXT("AMDM.Hardness.Light"));
    ResetSwing();
    SweepTo(FVector(120.0, 0.0, 0.0));
    TestEqual(TEXT("Light furniture does not interrupt the swing"), State->Phase(), ECombatAttackPhase::Active);
    TestFalse(TEXT("Light furniture is not an obstacle"), Contacts->HasObstacleTransform());
    TestEqual(TEXT("Light furniture contact is recorded"), Contacts->LightContactCount(), 1);
    SweepTo(FVector(100.0, 0.0, 0.0));
    TestEqual(TEXT("Brushing the same light furniture again is not a second contact"), Contacts->LightContactCount(), 1);
    SweepTo(FVector(160.0, 0.0, 0.0));
    TestTrue(TEXT("Swing continues past light furniture to the target"), Contacts->HitTarget(BehindTable));
    State->AdvanceTime(0.3f);
    TestEqual(TEXT("Attack finishes naturally after light furniture"), State->CompletionReason(), ECombatAttackPhaseReason::TimeElapsed);
    State->AdvanceTime(1.0f);

    // Small decoration does not answer the weapon channel and never registers.
    Park(Stool);

    AActor* Decor = SpawnContactTestBox(World, FVector(100.0, 0.0, 0.0), FVector(10.0, 50.0, 50.0), false);
    Decor->FindComponentByClass<UBoxComponent>()->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Ignore);
    ResetSwing();
    SweepTo(FVector(160.0, 0.0, 0.0));
    TestEqual(TEXT("Decor does not interrupt the swing"), State->Phase(), ECombatAttackPhase::Active);
    TestFalse(TEXT("Decor is not an obstacle"), Contacts->HasObstacleTransform());
    TestEqual(TEXT("Decor contact is not recorded"), Contacts->LightContactCount(), 0);
    TestTrue(TEXT("Target behind decor is hit"), Contacts->HitTarget(BehindTable));
    State->AdvanceTime(1.0f);

    // Two blades in one step: the short one brushes light furniture below the primary's path,
    // the primary reaches a target. Both are recorded and the swing is not interrupted.
    Park(Decor);
    UStaticMeshComponent* SecondBlade = SpawnContactBladeMesh(Owner, TEXT("FurnitureSecondBlade"), FVector(0.035, 0.18, 0.44));
    Contacts->AddBlade(SecondBlade);
    AActor* LowStool = SpawnContactTestBox(World, FVector(100.0, 0.0, -50.0), FVector(10.0, 50.0, 20.0), false);
    LowStool->Tags.Add(TEXT("AMDM.Hardness.Light"));
    auto MoveBoth = [&](const FVector& PrimaryLocation, const FVector& SecondLocation)
    {
        MoveContactBlade(Blade, PrimaryLocation);
        MoveContactBlade(SecondBlade, SecondLocation);
        Contacts->ProcessWeaponMotion(1.0f / 120.0f, ECombatContactMode::Full);
    };
    TestTrue(TEXT("Begin two-blade furniture attack"), State->BeginAttack());
    TestTrue(TEXT("Commit two-blade furniture attack"), State->CommitAttack(ECombatGestureDirection::Right, ECombatGestureAmplitude::Long));
    State->AdvanceTime(0.151f);
    MoveBoth(FVector::ZeroVector, FVector(0.0, 0.0, -50.0));
    MoveBoth(FVector(160.0, 0.0, 0.0), FVector(200.0, 0.0, -50.0));
    TestEqual(TEXT("One step records one light contact"), Contacts->LightContactCount(), 1);
    TestTrue(TEXT("Same step still registers the target"), Contacts->HitTarget(BehindTable));
    TestEqual(TEXT("Same step registers exactly one target"), Contacts->ContactCount(), 1);
    TestEqual(TEXT("Light contact on one blade does not interrupt the other"), State->Phase(), ECombatAttackPhase::Active);
    MoveBoth(FVector::ZeroVector, FVector(0.0, 0.0, -50.0));
    TestEqual(TEXT("Second pass keeps one light contact"), Contacts->LightContactCount(), 1);
    TestEqual(TEXT("Second pass keeps one target contact"), Contacts->ContactCount(), 1);
    State->AdvanceTime(1.0f);

    World->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatDoorwayTurnRepeatTest, "AMDM.P3.Contacts.DoorwayTurnAndRepeatContact",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::EngineFilter)

bool FCombatDoorwayTurnRepeatTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::None, false);
    AActor* Owner = World->SpawnActor<AActor>();
    UCombatStateComponent* State = NewObject<UCombatStateComponent>(Owner);
    State->RegisterComponent();
    UWeaponContactComponent* Contacts = NewObject<UWeaponContactComponent>(Owner);
    Contacts->RegisterComponent();
    Contacts->BeginPlay();
    UStaticMeshComponent* Blade = SpawnContactBladeMesh(Owner, TEXT("DoorwayBlade"), FVector(0.035, 0.25, 0.42));
    Contacts->SetBlade(Blade);

    AActor* WallLeft = SpawnContactTestBox(World, FVector(100.0, -100.0, 0.0), FVector(10.0, 60.0, 100.0), false);
    AActor* WallRight = SpawnContactTestBox(World, FVector(100.0, 100.0, 0.0), FVector(10.0, 60.0, 100.0), false);
    AActor* DoorTarget = SpawnContactTestBox(World, FVector(170.0, 0.0, 0.0), FVector(20.0), true);

    auto ResetSwing = [&]()
    {
        TestTrue(TEXT("Begin doorway attack"), State->BeginAttack());
        TestTrue(TEXT("Commit doorway attack"), State->CommitAttack(ECombatGestureDirection::Right, ECombatGestureAmplitude::Long));
        State->AdvanceTime(0.151f);
        MoveContactBlade(Blade, FVector::ZeroVector);
        Contacts->ProcessWeaponMotion(1.0f / 120.0f, ECombatContactMode::Full);
    };
    auto SweepTo = [&](const FVector& Location)
    {
        MoveContactBlade(Blade, Location);
        Contacts->ProcessWeaponMotion(1.0f / 120.0f, ECombatContactMode::Full);
    };

    ResetSwing();
    SweepTo(FVector(170.0, 0.0, 0.0));
    TestTrue(TEXT("Blade reaches the target through the doorway gap"), Contacts->HitTarget(DoorTarget));
    TestEqual(TEXT("Doorway pass registers one contact"), Contacts->ContactCount(), 1);
    TestEqual(TEXT("Doorway walls do not stop the centered swing"), State->Phase(), ECombatAttackPhase::Active);

    // A 180-degree blade turn on top of the target and a repeated pass keep one contact.
    MoveContactBlade(Blade, FVector(170.0, 0.0, 0.0), FQuat(FVector::YAxisVector, PI));
    Contacts->ProcessWeaponMotion(1.0f / 120.0f, ECombatContactMode::Full);
    TestFalse(TEXT("Turned blade pose stays finite"), Blade->GetComponentTransform().ContainsNaN());
    TestEqual(TEXT("Turn on top of the target does not duplicate the contact"), Contacts->ContactCount(), 1);
    MoveContactBlade(Blade, FVector::ZeroVector);
    Contacts->ProcessWeaponMotion(1.0f / 120.0f, ECombatContactMode::Full);
    SweepTo(FVector(170.0, 0.0, 0.0));
    TestEqual(TEXT("Repeated doorway pass does not duplicate the contact"), Contacts->ContactCount(), 1);
    TestEqual(TEXT("Turning swing does not get stuck on the doorway"), State->Phase(), ECombatAttackPhase::Active);
    State->AdvanceTime(1.0f);

    // Solid furniture standing in the doorway blocks the swing and the target behind it.
    AActor* Table = SpawnContactTestBox(World, FVector(100.0, 0.0, 0.0), FVector(15.0, 30.0, 50.0), false);
    ResetSwing();
    SweepTo(FVector(170.0, 0.0, 0.0));
    TestEqual(TEXT("Furniture in the doorway stops the swing"), State->Phase(), ECombatAttackPhase::Recovery);
    TestEqual(TEXT("Doorway furniture is an obstacle"), State->CompletionReason(), ECombatAttackPhaseReason::Obstacle);
    TestFalse(TEXT("No contact through doorway furniture"), Contacts->HitTarget(DoorTarget));
    State->AdvanceTime(1.0f);
    Table->SetActorLocation(FVector(0.0, 0.0, -5000.0));

    // A roll inside a 30-unit gap no longer fits (blade half-width 12.5 becomes half-height 21):
    // the attack stops on the doorway wall and the next attack still starts normally.
    SpawnContactTestBox(World, FVector(100.0, -65.0, 0.0), FVector(10.0, 50.0, 100.0), false);
    SpawnContactTestBox(World, FVector(100.0, 65.0, 0.0), FVector(10.0, 50.0, 100.0), false);
    ResetSwing();
    SweepTo(FVector(100.0, 0.0, 0.0));
    TestEqual(TEXT("Blade enters the narrow gap without contact"), State->Phase(), ECombatAttackPhase::Active);
    MoveContactBlade(Blade, FVector(100.0, 0.0, 0.0), FQuat(FVector::XAxisVector, FMath::DegreesToRadians(90.0)));
    Contacts->ProcessWeaponMotion(1.0f / 120.0f, ECombatContactMode::Full);
    TestEqual(TEXT("Roll that no longer fits stops on the doorway"), State->Phase(), ECombatAttackPhase::Recovery);
    TestEqual(TEXT("Doorway roll reason"), State->CompletionReason(), ECombatAttackPhaseReason::Obstacle);
    State->AdvanceTime(1.0f);
    TestEqual(TEXT("Doorway roll returns to idle"), State->Phase(), ECombatAttackPhase::Idle);
    ResetSwing();
    SweepTo(FVector(60.0, 0.0, 0.0));
    TestEqual(TEXT("Next attack starts after the doorway roll"), State->Phase(), ECombatAttackPhase::Active);
    State->AdvanceTime(1.0f);

    World->DestroyWorld(false);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatTwoBladeProxyTest, "AMDM.P3.Weapon.TwoBladeProxyBuildsAndContacts",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::EngineFilter)

bool FCombatTwoBladeProxyTest::RunTest(const FString& Parameters)
{
    // One character per world: another character's capsule blocks the AMDM_Combat channel.
    UWorld* SingleWorld = UWorld::CreateWorld(EWorldType::None, false);
    ACombatLabCharacter* Single = SingleWorld->SpawnActor<ACombatLabCharacter>();
    UGlaiveWeaponComponent* SingleWeapon = Single->GetGlaiveWeapon();
    SingleWeapon->BeginPlay();
    Single->FindComponentByClass<UWeaponContactComponent>()->BeginPlay();
    TestNull(TEXT("Default proxy has no short blade"), SingleWeapon->GetShortBlade());
    TestFalse(TEXT("Default proxy is single-blade"), SingleWeapon->IsTwoBladeProxy());
    TestEqual(TEXT("Default proxy has one contact zone"), Single->FindComponentByClass<UWeaponContactComponent>()->ZoneCount(), 1);
    SingleWorld->DestroyWorld(false);

    UWorld* DualWorld = UWorld::CreateWorld(EWorldType::None, false);
    ACombatLabCharacter* Dual = DualWorld->SpawnActor<ACombatLabCharacter>();
    UGlaiveWeaponComponent* DualWeapon = Dual->GetGlaiveWeapon();
    DualWeapon->bTwoBladeProxy = true;
    DualWeapon->BeginPlay();
    UCombatStateComponent* State = Dual->GetCombatState();
    UWeaponContactComponent* Contacts = Dual->FindComponentByClass<UWeaponContactComponent>();
    Contacts->BeginPlay();
    UStaticMeshComponent* ShortBlade = DualWeapon->GetShortBlade();
    TestNotNull(TEXT("Two-blade proxy builds the short blade"), ShortBlade);
    TestTrue(TEXT("Two-blade proxy is reported"), DualWeapon->IsTwoBladeProxy());
    TestEqual(TEXT("Two-blade proxy has two contact zones"), Contacts->ZoneCount(), 2);
    if (ShortBlade)
    {
        const UStaticMeshComponent* Shaft = DualWeapon->GetShaft();
        const UStaticMeshComponent* LongBlade = DualWeapon->GetBlade();
        const double CubeHalfHeight = 50.0;
        const double ShaftBottom = Shaft->GetRelativeLocation().Z - CubeHalfHeight * Shaft->GetRelativeScale3D().Z;
        const double ShortScaleZ = ShortBlade->GetRelativeScale3D().Z;
        const double ShortTop = ShortBlade->GetRelativeLocation().Z + CubeHalfHeight * ShortScaleZ;
        const double ShortBottom = ShortBlade->GetRelativeLocation().Z - CubeHalfHeight * ShortScaleZ;
        TestTrue(TEXT("Short blade hangs on the weapon pivot"), ShortBlade->GetAttachParent() == DualWeapon->GetPivot());
        TestTrue(TEXT("Short blade caps the lower end of the shaft"), ShortTop > ShaftBottom && ShortTop <= ShaftBottom + 10.0);
        TestTrue(TEXT("Short blade protrudes below the shaft"), ShortBottom < ShaftBottom);
        TestTrue(TEXT("Short blade is shorter than the long blade"), ShortScaleZ < LongBlade->GetRelativeScale3D().Z);
        TestTrue(TEXT("Long blade stays at the upper shaft end"), LongBlade->GetRelativeLocation().Z > Shaft->GetRelativeLocation().Z);
    }

    TestTrue(TEXT("Begin proxy attack"), State->BeginAttack());
    TestTrue(TEXT("Commit proxy attack"), State->CommitAttack(ECombatGestureDirection::Right, ECombatGestureAmplitude::Long));
    State->AdvanceTime(0.151f);
    // The box sits on the short blade, 135 units from the long one: only the short zone can reach it.
    AActor* ShortTarget = SpawnContactTestBox(DualWorld, ShortBlade->GetComponentTransform().GetLocation(), FVector(10.0), true);
    State->AdvanceTime(0.12f);
    TestTrue(TEXT("Short blade zone registers its own contact"), Contacts->HitTarget(ShortTarget));
    TestEqual(TEXT("Proxy attack has exactly one contact"), Contacts->ContactCount(), 1);
    TestEqual(TEXT("Proxy attack is not interrupted"), State->Phase(), ECombatAttackPhase::Active);
    State->AdvanceTime(1.0f);
    DualWorld->DestroyWorld(false);

    // The console switch is the path used for the manual PIE check.
    IConsoleVariable* LabToggle = IConsoleManager::Get().FindConsoleVariable(TEXT("amdm.Lab.TwoBladeProxy"));
    if (!TestNotNull(TEXT("Lab two-blade switch exists"), LabToggle))
    {
        return false;
    }
    const FString PreviousValue = LabToggle->GetString();
    LabToggle->Set(1, ECVF_SetByCode);
    UWorld* ToggleWorld = UWorld::CreateWorld(EWorldType::None, false);
    ACombatLabCharacter* Toggled = ToggleWorld->SpawnActor<ACombatLabCharacter>();
    Toggled->GetGlaiveWeapon()->BeginPlay();
    TestTrue(TEXT("Lab switch builds the two-blade proxy"), Toggled->GetGlaiveWeapon()->IsTwoBladeProxy());
    TestEqual(TEXT("Lab switch registers two contact zones"), Toggled->FindComponentByClass<UWeaponContactComponent>()->ZoneCount(), 2);
    ToggleWorld->DestroyWorld(false);
    LabToggle->Set(*PreviousValue, ECVF_SetByCode);

    return true;
}

#endif
