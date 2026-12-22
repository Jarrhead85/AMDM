#include "CoreMinimal.h"
#include "AMDM.h"
#include "Misc/AutomationTest.h"
#include "Combat/WeaponContactComponent.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Components/StaticMeshComponent.h"
#include "Editor.h"
#include "Engine/World.h"

namespace
{
    const TCHAR* const LabMapPackage = TEXT("/Game/Maps/L_CombatLab");

    AActor* FindLabActor(const UWorld* World, const TCHAR* Label)
    {
        for (AActor* Actor : World->PersistentLevel->Actors)
        {
            if (Actor && Actor->GetActorLabel() == Label)
            {
                return Actor;
            }
        }
        return nullptr;
    }

    UStaticMeshComponent* LabBlock(const AActor* Actor)
    {
        return Actor ? Actor->FindComponentByClass<UStaticMeshComponent>() : nullptr;
    }

    FBox LabBlockBox(const AActor* Actor)
    {
        const UStaticMeshComponent* Block = LabBlock(Actor);
        return Block && Block->GetStaticMesh()
            ? FBox::BuildAABB(Block->Bounds.Origin, Block->Bounds.BoxExtent)
            : FBox(ForceInit);
    }
}

// Validates the placed greybox of L_CombatLab sector C (Scripts/create_combat_lab.py), not a
// spawned proxy. The documented automation command starts the editor on the lab map.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatLabMapContactsTest, "AMDM.P3.Map.LabSectorCContactData",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::CommandletContext | EAutomationTestFlags::EngineFilter)

bool FCombatLabMapContactsTest::RunTest(const FString& Parameters)
{
    UWorld* World = GEditor ? GEditor->GetEditorWorldContext().World() : nullptr;
    if (!TestNotNull(TEXT("Editor world is available"), World))
    {
        return false;
    }
    if (!TestEqual(TEXT("Editor world is L_CombatLab"), World->GetPackage()->GetName(), FString(LabMapPackage)))
    {
        return false;
    }

    auto Require = [&](const TCHAR* Label) -> AActor*
    {
        AActor* Actor = FindLabActor(World, Label);
        TestNotNull(*FString::Printf(TEXT("Lab actor %s is placed"), Label), Actor);
        return Actor;
    };
    auto BlocksWeaponChannel = [&](const AActor* Actor)
    {
        const UStaticMeshComponent* Block = LabBlock(Actor);
        return Block && Block->GetCollisionResponseToChannel(ECC_GameTraceChannel1) == ECR_Block;
    };

    for (const TCHAR* TargetLabel : {TEXT("B_Target"), TEXT("C_Target_Behind_Wall"), TEXT("C_Doorway_Target"),
         TEXT("C_Table_Target"), TEXT("C_Light_Target")})
    {
        AActor* Target = Require(TargetLabel);
        TestTrue(*FString::Printf(TEXT("%s is a combat target"), TargetLabel),
            Target && Target->ActorHasTag(TEXT("CombatTarget")));
    }

    for (const TCHAR* SolidLabel : {TEXT("C_Wall"), TEXT("C_Doorway_Wall_A"), TEXT("C_Doorway_Wall_B"), TEXT("C_Table")})
    {
        AActor* Solid = Require(SolidLabel);
        const bool bSolid = Solid && BlocksWeaponChannel(Solid) &&
            UWeaponContactComponent::HardnessOf(Solid) == ECombatObstacleHardness::Solid &&
            !Solid->ActorHasTag(TEXT("CombatTarget"));
        TestTrue(*FString::Printf(TEXT("%s blocks the weapon channel as solid obstacle"), SolidLabel), bSolid);
    }

    AActor* Screen = Require(TEXT("C_Screen_Light"));
    TestTrue(TEXT("Light screen still blocks the weapon channel"), Screen && BlocksWeaponChannel(Screen));
    TestTrue(TEXT("Light screen is classified as light furniture"),
        Screen && UWeaponContactComponent::HardnessOf(Screen) == ECombatObstacleHardness::Light);

    AActor* Decor = Require(TEXT("C_Decor"));
    const UStaticMeshComponent* DecorBlock = LabBlock(Decor);
    TestEqual(TEXT("Decor uses the lab decor profile"), DecorBlock ? DecorBlock->GetCollisionProfileName().ToString() : FString(),
        FString(TEXT("AMDM_Decor")));
    TestTrue(TEXT("Decor ignores the weapon channel"),
        DecorBlock && DecorBlock->GetCollisionResponseToChannel(ECC_GameTraceChannel1) == ECR_Ignore);
    TestFalse(TEXT("Decor is not a target"), Decor && Decor->ActorHasTag(TEXT("CombatTarget")));

    // Doorway: two walls in one plane, the target centred in the gap and behind it.
    AActor* WallA = Require(TEXT("C_Doorway_Wall_A"));
    AActor* WallB = Require(TEXT("C_Doorway_Wall_B"));
    const FBox BoxA = LabBlockBox(WallA);
    const FBox BoxB = LabBlockBox(WallB);
    const FBox DoorwayTarget = LabBlockBox(FindLabActor(World, TEXT("C_Doorway_Target")));
    const double Gap = BoxB.Min.Y - BoxA.Max.Y;
    TestTrue(TEXT("Doorway gap fits the blade and is not a hall"), Gap > 60.0 && Gap < 200.0);
    TestTrue(TEXT("Doorway walls stand in one plane"), BoxA.Min.X < BoxB.Max.X && BoxB.Min.X < BoxA.Max.X);
    TestTrue(TEXT("Doorway target is centred in the gap"),
        DoorwayTarget.GetCenter().Y > BoxA.Max.Y && DoorwayTarget.GetCenter().Y < BoxB.Min.Y);
    TestTrue(TEXT("Doorway target stands behind the doorway"), DoorwayTarget.Min.X > FMath::Max(BoxA.Max.X, BoxB.Max.X));
    const FBox DecorBox = LabBlockBox(Decor);
    TestTrue(TEXT("Decor hangs inside the doorway gap"),
        DecorBox.Min.Y > BoxA.Max.Y && DecorBox.Max.Y < BoxB.Min.Y &&
        DecorBox.Min.X < FMath::Max(BoxA.Max.X, BoxB.Max.X) && DecorBox.Max.X > FMath::Min(BoxA.Min.X, BoxB.Min.X));

    // Light screen and table stand between a reachable spot and their targets.
    const FBox ScreenBox = LabBlockBox(Screen);
    const FBox LightTarget = LabBlockBox(FindLabActor(World, TEXT("C_Light_Target")));
    TestTrue(TEXT("Light screen stands in front of its target"),
        LightTarget.Max.X < ScreenBox.Min.X && LightTarget.Min.Y < ScreenBox.Max.Y && LightTarget.Max.Y > ScreenBox.Min.Y &&
        LightTarget.Min.Z < ScreenBox.Max.Z && LightTarget.Max.Z > ScreenBox.Min.Z);
    const FBox TableBox = LabBlockBox(FindLabActor(World, TEXT("C_Table")));
    const FBox TableTarget = LabBlockBox(FindLabActor(World, TEXT("C_Table_Target")));
    TestTrue(TEXT("Table stands in front of its target"),
        TableTarget.Max.X <= TableBox.Min.X + 1.0 && TableTarget.Min.Y < TableBox.Max.Y && TableTarget.Max.Y > TableBox.Min.Y);

    return true;
}

#endif
