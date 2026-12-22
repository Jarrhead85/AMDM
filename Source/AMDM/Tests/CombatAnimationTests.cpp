#include "CoreMinimal.h"
#include "AMDM.h"
#include "Misc/AutomationTest.h"
#include "Combat/CombatLabAnimInstance.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "AnimGraphNode_ModifyBone.h"
#include "AnimGraphNode_TwoBoneIK.h"
#include "Animation/AnimBlueprint.h"
#include "Combat/CombatLabCharacter.h"
#include "Combat/GlaiveWeaponComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatAnimationAssetTest, "AMDM.P3.Animation.BuildCombatAnimationAsset",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::EngineFilter)

bool FCombatAnimationAssetTest::RunTest(const FString& Parameters)
{
    TestTrue(TEXT("First build succeeds"), UCombatLabAnimInstance::BuildCombatAnimationAsset());
    TestTrue(TEXT("Repeated build succeeds"), UCombatLabAnimInstance::BuildCombatAnimationAsset());

    UAnimBlueprint* Blueprint = LoadObject<UAnimBlueprint>(nullptr, TEXT("/Game/Combat/Animation/ABP_CombatLab.ABP_CombatLab"));
    TestNotNull(TEXT("Combat animation asset exists"), Blueprint);
    if (!Blueprint)
    {
        return false;
    }
    TestEqual(TEXT("Anim Blueprint uses the combat native parent"), Blueprint->ParentClass.Get(), UCombatLabAnimInstance::StaticClass());

    int32 SpineNodes = 0;
    int32 IKNodes = 0;
    int32 MissingGuids = 0;
    int32 UnwiredInputs = 0;
    int32 WrongBoneSpaces = 0;
    TArray<UEdGraph*> Graphs;
    Blueprint->GetAllGraphs(Graphs);
    for (UEdGraph* Graph : Graphs)
    {
        if (!Graph || Graph->GetName() != TEXT("AnimGraph"))
        {
            continue;
        }
        for (UEdGraphNode* Node : Graph->Nodes)
        {
            UAnimGraphNode_ModifyBone* Modifier = Cast<UAnimGraphNode_ModifyBone>(Node);
            UAnimGraphNode_TwoBoneIK* IK = Cast<UAnimGraphNode_TwoBoneIK>(Node);
            SpineNodes += Modifier ? 1 : 0;
            IKNodes += IK ? 1 : 0;
            MissingGuids += Node->NodeGuid.IsValid() ? 0 : 1;
            if (IK)
            {
                WrongBoneSpaces += (IK->Node.EffectorLocationSpace == BCS_WorldSpace &&
                    IK->Node.JointTargetLocationSpace == BCS_WorldSpace) ? 0 : 1;
                for (const FName PinName : { FName(TEXT("EffectorLocation")), FName(TEXT("JointTargetLocation")), FName(TEXT("Alpha")) })
                {
                    UEdGraphPin* Pin = Node->FindPin(PinName, EGPD_Input);
                    UnwiredInputs += (Pin && Pin->LinkedTo.Num() > 0) ? 0 : 1;
                }
            }
            if (Modifier && Modifier->Node.BoneToModify.BoneName != FName(TEXT("spine_02")))
            {
                WrongBoneSpaces += (Modifier->Node.RotationSpace == BCS_WorldSpace) ? 0 : 1;
                UEdGraphPin* Alpha = Node->FindPin(TEXT("Alpha"), EGPD_Input);
                UnwiredInputs += (Alpha && Alpha->LinkedTo.Num() > 0) ? 0 : 1;
            }
        }
    }
    TestEqual(TEXT("One spine and two hand rotation modifiers"), SpineNodes, 3);
    TestEqual(TEXT("Two hand IK solvers"), IKNodes, 2);
    TestEqual(TEXT("All animation nodes have deterministic GUIDs"), MissingGuids, 0);
    TestEqual(TEXT("Every skeletal control input is wired"), UnwiredInputs, 0);
    TestEqual(TEXT("Bone controllers use world space"), WrongBoneSpaces, 0);
    TestTrue(TEXT("Combat animation blueprint is compiled"), Blueprint->Status == BS_UpToDate);
    return true;
}

// A synthetic automation world does not run the full AnimGraph evaluation pipeline, so this
// test verifies the data path (grip -> IK target) and that both targets are actually reachable.
// The evaluated hand-to-grip gap is reported by UCombatTelemetryComponent and is a PIE check.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatSkeletonGripTest, "AMDM.P3.Animation.SkeletonGripTargetsReachable",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::EngineFilter)

bool FCombatSkeletonGripTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::None, false);
    ACombatLabCharacter* Character = World->SpawnActor<ACombatLabCharacter>();
    USkeletalMeshComponent* Mesh = Character->GetMesh();
    Mesh->RegisterComponent();
    if (UAnimBlueprint* CombatBlueprint = LoadObject<UAnimBlueprint>(nullptr,
        TEXT("/Game/Combat/Animation/ABP_CombatLab.ABP_CombatLab")))
    {
        Mesh->SetAnimInstanceClass(CombatBlueprint->GeneratedClass);
    }
    UGlaiveWeaponComponent* Weapon = Character->GetGlaiveWeapon();
    Weapon->BeginPlay();

    UCombatLabAnimInstance* Anim = Cast<UCombatLabAnimInstance>(Mesh->GetAnimInstance());
    TestNotNull(TEXT("Combat anim instance exists"), Anim);
    if (!Anim)
    {
        World->DestroyWorld(false);
        return false;
    }
    Anim->InitializeAnimation();
    Anim->NativeUpdateAnimation(1.0f / 60.0f);

    const FVector RightGrip = Weapon->GetPrimaryGripWorldLocation();
    const FVector LeftGrip = Weapon->GetSecondaryGripWorldLocation();
    TestTrue(TEXT("Right hand target follows the primary grip"),
        FVector::Distance(Anim->RightHandTarget, RightGrip) < 0.01);
    TestTrue(TEXT("Left hand target follows the secondary grip"),
        FVector::Distance(Anim->LeftHandTarget, LeftGrip) < 0.01);
    TestTrue(TEXT("Right hand orientation follows the grip"),
        FMath::RadiansToDegrees(FQuat(Anim->RightHandRotation).AngularDistance(
            FQuat(Weapon->GetPrimaryGripWorldRotation()))) < 1.0);
    TestTrue(TEXT("Left hand orientation follows the secondary grip"),
        FMath::RadiansToDegrees(FQuat(Anim->LeftHandRotation).AngularDistance(
            FQuat(Weapon->GetSecondaryGripWorldRotation()))) < 1.0);

    const FVector RightReachable = UGlaiveWeaponComponent::ClampGripTarget(
        Mesh, TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r"), Anim->RightHandTarget);
    const FVector LeftReachable = UGlaiveWeaponComponent::ClampGripTarget(
        Mesh, TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"), Anim->LeftHandTarget);
    TestTrue(TEXT("Primary grip is inside the right arm reach"),
        FVector::Distance(RightReachable, Anim->RightHandTarget) < 0.01);
    TestTrue(TEXT("Secondary grip is inside the left arm reach"),
        FVector::Distance(LeftReachable, Anim->LeftHandTarget) < 0.01);

    const FVector RightBone = Mesh->GetBoneLocation(TEXT("hand_r"), EBoneSpaces::WorldSpace);
    const FVector LeftBone = Mesh->GetBoneLocation(TEXT("hand_l"), EBoneSpaces::WorldSpace);
    UE_LOG(LogAMDMCombat, Log, TEXT("Synthetic skeleton snapshot (PIE must confirm): IKAlpha=%.2f RightGap=%.2f LeftGap=%.2f"),
        Anim->IKAlpha, FVector::Distance(RightBone, RightGrip), FVector::Distance(LeftBone, LeftGrip));
    TestTrue(TEXT("IK alpha is active"), Anim->IKAlpha > 0.99f);

    World->DestroyWorld(false);
    return true;
}

#endif
