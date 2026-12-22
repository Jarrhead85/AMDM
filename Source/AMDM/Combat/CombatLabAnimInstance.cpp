#include "Combat/CombatLabAnimInstance.h"

#include "AMDM.h"
#include "Combat/GlaiveWeaponComponent.h"
#include "Combat/CombatLabCharacter.h"
#include "Components/SkeletalMeshComponent.h"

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
    const FTransform RightGrip = Weapon->GetPrimaryGripWorldTransform();
    const FTransform LeftGrip = Weapon->GetSecondaryGripWorldTransform();
    const FVector DesiredRight = RightGrip.GetLocation();
    const FVector DesiredLeft = LeftGrip.GetLocation();
    const FVector DesiredRightJoint = Mesh->GetBoneLocation(TEXT("lowerarm_r"), EBoneSpaces::WorldSpace);
    const FVector DesiredLeftJoint = Mesh->GetBoneLocation(TEXT("lowerarm_l"), EBoneSpaces::WorldSpace);
    const FRotator DesiredSpine = Weapon->GetSpineRotation();
    const FRotator DesiredRightRotation = RightGrip.GetRotation().Rotator();
    const FRotator DesiredLeftRotation = LeftGrip.GetRotation().Rotator();
    const float Delta = FMath::IsFinite(DeltaSeconds) ? FMath::Max(0.0f, DeltaSeconds) : 0.0f;

    // Hands must follow the weapon exactly: independent smoothing would make them lag the blade.
    RightHandTarget = DesiredRight;
    LeftHandTarget = DesiredLeft;
    RightHandRotation = DesiredRightRotation;
    LeftHandRotation = DesiredLeftRotation;
    RightJointTarget = DesiredRightJoint;
    LeftJointTarget = DesiredLeftJoint;
    SpineRotation = FMath::RInterpTo(SpineRotation, DesiredSpine, Delta, 35.0f);
}

#if WITH_EDITOR
#include "AnimGraphNode_ModifyBone.h"
#include "AnimGraphNode_Root.h"
#include "AnimGraphNode_TwoBoneIK.h"
#include "Editor.h"
#include "HAL/PlatformFileManager.h"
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
        Getter->NodeGuid = FGuid::NewGuid();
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
    const FString Filename = FPackageName::LongPackageNameToFilename(Destination, FPackageName::GetAssetPackageExtension());
    FPlatformFileManager::Get().GetPlatformFile().SetReadOnly(*Filename, false);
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
    int32 InvalidNodes = 0;
    auto IsWired = [](UEdGraphNode* Node, const FName& PinName)
    {
        UEdGraphPin* Pin = Node ? Node->FindPin(PinName, EGPD_Input) : nullptr;
        return Pin && Pin->LinkedTo.Num() > 0;
    };
    for (UEdGraphNode* Node : AnimGraph->Nodes)
    {
        UAnimGraphNode_ModifyBone* Modifier = Cast<UAnimGraphNode_ModifyBone>(Node);
        UAnimGraphNode_TwoBoneIK* IK = Cast<UAnimGraphNode_TwoBoneIK>(Node);
        ExistingSpine += Modifier ? 1 : 0;
        ExistingIK += IK ? 1 : 0;
        if (!Node->NodeGuid.IsValid())
        {
            Node->NodeGuid = FGuid::NewGuid();
        }
        if (Modifier && Modifier->Node.BoneToModify.BoneName != FName(TEXT("spine_02")))
        {
            InvalidNodes += (Modifier->Node.RotationSpace == BCS_WorldSpace && IsWired(Node, TEXT("Alpha"))) ? 0 : 1;
        }
        if (IK)
        {
            const bool bCorrectBone = IK->Node.IKBone.BoneName == FName(TEXT("hand_r")) ||
                IK->Node.IKBone.BoneName == FName(TEXT("hand_l"));
            const bool bCorrectSpaces = IK->Node.EffectorLocationSpace == BCS_WorldSpace &&
                IK->Node.JointTargetLocationSpace == BCS_WorldSpace;
            InvalidNodes += (bCorrectBone && bCorrectSpaces && IsWired(Node, TEXT("Alpha")) &&
                IsWired(Node, TEXT("EffectorLocation")) && IsWired(Node, TEXT("JointTargetLocation"))) ? 0 : 1;
        }
    }
    if (ExistingSpine == 3 && ExistingIK == 2 && InvalidNodes == 0)
    {
        FBlueprintEditorUtils::MarkBlueprintAsModified(Blueprint);
        FKismetEditorUtilities::CompileBlueprint(Blueprint);
        return Assets->SaveAsset(Destination, false);
    }

    for (int32 Index = AnimGraph->Nodes.Num() - 1; Index >= 0; --Index)
    {
        UEdGraphNode* Node = AnimGraph->Nodes[Index];
        if (Cast<UAnimGraphNode_ModifyBone>(Node) || Cast<UAnimGraphNode_TwoBoneIK>(Node))
        {
            for (UEdGraphPin* Pin : Node->Pins)
            {
                Pin->BreakAllPinLinks();
            }
            AnimGraph->RemoveNode(Node);
        }
    }

    UAnimGraphNode_ModifyBone* Spine = NewObject<UAnimGraphNode_ModifyBone>(AnimGraph);
    AnimGraph->AddNode(Spine, false, false);
    Spine->NodeGuid = FGuid::NewGuid();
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
        IK->NodeGuid = FGuid::NewGuid();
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

    auto AddHandRotationModifier = [&](const TCHAR* NodeName, FName HandBone, const TCHAR* RotationProperty)
    {
        UAnimGraphNode_ModifyBone* Modifier = NewObject<UAnimGraphNode_ModifyBone>(AnimGraph, NodeName);
        AnimGraph->AddNode(Modifier, false, false);
        Modifier->NodeGuid = FGuid::NewGuid();
        Modifier->Node.BoneToModify.BoneName = HandBone;
        Modifier->Node.TranslationMode = BMM_Ignore;
        Modifier->Node.RotationMode = BMM_Replace;
        Modifier->Node.ScaleMode = BMM_Ignore;
        Modifier->Node.RotationSpace = BCS_WorldSpace;
        Modifier->AllocateDefaultPins();
        UK2Node_VariableGet* RotationGetter = AddVariableGet(AnimGraph, RotationProperty);
        FindInput(Modifier, TEXT("Rotation"))->MakeLinkTo(FindOutput(RotationGetter, RotationProperty));
        return Modifier;
    };

    UAnimGraphNode_TwoBoneIK* RightIK = AddIK(TEXT("GlaiveRightHandIK"), TEXT("hand_r"), TEXT("RightHandTarget"), TEXT("RightJointTarget"));
    UAnimGraphNode_TwoBoneIK* LeftIK = AddIK(TEXT("GlaiveLeftHandIK"), TEXT("hand_l"), TEXT("LeftHandTarget"), TEXT("LeftJointTarget"));
    UAnimGraphNode_ModifyBone* RightHandModifier = AddHandRotationModifier(TEXT("GlaiveRightHandRotation"), TEXT("hand_r"), TEXT("RightHandRotation"));
    UAnimGraphNode_ModifyBone* LeftHandModifier = AddHandRotationModifier(TEXT("GlaiveLeftHandRotation"), TEXT("hand_l"), TEXT("LeftHandRotation"));
    UK2Node_VariableGet* IKAlphaGetter = AddVariableGet(AnimGraph, TEXT("IKAlpha"));
    const TArray<UEdGraphNode*> ControlledNodes = {Spine, RightIK, LeftIK, RightHandModifier, LeftHandModifier};
    for (UEdGraphNode* Node : ControlledNodes)
    {
        if (UEdGraphPin* AlphaPin = FindInput(Node, TEXT("Alpha")))
        {
            AlphaPin->MakeLinkTo(FindOutput(IKAlphaGetter, TEXT("IKAlpha")));
        }
    }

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
        !Link(TEXT("right IK to right rotation"), FindOutput(RightIK, TEXT("Pose")), FindInput(RightHandModifier, TEXT("ComponentPose"))) ||
        !Link(TEXT("right rotation to left IK"), FindOutput(RightHandModifier, TEXT("Pose")), FindInput(LeftIK, TEXT("ComponentPose"))) ||
        !Link(TEXT("left IK to left rotation"), FindOutput(LeftIK, TEXT("Pose")), FindInput(LeftHandModifier, TEXT("ComponentPose"))) ||
        !Link(TEXT("left rotation to root"), FindOutput(LeftHandModifier, TEXT("Pose")), RootInput))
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
