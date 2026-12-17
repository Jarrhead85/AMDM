#include "Combat/CombatLabCharacter.h"

#include "AMDM.h"
#include "Camera/CameraComponent.h"
#include "Combat/CombatLabPlayerController.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/WeaponContactComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Input/CombatInputComponent.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "EngineUtils.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimBlueprint.h"
#include "UObject/ConstructorHelpers.h"

ACombatLabCharacter::ACombatLabCharacter()
{
    PrimaryActorTick.bCanEverTick = true;
    SetTickableWhenPaused(true);
    GetCapsuleComponent()->InitCapsuleSize(42.0f, 96.0f);
    bUseControllerRotationPitch = false;
    bUseControllerRotationYaw = false;
    bUseControllerRotationRoll = false;

    GetCharacterMovement()->bOrientRotationToMovement = true;
    GetCharacterMovement()->RotationRate = FRotator(0.0f, 500.0f, 0.0f);
    GetCharacterMovement()->MaxWalkSpeed = 450.0f;
    GetCharacterMovement()->BrakingDecelerationWalking = 2000.0f;

    static ConstructorHelpers::FObjectFinder<USkeletalMesh> Mannequin(
        TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
    if (Mannequin.Succeeded())
    {
        GetMesh()->SetSkeletalMesh(Mannequin.Object);
        GetMesh()->SetRelativeLocationAndRotation(FVector(0.0, 0.0, -97.0), FRotator(0.0, -90.0, 0.0));
    }
    static ConstructorHelpers::FObjectFinder<UAnimBlueprint> MannequinAnimation(
        TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed"));
    if (MannequinAnimation.Succeeded())
    {
        GetMesh()->SetAnimInstanceClass(MannequinAnimation.Object->GeneratedClass);
    }

    CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
    CameraBoom->SetupAttachment(RootComponent);
    CameraBoom->TargetArmLength = 280.0f;
    CameraBoom->SocketOffset = FVector(0.0, 55.0, 55.0);
    CameraBoom->bUsePawnControlRotation = true;
    CameraBoom->ProbeSize = 12.0f;

    FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
    FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
    FollowCamera->bUsePawnControlRotation = false;

    CombatInput = CreateDefaultSubobject<UCombatInputComponent>(TEXT("CombatInput"));
    CombatState = CreateDefaultSubobject<UCombatStateComponent>(TEXT("CombatState"));
    WeaponContacts = CreateDefaultSubobject<UWeaponContactComponent>(TEXT("WeaponContacts"));

    DebugGlaivePivot = CreateDefaultSubobject<USceneComponent>(TEXT("DebugGlaivePivot"));
    DebugGlaivePivot->SetupAttachment(GetMesh(), TEXT("hand_r"));
    DebugGlaiveShaft = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DebugGlaiveShaft"));
    DebugGlaiveShaft->SetupAttachment(DebugGlaivePivot);
    DebugGlaiveShaft->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    DebugGlaiveShaft->SetRelativeLocation(FVector(0.0, 0.0, 45.0));
    DebugGlaiveShaft->SetRelativeScale3D(FVector(0.025, 0.025, 1.35));
    DebugGlaiveBlade = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("DebugGlaiveBlade"));
    DebugGlaiveBlade->SetupAttachment(DebugGlaivePivot);
    DebugGlaiveBlade->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    DebugGlaiveBlade->SetRelativeLocation(FVector(0.0, 12.0, 115.0));
    DebugGlaiveBlade->SetRelativeScale3D(FVector(0.035, 0.25, 0.42));

    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (Cylinder.Succeeded())
    {
        DebugGlaiveShaft->SetStaticMesh(Cylinder.Object);
    }
    if (Cube.Succeeded())
    {
        DebugGlaiveBlade->SetStaticMesh(Cube.Object);
    }

    InputMapping = CreateDefaultSubobject<UInputMappingContext>(TEXT("CombatLabMapping"));

    MoveAction = CreateDefaultSubobject<UInputAction>(TEXT("MoveAction"));
    MoveAction->ValueType = EInputActionValueType::Axis2D;
    LookAction = CreateDefaultSubobject<UInputAction>(TEXT("LookAction"));
    LookAction->ValueType = EInputActionValueType::Axis2D;
    GestureAction = CreateDefaultSubobject<UInputAction>(TEXT("GestureAction"));
    CancelAction = CreateDefaultSubobject<UInputAction>(TEXT("CancelAction"));
    CameraModeAction = CreateDefaultSubobject<UInputAction>(TEXT("CameraModeAction"));
    MenuAction = CreateDefaultSubobject<UInputAction>(TEXT("MenuAction"));

    auto MapMovement = [this](FKey Key, bool bNegate, bool bSwizzle)
    {
        FEnhancedActionKeyMapping& Mapping = InputMapping->MapKey(MoveAction, Key);
        if (bNegate)
        {
            Mapping.Modifiers.Add(NewObject<UInputModifierNegate>(InputMapping));
        }
        if (bSwizzle)
        {
            UInputModifierSwizzleAxis* Swizzle = NewObject<UInputModifierSwizzleAxis>(InputMapping);
            Swizzle->Order = EInputAxisSwizzle::YXZ;
            Mapping.Modifiers.Add(Swizzle);
        }
    };
    MapMovement(EKeys::W, false, true);
    MapMovement(EKeys::S, true, true);
    MapMovement(EKeys::A, true, false);
    MapMovement(EKeys::D, false, false);
    InputMapping->MapKey(LookAction, EKeys::Mouse2D);
    InputMapping->MapKey(GestureAction, EKeys::LeftMouseButton);
    InputMapping->MapKey(CancelAction, EKeys::Q);
    InputMapping->MapKey(CameraModeAction, EKeys::Tab);
    InputMapping->MapKey(MenuAction, EKeys::Escape);
}

void ACombatLabCharacter::BeginPlay()
{
    Super::BeginPlay();
    WeaponContacts->SetBlade(DebugGlaiveBlade);
    AddTickPrerequisiteComponent(CombatState);
    WeaponContacts->AddTickPrerequisiteActor(this);
    GlaiveMotion.Reset(FTransform::Identity);
    CombatState->OnPhaseChanged.AddLambda([this](ECombatAttackPhase Phase, ECombatGestureDirection)
    {
        if (Phase == ECombatAttackPhase::Active || Phase == ECombatAttackPhase::Idle)
        {
            CombatInput->ReleaseContext(ECombatInputContext::Attack);
        }
    });
}

void ACombatLabCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    double DirectionAngle = CombatState->TrajectoryYaw();
    if (CombatState->Phase() == ECombatAttackPhase::Windup)
    {
        DirectionAngle = CombatInput->PreviewYaw();
    }
    const FTransform GlaivePose = GlaiveMotion.Advance(CombatState->Phase(), CombatState->PhaseProgress(),
        DirectionAngle, CombatState->Amplitude(), DeltaSeconds, CombatInput->GestureDisplacement().Length());
    DebugGlaivePivot->SetRelativeLocation(FVector::ZeroVector);
    DebugGlaivePivot->SetWorldRotation(GetActorTransform().TransformRotation(GlaivePose.GetRotation()).Rotator());
    if (GEngine && GetWorld() && GetWorld()->IsGameWorld())
    {
        GEngine->AddOnScreenDebugMessage(1002, 0.0f, FColor::Yellow,
            FString::Printf(TEXT("P3 MOTION | Phase: %s | Direction: %s | Amplitude: %s | Yaw: %.1f | AttackId: %u | Targets: %d | Gate: %s"),
                *StaticEnum<ECombatAttackPhase>()->GetNameStringByValue(static_cast<int64>(CombatState->Phase())),
                *StaticEnum<ECombatGestureDirection>()->GetNameStringByValue(static_cast<int64>(CombatState->Direction())),
                *StaticEnum<ECombatGestureAmplitude>()->GetNameStringByValue(static_cast<int64>(CombatState->Amplitude())),
                CombatState->TrajectoryYaw(), WeaponContacts->AttackId(), WeaponContacts->ContactCount(),
                CombatState->CanApplyDamage() ? TEXT("Active only") : TEXT("Closed")));
    }

    if (!bTargetAccompaniment || CombatInput->IsMenuOpen())
    {
        return;
    }

    AActor* Target = FindTarget();
    if (!Target)
    {
        bTargetAccompaniment = false;
        UE_LOG(LogAMDMCombat, Warning, TEXT("Target accompaniment disabled: no CombatTarget actor"));
        return;
    }
    if (AController* TargetController = GetController())
    {
        const FRotator Desired = (Target->GetActorLocation() + FVector(0.0, 0.0, 60.0) - FollowCamera->GetComponentLocation()).Rotation();
        TargetController->SetControlRotation(FMath::RInterpTo(TargetController->GetControlRotation(), Desired, DeltaSeconds, 8.0f));
    }
}

void ACombatLabCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);
    if (APlayerController* PlayerController = Cast<APlayerController>(GetController()))
    {
        if (UEnhancedInputLocalPlayerSubsystem* Subsystem =
            ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PlayerController->GetLocalPlayer()))
        {
            Subsystem->AddMappingContext(InputMapping, 0);
        }
    }

    UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
    if (!Input)
    {
        UE_LOG(LogAMDMCombat, Error, TEXT("Enhanced Input component is required"));
        return;
    }
    Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ACombatLabCharacter::Move);
    Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &ACombatLabCharacter::Look);
    Input->BindAction(GestureAction, ETriggerEvent::Started, this, &ACombatLabCharacter::BeginGesture);
    Input->BindAction(GestureAction, ETriggerEvent::Completed, this, &ACombatLabCharacter::ReleaseGesture);
    Input->BindAction(GestureAction, ETriggerEvent::Canceled, this, &ACombatLabCharacter::CancelGesture);
    Input->BindAction(CancelAction, ETriggerEvent::Started, this, &ACombatLabCharacter::CancelGesture);
    Input->BindAction(CameraModeAction, ETriggerEvent::Started, this, &ACombatLabCharacter::ToggleTargetAccompaniment);
    Input->BindAction(MenuAction, ETriggerEvent::Started, this, &ACombatLabCharacter::ToggleMenu);
}

void ACombatLabCharacter::Move(const FInputActionValue& Value)
{
    if (!Controller || CombatInput->IsMenuOpen())
    {
        return;
    }
    const FVector2D Axis = Value.Get<FVector2D>();
    const FRotator YawRotation(0.0, Controller->GetControlRotation().Yaw, 0.0);
    AddMovementInput(FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X), Axis.Y);
    AddMovementInput(FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y), Axis.X);
}

void ACombatLabCharacter::Look(const FInputActionValue& Value)
{
    const FVector2D Delta = Value.Get<FVector2D>();
    if (CombatInput->IsCameraInputAllowed())
    {
        AddControllerYawInput(Delta.X);
        AddControllerPitchInput(Delta.Y);
    }
    else if (CombatInput->Owner() == ECombatInputContext::Attack)
    {
        if (CombatState->Phase() == ECombatAttackPhase::Release)
        {
            CombatState->CorrectAttack(Delta.X * 0.1);
        }
        else
        {
            CombatInput->AddGestureDelta(Delta * GestureSensitivity);
        }
    }
}

void ACombatLabCharacter::BeginGesture()
{
    if (CombatState->BeginAttack() && !CombatInput->BeginAttack())
    {
        CombatState->CancelAttack();
    }
}

void ACombatLabCharacter::ReleaseGesture()
{
    if (CombatInput->ReleaseAttack())
    {
        CombatState->CommitAttack(CombatInput->LastDirection(), CombatInput->LastAmplitude());
    }
    else
    {
        CombatState->CancelAttack();
    }
}

void ACombatLabCharacter::CancelGesture()
{
    CombatState->CancelAttack();
    CombatInput->CancelPreparation();
}

void ACombatLabCharacter::ToggleMenu()
{
    if (ACombatLabPlayerController* PlayerController = Cast<ACombatLabPlayerController>(GetController()))
    {
        CombatState->InterruptPreparation();
        PlayerController->SetMenuOpen(!CombatInput->IsMenuOpen());
    }
}

void ACombatLabCharacter::ToggleTargetAccompaniment()
{
    SetTargetAccompaniment(!bTargetAccompaniment);
}

void ACombatLabCharacter::SetTargetAccompaniment(bool bEnabled)
{
    bTargetAccompaniment = bEnabled && FindTarget() != nullptr;
    UE_LOG(LogAMDMCombat, Log, TEXT("Target accompaniment: %s"), bTargetAccompaniment ? TEXT("on") : TEXT("off"));
}

AActor* ACombatLabCharacter::FindTarget() const
{
    AActor* Best = nullptr;
    double BestDistanceSquared = FMath::Square(2500.0);
    for (TActorIterator<AActor> It(GetWorld()); It; ++It)
    {
        if (It->ActorHasTag(TEXT("CombatTarget")))
        {
            const double DistanceSquared = FVector::DistSquared(GetActorLocation(), It->GetActorLocation());
            if (DistanceSquared < BestDistanceSquared)
            {
                Best = *It;
                BestDistanceSquared = DistanceSquared;
            }
        }
    }
    return Best;
}
