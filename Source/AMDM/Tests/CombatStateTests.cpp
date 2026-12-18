#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/GlaiveMotion.h"
#include "Combat/WeaponContactComponent.h"
#include "Combat/CombatLabCharacter.h"
#include "Combat/GlaiveWeaponComponent.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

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
        Box->SetCollisionResponseToChannel(ECC_GameTraceChannel1, ECR_Block);
        Box->RegisterComponent();
        Actor->SetActorLocation(Location);
        if (bTarget)
        {
            Actor->Tags.Add(TEXT("CombatTarget"));
        }
        return Actor;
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
    AActor* AngularTarget = SpawnContactTestBox(World, FVector(0.0, -21.0, 0.0), FVector(6.0), true);

    TestTrue(TEXT("Begin angular attack"), State->BeginAttack());
    TestTrue(TEXT("Commit angular attack"), State->CommitAttack(ECombatGestureDirection::Right, ECombatGestureAmplitude::Long));
    State->AdvanceTime(0.151f);
    TestEqual(TEXT("Angular test is active"), State->Phase(), ECombatAttackPhase::Active);
    Blade->SetWorldTransform(FTransform(FRotator::ZeroRotator, FVector::ZeroVector));
    Contacts->ProcessWeaponMotion(1.0f / 120.0f, ECombatContactMode::Full);
    Blade->SetWorldTransform(FTransform(FRotator(0.0, 0.0, 180.0), FVector::ZeroVector));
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

#endif
