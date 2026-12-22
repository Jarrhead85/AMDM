#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "CombatLabAnimInstance.generated.h"

UCLASS()
class UCombatLabAnimInstance : public UAnimInstance
{
    GENERATED_BODY()

public:
    virtual void NativeUpdateAnimation(float DeltaSeconds) override;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Animation")
    FVector RightHandTarget = FVector::ZeroVector;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Animation")
    FVector LeftHandTarget = FVector::ZeroVector;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Animation")
    FVector RightJointTarget = FVector::ZeroVector;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Animation")
    FVector LeftJointTarget = FVector::ZeroVector;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Animation")
    FRotator SpineRotation = FRotator::ZeroRotator;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Animation")
    FRotator RightHandRotation = FRotator::ZeroRotator;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Animation")
    FRotator LeftHandRotation = FRotator::ZeroRotator;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Combat|Animation")
    float IKAlpha = 1.0f;

#if WITH_EDITOR
    static bool BuildCombatAnimationAsset();
#endif
};
