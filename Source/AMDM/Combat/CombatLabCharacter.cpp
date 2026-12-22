#include "Combat/CombatLabCharacter.h"

#include "AMDM.h"
#include "Camera/CameraComponent.h"
#include "Combat/CombatLabPlayerController.h"
#include "Combat/CombatStateComponent.h"
#include "Combat/CombatTelemetryComponent.h"
#include "Combat/WeaponContactComponent.h"
#include "Components/CapsuleComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Input/CombatInputComponent.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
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
    static ConstructorHelpers::FObjectFinder<UAnimBlueprint> CombatLabAnimation(
        TEXT("/Game/Combat/Animation/ABP_CombatLab.ABP_CombatLab"));
    if (CombatLabAnimation.Succeeded())
    {
        GetMesh()->SetAnimInstanceClass(CombatLabAnimation.Object->GeneratedClass);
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
    GlaiveWeapon = CreateDefaultSubobject<UGlaiveWeaponComponent>(TEXT("GlaiveWeapon"));
    CombatTelemetry = CreateDefaultSubobject<UCombatTelemetryComponent>(TEXT("CombatTelemetry"));

    InputMapping = CreateDefaultSubobject<UInputMappingContext>(TEXT("CombatLabMapping"));

    MoveAction = CreateDefaultSubobject<UInputAction>(TEXT("MoveAction"));
    MoveAction->ValueType = EInputActionValueType::Axis2D;
    LookAction = CreateDefaultSubobject<UInputAction>(TEXT("LookAction"));
    LookAction->ValueType = EInputActionValueType::Axis2D;
    GestureAction = CreateDefaultSubobject<UInputAction>(TEXT("GestureAction"));
    CancelAction = CreateDefaultSubobject<UInputAction>(TEXT("CancelAction"));
    CameraModeAction = CreateDefaultSubobject<UInputAction>(TEXT("CameraModeAction"));
    MenuAction = CreateDefaultSubobject<UInputAction>(TEXT("MenuAction"));
    MenuAction->bTriggerWhenPaused = true;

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
    AddTickPrerequisiteComponent(CombatState);
    WeaponContacts->AddTickPrerequisiteComponent(GlaiveWeapon);
    CombatTelemetry->SetTrackedWeapon(GlaiveWeapon->GetPivot(), GlaiveWeapon->GetBlade());
    CombatTelemetry->AddTickPrerequisiteActor(this);
    CombatTelemetry->AddTickPrerequisiteComponent(WeaponContacts);
    PhaseChangedHandle = CombatState->OnPhaseChanged.AddLambda([this](ECombatAttackPhase Phase, ECombatGestureDirection)
    {
        if (Phase == ECombatAttackPhase::Active || Phase == ECombatAttackPhase::Idle)
        {
            CombatInput->ReleaseContext(ECombatInputContext::Attack);
        }
    });
}

void ACombatLabCharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (CombatState)
    {
        CombatState->OnPhaseChanged.Remove(PhaseChangedHandle);
    }
    Super::EndPlay(EndPlayReason);
}

void ACombatLabCharacter::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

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
    const bool bRoutedToWeapon = CombatInput->Owner() == ECombatInputContext::Attack;
    CombatTelemetry->RecordMouseDelta(Delta, bRoutedToWeapon);

    if (CombatInput->IsCameraInputAllowed())
    {
        AddControllerYawInput(Delta.X);
        AddControllerPitchInput(Delta.Y);
    }
    else if (bRoutedToWeapon)
    {
        if (CombatState->Phase() == ECombatAttackPhase::Release)
        {
            CombatState->CorrectAttack(Delta.X * 0.1);
        }
        else
        {
            CombatInput->AddGestureDelta(Delta * CombatInput->GestureTuning->Sensitivity);
        }
    }
}

void ACombatLabCharacter::BeginGesture()
{
    if (CombatInput->IsMenuOpen())
    {
        return;
    }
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
    if (CombatState->Phase() == ECombatAttackPhase::Windup)
    {
        CombatState->CancelAttack();
        CombatInput->CancelPreparation();
    }
}

void ACombatLabCharacter::ToggleMenu()
{
    if (ACombatLabPlayerController* PlayerController = Cast<ACombatLabPlayerController>(GetController()))
    {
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
