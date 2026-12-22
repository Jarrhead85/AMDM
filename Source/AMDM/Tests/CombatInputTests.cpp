#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Input/CombatInputComponent.h"
#include "Combat/CombatStateComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatContextTest, "AMDM.P0.Input.ContextAndPriority",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::EngineFilter)

bool FCombatContextTest::RunTest(const FString& Parameters)
{
    UCombatInputComponent* Input = NewObject<UCombatInputComponent>();
    TestTrue(TEXT("Attack acquires input"), Input->BeginAttack());
    TestFalse(TEXT("Existing owner is not preempted"), Input->RequestContexts({ECombatInputContext::Magic}));
    Input->OpenMenu();
    TestEqual(TEXT("Menu preempts"), Input->Owner(), ECombatInputContext::Menu);
    Input->CloseMenu();
    TestTrue(TEXT("Batch priority selects magic"), Input->RequestContexts({ECombatInputContext::Attack, ECombatInputContext::Magic, ECombatInputContext::Guard}));
    TestEqual(TEXT("Magic owns"), Input->Owner(), ECombatInputContext::Magic);
    TestTrue(TEXT("Expected owner releases"), Input->ReleaseContext(ECombatInputContext::Magic));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatCancellationTest, "AMDM.P0.Input.CancelMenuAndFocus",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::EngineFilter)

bool FCombatCancellationTest::RunTest(const FString& Parameters)
{
    UCombatInputComponent* Input = NewObject<UCombatInputComponent>();
    Input->BeginAttack();
    Input->AddGestureDelta(FVector2D(0.5, 0.0));
    Input->CancelPreparation();
    TestFalse(TEXT("Cancelled gesture cannot commit"), Input->ReleaseAttack());
    TestEqual(TEXT("No attack after cancel"), Input->CommitCount(), 0);

    Input->BeginAttack();
    Input->AddGestureDelta(FVector2D(0.5, 0.0));
    Input->OpenMenu();
    Input->CloseMenu();
    TestFalse(TEXT("Menu close has no delayed attack"), Input->ReleaseAttack());
    TestEqual(TEXT("No attack after menu"), Input->CommitCount(), 0);

    Input->BeginAttack();
    Input->AddGestureDelta(FVector2D(0.5, 0.0));
    Input->HandleFocusLoss();
    TestFalse(TEXT("Focus loss clears gesture"), Input->ReleaseAttack());
    TestEqual(TEXT("No attack after focus"), Input->CommitCount(), 0);

    Input->BeginAttack();
    Input->AddGestureDelta(FVector2D(0.5, 0.0));
    TestTrue(TEXT("Gesture commits before menu"), Input->ReleaseAttack());
    Input->OpenMenu();
    Input->CloseMenu();
    TestFalse(TEXT("Committed gesture cannot fire again after menu"), Input->ReleaseAttack());
    TestEqual(TEXT("Commit count stays one after menu"), Input->CommitCount(), 1);
    TestEqual(TEXT("Menu close returns to camera"), Input->Owner(), ECombatInputContext::Camera);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatDirectionsTest, "AMDM.P0.Input.FourDirectionsAndInvalidInput",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::EngineFilter)

bool FCombatDirectionsTest::RunTest(const FString& Parameters)
{
    const TPair<FVector2D, ECombatGestureDirection> Samples[] =
    {
        {FVector2D(0.5, 0.0), ECombatGestureDirection::Right},
        {FVector2D(0.0, 0.5), ECombatGestureDirection::Down},
        {FVector2D(-0.5, 0.0), ECombatGestureDirection::Left},
        {FVector2D(0.0, -0.5), ECombatGestureDirection::Up}
    };
    UCombatInputComponent* Input = NewObject<UCombatInputComponent>();
    for (const auto& Sample : Samples)
    {
        TestTrue(TEXT("Begin"), Input->BeginAttack());
        TestTrue(TEXT("Valid delta"), Input->AddGestureDelta(Sample.Key));
        TestTrue(TEXT("Commit"), Input->ReleaseAttack());
        TestEqual(TEXT("Direction"), Input->LastDirection(), Sample.Value);
        TestTrue(TEXT("Release correction context"), Input->ReleaseContext(ECombatInputContext::Attack));
    }
    Input->BeginAttack();
    Input->AddGestureDelta(FVector2D(0.02, 0.01));
    const double SmallPreviewLength = FMath::Sqrt(0.02 * 0.02 + 0.01 * 0.01);
    const FVector2D ExpectedSmallPreview = FVector2D(0.02, 0.01) * (SmallPreviewLength / (SmallPreviewLength + 0.04));
    TestTrue(TEXT("Preview responds below the commit dead zone"),
        FVector2D::Distance(Input->PreviewVector(), ExpectedSmallPreview) < 1.e-9);
    TestFalse(TEXT("Small preview does not commit"), Input->ReleaseAttack());
    TestEqual(TEXT("Small preview leaves commit count unchanged"), Input->CommitCount(), 4);
    Input->BeginAttack();
    TestFalse(TEXT("NaN rejected"), Input->AddGestureDelta(FVector2D(NAN, 0.0)));
    TestFalse(TEXT("Empty gesture rejected"), Input->ReleaseAttack());
    TestEqual(TEXT("Invalid input never commits"), Input->CommitCount(), 4);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatEightDirectionsTest, "AMDM.P2.Input.EightDirectionsAndThreeAmplitudes",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::EngineFilter)

bool FCombatEightDirectionsTest::RunTest(const FString& Parameters)
{
    const TPair<FVector2D, ECombatGestureDirection> Samples[] =
    {
        {FVector2D(1.0, 0.0), ECombatGestureDirection::Right},
        {FVector2D(1.0, 1.0), ECombatGestureDirection::DownRight},
        {FVector2D(0.0, 1.0), ECombatGestureDirection::Down},
        {FVector2D(-1.0, 1.0), ECombatGestureDirection::DownLeft},
        {FVector2D(-1.0, 0.0), ECombatGestureDirection::Left},
        {FVector2D(-1.0, -1.0), ECombatGestureDirection::UpLeft},
        {FVector2D(0.0, -1.0), ECombatGestureDirection::Up},
        {FVector2D(1.0, -1.0), ECombatGestureDirection::UpRight}
    };
    UCombatInputComponent* Input = NewObject<UCombatInputComponent>();
    for (const auto& Sample : Samples)
    {
        TestTrue(TEXT("Begin"), Input->BeginAttack());
        TestTrue(TEXT("Valid diagonal or cardinal delta"), Input->AddGestureDelta(Sample.Key));
        TestTrue(TEXT("Commit"), Input->ReleaseAttack());
        TestEqual(TEXT("Eight-way direction"), Input->LastDirection(), Sample.Value);
        TestEqual(TEXT("Long amplitude"), Input->LastAmplitude(), ECombatGestureAmplitude::Long);
        TestTrue(TEXT("Mouse held through correction window"), Input->ReleaseContext(ECombatInputContext::Attack));
    }

    Input->BeginAttack();
    Input->AddGestureDelta(FVector2D(0.5, 0.0));
    TestTrue(TEXT("Preview starts at exact gesture angle"),
        FVector2D::Distance(Input->PreviewVector(), FVector2D(0.5 * (0.5 / 0.54), 0.0)) < 0.001);
    Input->AddGestureDelta(FVector2D(0.0, 0.1));
    const double PreviewLength = FMath::Sqrt(0.5 * 0.5 + 0.1 * 0.1);
    const FVector2D ExpectedPreview = FVector2D(0.5, 0.1) * (PreviewLength / (PreviewLength + 0.04));
    TestTrue(TEXT("Preview is continuous between sectors"),
        FVector2D::Distance(Input->PreviewVector(), ExpectedPreview) < 1.e-9);
    TestEqual(TEXT("Continuous preview keeps committed sector resolution"), Input->PreviewDirection(), ECombatGestureDirection::Right);
    Input->CancelPreparation();

    Input->BeginAttack();
    Input->AddGestureDelta(FVector2D(1.e-8, -1.e-8));
    TestTrue(TEXT("Preview converges to neutral orientation at zero displacement"), Input->PreviewVector().Length() < 0.001);
    TestFalse(TEXT("Near-zero preview cannot commit"), Input->ReleaseAttack());
    Input->CancelPreparation();

    const TPair<double, ECombatGestureAmplitude> Amplitudes[] =
    {
        {0.2, ECombatGestureAmplitude::Short},
        {0.5, ECombatGestureAmplitude::Medium},
        {1.0, ECombatGestureAmplitude::Long}
    };
    for (const auto& Sample : Amplitudes)
    {
        Input->BeginAttack();
        Input->AddGestureDelta(FVector2D(Sample.Key, 0.0));
        TestTrue(TEXT("Amplitude commit"), Input->ReleaseAttack());
        TestEqual(TEXT("Three amplitudes"), Input->LastAmplitude(), Sample.Value);
        Input->ReleaseContext(ECombatInputContext::Attack);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatCorrectionTest, "AMDM.P2.Combat.CorrectionAndContinuousTransitions",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::EngineFilter)

bool FCombatCorrectionTest::RunTest(const FString& Parameters)
{
    UCombatStateComponent* State = NewObject<UCombatStateComponent>();
    State->BeginAttack();
    State->CommitAttack(ECombatGestureDirection::DownRight, ECombatGestureAmplitude::Medium);
    TestTrue(TEXT("Correction accepted in release"), State->CorrectAttack(30.0));
    TestEqual(TEXT("Correction is clamped to fifteen degrees"), State->TrajectoryYaw(), 60.0);
    State->AdvanceTime(0.121f);
    TestEqual(TEXT("Release enters active"), State->Phase(), ECombatAttackPhase::Active);
    TestFalse(TEXT("Correction rejected in active"), State->CorrectAttack(-5.0));
    TestEqual(TEXT("Corrected yaw remains stable"), State->TrajectoryYaw(), 60.0);
    TestFalse(TEXT("NaN correction rejected"), State->CorrectAttack(NAN));
    State->AdvanceTime(1.0f);

    for (const int32 FPS : {30, 60, 120})
    {
        for (int32 Repeat = 0; Repeat < 100; ++Repeat)
        {
            int32 TransitionCount = 0;
            State->OnPhaseChanged.Clear();
            State->OnPhaseChanged.AddLambda([&TransitionCount](ECombatAttackPhase, ECombatGestureDirection)
            {
                ++TransitionCount;
            });
            TestTrue(TEXT("Repeated begin"), State->BeginAttack());
            TestTrue(TEXT("Repeated commit"), State->CommitAttack(ECombatGestureDirection::UpLeft, ECombatGestureAmplitude::Long));
            for (int32 Frame = 0; Frame < FPS; ++Frame)
            {
                State->AdvanceTime(1.0f / FPS);
            }
            TestEqual(TEXT("All intermediate transitions observed"), TransitionCount, 5);
            TestEqual(TEXT("Identical final state"), State->Phase(), ECombatAttackPhase::Idle);
            TestEqual(TEXT("Direction remains stable"), State->Direction(), ECombatGestureDirection::UpLeft);
        }
    }
    return true;
}

#endif
