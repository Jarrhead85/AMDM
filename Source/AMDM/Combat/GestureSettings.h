#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GestureSettings.generated.h"

UCLASS()
class AMDM_API UCombatGestureSettings : public UDataAsset
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gesture")
    float Sensitivity = 0.0025f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gesture")
    float PreviewResponseScale = 0.04f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Gesture")
    float PullbackResponseScale = 0.35f;
};
