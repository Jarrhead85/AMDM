#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "Combat/CombatLabAnimInstance.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "AnimGraphNode_ModifyBone.h"
#include "AnimGraphNode_TwoBoneIK.h"
#include "Animation/AnimBlueprint.h"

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
            SpineNodes += Cast<UAnimGraphNode_ModifyBone>(Node) ? 1 : 0;
            IKNodes += Cast<UAnimGraphNode_TwoBoneIK>(Node) ? 1 : 0;
        }
    }
    TestEqual(TEXT("One procedural spine modifier"), SpineNodes, 1);
    TestEqual(TEXT("Two hand IK solvers"), IKNodes, 2);
    return true;
}

#endif
