#include "Combat/CombatLabAnimInstance.h"

#include "AMDM.h"
#include "Combat/GlaiveWeaponComponent.h"
#include "Combat/CombatLabCharacter.h"
#include "Components/SkeletalMeshComponent.h"

namespace
{
    FVector ClampHandTarget(const USkeletalMeshComponent* Mesh, FName ShoulderBone, const FVector& Target)
    {
        if (!Mesh || Target.ContainsNaN())
        {
            return FVector::ZeroVector;
        }
        const FVector Shoulder = Mesh->GetBoneLocation(ShoulderBone, EBoneSpaces::WorldSpace);
        const FVector Offset = Target - Shoulder;
        if (Offset.ContainsNaN() || Offset.SizeSquared() < 1.0)
        {
            return Target;
        }
        return Shoulder + Offset.GetClampedToMaxSize(55.0);
    }
}

void UCombatLabAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
    Super::NativeUpdateAnimation(DeltaSeconds);

    ACombatLabCharacter* Character = Cast<ACombatLabCharacter>(TryGetPawnOwner());
    UGlaiveWeaponComponent* Weapon = Character ? Character->FindComponentByClass<UGlaiveWeaponComponent>() : nullptr;
    USkeletalMeshComponent* Mesh = GetOwningComponent();
    if (!Weapon || !Mesh)
    {
        IKAlpha = 0.0f;
        return;
    }

    IKAlpha = 1.0f;
    const FVector DesiredRight = ClampHandTarget(Mesh, TEXT("upperarm_r"), Weapon->GetPrimaryGripWorldLocation());
    const FVector DesiredLeft = ClampHandTarget(Mesh, TEXT("upperarm_l"), Weapon->GetSecondaryGripWorldLocation());
    const FVector DesiredRightJoint = Mesh->GetBoneLocation(TEXT("lowerarm_r"), EBoneSpaces::WorldSpace);
    const FVector DesiredLeftJoint = Mesh->GetBoneLocation(TEXT("lowerarm_l"), EBoneSpaces::WorldSpace);
    const FRotator DesiredSpine = Weapon->GetSpineRotation();
    const float Delta = FMath::IsFinite(DeltaSeconds) ? FMath::Max(0.0f, DeltaSeconds) : 0.0f;

    if (RightHandTarget.IsNearlyZero() && DesiredRight.SizeSquared() > 0.0)
    {
        RightHandTarget = DesiredRight;
        LeftHandTarget = DesiredLeft;
        RightJointTarget = DesiredRightJoint;
        LeftJointTarget = DesiredLeftJoint;
        SpineRotation = DesiredSpine;
        return;
    }

    RightHandTarget = FMath::VInterpTo(RightHandTarget, DesiredRight, Delta, 14.0f);
    LeftHandTarget = FMath::VInterpTo(LeftHandTarget, DesiredLeft, Delta, 14.0f);
    RightJointTarget = DesiredRightJoint;
    LeftJointTarget = DesiredLeftJoint;
    SpineRotation = FMath::RInterpTo(SpineRotation, DesiredSpine, Delta, 12.0f);
}

#if WITH_EDITOR
#include "AnimGraphNode_ModifyBone.h"
#include "AnimGraphNode_Root.h"
#include "AnimGraphNode_TwoBoneIK.h"
#include "Editor.h"
#include "Animation/AnimBlueprint.h"
#include "K2Node_VariableGet.h"
#include "Misc/PackageName.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Subsystems/EditorAssetSubsystem.h"
#include "UObject/SavePackage.h"

namespace
{
    UEdGraphPin* FindInput(UEdGraphNode* Node, const FName& Name)
    {
        return Node ? Node->FindPin(Name, EGPD_Input) : nullptr;
    }

    UEdGraphPin* FindOutput(UEdGraphNode* Node, const FName& Name)
    {
        return Node ? Node->FindPin(Name, EGPD_Output) : nullptr;
    }

    UK2Node_VariableGet* AddVariableGet(UEdGraph* Graph, const FName& VariableName)
    {
        UK2Node_VariableGet* Getter = NewObject<UK2Node_VariableGet>(Graph);
        Graph->AddNode(Getter, false, false);
        Getter->VariableReference.SetFromField<FProperty>(FindFieldChecked<FProperty>(UCombatLabAnimInstance::StaticClass(), VariableName), true, UCombatLabAnimInstance::StaticClass());
        Getter->AllocateDefaultPins();
        return Getter;
    }
}

bool UCombatLabAnimInstance::BuildCombatAnimationAsset()
{
    const FString Destination = TEXT("/Game/Combat/Animation/ABP_CombatLab");
    UEditorAssetSubsystem* Assets = GEditor ? GEditor->GetEditorSubsystem<UEditorAssetSubsystem>() : nullptr;
    if (!Assets)
    {
        return false;
    }
    if (!Assets->DoesAssetExist(Destination) && !Assets->DuplicateAsset(
        TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed"), Destination))
    {
        return false;
    }

    UAnimBlueprint* Blueprint = LoadObject<UAnimBlueprint>(nullptr, *Destination);
    if (!Blueprint)
    {
        return false;
    }
    Blueprint->ParentClass = StaticClass();

    TArray<UEdGraph*> Graphs;
    Blueprint->GetAllGraphs(Graphs);
    UEdGraph* AnimGraph = nullptr;
    for (UEdGraph* Graph : Graphs)
    {
        if (Graph && Graph->GetName() == TEXT("AnimGraph"))
        {
            AnimGraph = Graph;
            break;
        }
    }
    if (!AnimGraph)
    {
        return false;
    }

    UAnimGraphNode_Root* Root = nullptr;
    for (UEdGraphNode* Node : AnimGraph->Nodes)
    {
        if (UAnimGraphNode_Root* Candidate = Cast<UAnimGraphNode_Root>(Node))
        {
            Root = Candidate;
            break;
        }
    }
    if (!Root)
    {
        return false;
    }

    int32 ExistingSpine = 0;
    int32 ExistingIK = 0;
    for (UEdGraphNode* Node : AnimGraph->Nodes)
    {
        ExistingSpine += Cast<UAnimGraphNode_ModifyBone>(Node) ? 1 : 0;
        ExistingIK += Cast<UAnimGraphNode_TwoBoneIK>(Node) ? 1 : 0;
    }
    if (ExistingSpine == 1 && ExistingIK == 2)
    {
        return true;
    }

    UAnimGraphNode_ModifyBone* Spine = NewObject<UAnimGraphNode_ModifyBone>(AnimGraph);
    AnimGraph->AddNode(Spine, false, false);
    Spine->Node.BoneToModify.BoneName = TEXT("spine_02");
    Spine->Node.TranslationMode = BMM_Ignore;
    Spine->Node.RotationMode = BMM_Additive;
    Spine->Node.ScaleMode = BMM_Ignore;
    Spine->Node.RotationSpace = BCS_BoneSpace;
    Spine->AllocateDefaultPins();
    UK2Node_VariableGet* SpineGetter = AddVariableGet(AnimGraph, TEXT("SpineRotation"));
    FindInput(Spine, TEXT("Rotation"))->MakeLinkTo(FindOutput(SpineGetter, TEXT("SpineRotation")));

    auto AddIK = [&](const TCHAR* NodeName, FName HandBone, const TCHAR* TargetProperty, const TCHAR* JointProperty)
    {
        UAnimGraphNode_TwoBoneIK* IK = NewObject<UAnimGraphNode_TwoBoneIK>(AnimGraph, NodeName);
        AnimGraph->AddNode(IK, false, false);
        IK->Node.IKBone.BoneName = HandBone;
        IK->Node.EffectorLocationSpace = BCS_WorldSpace;
        IK->Node.JointTargetLocationSpace = BCS_WorldSpace;
        IK->Node.bAllowStretching = true;
        IK->Node.StartStretchRatio = 0.9;
        IK->Node.MaxStretchScale = 1.05;
        IK->Node.bMaintainEffectorRelRot = true;
        IK->Node.bAllowTwist = false;
        IK->AllocateDefaultPins();
        UK2Node_VariableGet* TargetGetter = AddVariableGet(AnimGraph, TargetProperty);
        UK2Node_VariableGet* JointGetter = AddVariableGet(AnimGraph, JointProperty);
        FindInput(IK, TEXT("EffectorLocation"))->MakeLinkTo(FindOutput(TargetGetter, TargetProperty));
        FindInput(IK, TEXT("JointTargetLocation"))->MakeLinkTo(FindOutput(JointGetter, JointProperty));
        return IK;
    };

    UAnimGraphNode_TwoBoneIK* RightIK = AddIK(TEXT("GlaiveRightHandIK"), TEXT("hand_r"), TEXT("RightHandTarget"), TEXT("RightJointTarget"));
    UAnimGraphNode_TwoBoneIK* LeftIK = AddIK(TEXT("GlaiveLeftHandIK"), TEXT("hand_l"), TEXT("LeftHandTarget"), TEXT("LeftJointTarget"));

    UEdGraphPin* RootInput = FindInput(Root, TEXT("Result"));
    if (!RootInput)
    {
        RootInput = FindInput(Root, TEXT("InPose"));
    }
    if (!RootInput)
    {
        UE_LOG(LogAMDMCombat, Error, TEXT("Combat animation build: output pose pin not found"));
        return false;
    }
    if (RootInput->LinkedTo.Num() == 0)
    {
        UE_LOG(LogAMDMCombat, Error, TEXT("Combat animation build: output pose pin %s has no base link"), *RootInput->PinName.ToString());
        return false;
    }
    auto Link = [](const TCHAR* Stage, UEdGraphPin* Source, UEdGraphPin* Destination)
    {
        if (!Source || !Destination)
        {
            UE_LOG(LogAMDMCombat, Error, TEXT("Combat animation build: %s source=%s destination=%s"), Stage,
                Source ? *Source->PinName.ToString() : TEXT("null"),
                Destination ? *Destination->PinName.ToString() : TEXT("null"));
            return false;
        }
        Source->MakeLinkTo(Destination);
        return true;
    };
    UEdGraphPin* BasePose = RootInput->LinkedTo[0];
    RootInput->BreakAllPinLinks();
    if (!Link(TEXT("base to spine"), BasePose, FindInput(Spine, TEXT("ComponentPose"))) ||
        !Link(TEXT("spine to right IK"), FindOutput(Spine, TEXT("Pose")), FindInput(RightIK, TEXT("ComponentPose"))) ||
        !Link(TEXT("right IK to left IK"), FindOutput(RightIK, TEXT("Pose")), FindInput(LeftIK, TEXT("ComponentPose"))) ||
        !Link(TEXT("left IK to root"), FindOutput(LeftIK, TEXT("Pose")), RootInput))
    {
        UE_LOG(LogAMDMCombat, Error, TEXT("Combat animation build: failed to link pose chain"));
        return false;
    }

    FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
    FKismetEditorUtilities::CompileBlueprint(Blueprint);
    const bool bSaved = Assets->SaveAsset(Destination, false);
    UE_LOG(LogAMDMCombat, Log, TEXT("Combat animation asset save: %s (%s)"), *Destination, bSaved ? TEXT("succeeded") : TEXT("failed"));
    return bSaved;
}
#endif
