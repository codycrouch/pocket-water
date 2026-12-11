#include "AnglerCharacter.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "FlyLineActor.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "PocketWaterPlayerController.h"
#include "RiverHydrodynamicsSubsystem.h"
#include "TroutActor.h"

namespace
{
PocketWaterSim::TroutSpeciesProfile GetProfileForActor(const ATroutActor& TroutActor)
{
    return PocketWaterSim::GetDefaultSpeciesProfile(TroutActor.GetSimState().Species);
}

EFishFightState ToUEFightState(const PocketWaterSim::FightStatePhase Phase)
{
    switch (Phase)
    {
        case PocketWaterSim::FightStatePhase::Headshaking:
            return EFishFightState::Headshaking;
        case PocketWaterSim::FightStatePhase::Tiring:
            return EFishFightState::Tiring;
        case PocketWaterSim::FightStatePhase::Netted:
            return EFishFightState::Netted;
        case PocketWaterSim::FightStatePhase::BrokeOff:
            return EFishFightState::BrokeOff;
        case PocketWaterSim::FightStatePhase::SpitHook:
            return EFishFightState::SpitHook;
        case PocketWaterSim::FightStatePhase::Running:
        default:
            return EFishFightState::Running;
    }
}

FString FightPromptText(const PocketWaterSim::FightStatePhase Phase)
{
    switch (Phase)
    {
        case PocketWaterSim::FightStatePhase::Running:
            return TEXT("Fish running - RELEASE");
        case PocketWaterSim::FightStatePhase::Headshaking:
            return TEXT("Headshakes - TAP gently");
        case PocketWaterSim::FightStatePhase::Tiring:
            return TEXT("Fish tiring - HOLD CLICK or SPACE to reel in");
        case PocketWaterSim::FightStatePhase::Netted:
            return TEXT("Fish ready to hand");
        case PocketWaterSim::FightStatePhase::BrokeOff:
            return TEXT("Tippet parted");
        case PocketWaterSim::FightStatePhase::SpitHook:
        default:
            return TEXT("Fish threw the fly");
    }
}
}

AAnglerCharacter::AAnglerCharacter()
{
    PrimaryActorTick.bCanEverTick = true;

    FirstPersonCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FirstPersonCamera"));
    FirstPersonCamera->SetupAttachment(GetCapsuleComponent());
    FirstPersonCamera->SetRelativeLocation(FVector(0.0f, 0.0f, 64.0f));
    FirstPersonCamera->bUsePawnControlRotation = true;

    RodMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RodMesh"));
    RodMesh->SetupAttachment(FirstPersonCamera);
    RodMesh->SetRelativeLocation(FVector(28.0f, 18.0f, -14.0f));
    RodMesh->SetRelativeRotation(FRotator(2.0f, 12.0f, 6.0f));
    RodMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    bUseControllerRotationYaw = true;
    bUseControllerRotationPitch = true;
    GetCharacterMovement()->bOrientRotationToMovement = false;
    GetCharacterMovement()->MaxWalkSpeed = BaseWalkSpeed;
}

void AAnglerCharacter::BeginPlay()
{
    Super::BeginPlay();

    RiverSubsystem = GetWorld() != nullptr ? GetWorld()->GetSubsystem<URiverHydrodynamicsSubsystem>() : nullptr;

    if (FlyLineActorClass == nullptr)
    {
        FlyLineActorClass = AFlyLineActor::StaticClass();
    }

    if (FlyLineActorClass != nullptr && GetWorld() != nullptr)
    {
        FlyLineActor = GetWorld()->SpawnActor<AFlyLineActor>(FlyLineActorClass, GetActorLocation(), FRotator::ZeroRotator);
        if (FlyLineActor != nullptr)
        {
            FlyLineActor->SetRodSourceActor(this);
        }
    }

    RefreshTroutActors();

    if (APlayerController* PC = Cast<APlayerController>(GetController()))
    {
        if (PC->PlayerCameraManager != nullptr)
        {
            PC->PlayerCameraManager->ViewPitchMin = -70.0f;
            PC->PlayerCameraManager->ViewPitchMax = 65.0f;
        }
    }
}

void AAnglerCharacter::Tick(const float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    if (bChargingCast && FlyLineActor != nullptr)
    {
        FlyLineActor->UpdateCastLoad(DeltaSeconds);
    }

    UpdateMovementSpeedFromWater();
    UpdateStrikeWindow(DeltaSeconds);
    UpdateFight(DeltaSeconds);
    PushHudState();
}

void AAnglerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    check(PlayerInputComponent);

    PlayerInputComponent->BindAxis(TEXT("MoveForward"), this, &AAnglerCharacter::MoveForward);
    PlayerInputComponent->BindAxis(TEXT("MoveRight"), this, &AAnglerCharacter::MoveRight);
    PlayerInputComponent->BindAxis(TEXT("Turn"), this, &AAnglerCharacter::TurnAtRate);
    PlayerInputComponent->BindAxis(TEXT("LookUp"), this, &AAnglerCharacter::LookUpAtRate);

    PlayerInputComponent->BindAction(TEXT("CastOrReel"), IE_Pressed, this, &AAnglerCharacter::CastOrReelPressed);
    PlayerInputComponent->BindAction(TEXT("CastOrReel"), IE_Released, this, &AAnglerCharacter::CastOrReelReleased);
    PlayerInputComponent->BindAction(TEXT("HookSet"), IE_Pressed, this, &AAnglerCharacter::HookSetPressed);
    PlayerInputComponent->BindAction(TEXT("MendUpstream"), IE_Pressed, this, &AAnglerCharacter::MendUpstreamPressed);
    PlayerInputComponent->BindAction(TEXT("MendDownstream"), IE_Pressed, this, &AAnglerCharacter::MendDownstreamPressed);
    PlayerInputComponent->BindAction(TEXT("MendClick"), IE_Pressed, this, &AAnglerCharacter::MendUpstreamPressed);
    PlayerInputComponent->BindAction(TEXT("Retrieve"), IE_Pressed, this, &AAnglerCharacter::RetrievePressed);
    PlayerInputComponent->BindAction(TEXT("OpenFlyBox"), IE_Pressed, this, &AAnglerCharacter::ToggleFlyBox);
    PlayerInputComponent->BindAction(TEXT("OpenCatchLog"), IE_Pressed, this, &AAnglerCharacter::ToggleCatchLog);
    PlayerInputComponent->BindAction(TEXT("FlySlot1"), IE_Pressed, this, &AAnglerCharacter::SelectFly1);
    PlayerInputComponent->BindAction(TEXT("FlySlot2"), IE_Pressed, this, &AAnglerCharacter::SelectFly2);
    PlayerInputComponent->BindAction(TEXT("FlySlot3"), IE_Pressed, this, &AAnglerCharacter::SelectFly3);
    PlayerInputComponent->BindAction(TEXT("FlySlot4"), IE_Pressed, this, &AAnglerCharacter::SelectFly4);
    PlayerInputComponent->BindAction(TEXT("FlySlot5"), IE_Pressed, this, &AAnglerCharacter::SelectFly5);
    PlayerInputComponent->BindAction(TEXT("FlySlot6"), IE_Pressed, this, &AAnglerCharacter::SelectFly6);
}

void AAnglerCharacter::MoveForward(const float Value)
{
    if (Controller != nullptr && !FMath::IsNearlyZero(Value))
    {
        AddMovementInput(FirstPersonCamera->GetForwardVector(), Value);
    }
}

void AAnglerCharacter::MoveRight(const float Value)
{
    FightSteerDirection = Value > 0.1f ? 1 : (Value < -0.1f ? -1 : 0);

    if (Controller != nullptr && !FMath::IsNearlyZero(Value))
    {
        AddMovementInput(FirstPersonCamera->GetRightVector(), Value);
    }
}

void AAnglerCharacter::TurnAtRate(const float Value)
{
    AddControllerYawInput(Value);
}

void AAnglerCharacter::LookUpAtRate(const float Value)
{
    AddControllerPitchInput(Value);

    if (Controller != nullptr)
    {
        FRotator ControlRotation = Controller->GetControlRotation();
        ControlRotation.Pitch = FMath::ClampAngle(ControlRotation.Pitch, -70.0f, 65.0f);
        Controller->SetControlRotation(ControlRotation);
    }
}

void AAnglerCharacter::CastOrReelPressed()
{
    if (bHasFight)
    {
        bFightHoldPressure = true;
        return;
    }

    if (ActiveStrikeCountdown > 0.0f)
    {
        HookSetPressed();
        return;
    }

    if (FlyLineActor != nullptr)
    {
        bChargingCast = true;
        FlyLineActor->StartCastAtWorldLocation(ResolveAimTarget());
    }
}

void AAnglerCharacter::CastOrReelReleased()
{
    if (bHasFight)
    {
        bFightHoldPressure = false;
        return;
    }

    if (bChargingCast && FlyLineActor != nullptr)
    {
        bChargingCast = false;
        FlyLineActor->ReleaseCastAtWorldLocation(ResolveAimTarget());
    }
}

void AAnglerCharacter::HookSetPressed()
{
    if (bHasFight)
    {
        bFightHoldPressure = !bFightHoldPressure;
        return;
    }

    if (ActiveStrikeCountdown <= 0.0f || !HookTargetTrout.IsValid() || FlyLineActor == nullptr || !RiverSubsystem.IsValid())
    {
        return;
    }

    const PocketWaterSim::TroutState& TroutState = HookTargetTrout->GetSimState();
    ActiveFightState = PocketWaterSim::StartFight(
        TroutState,
        PocketWaterSim::GetDefaultSpeciesProfile(TroutState.Species),
        PocketWaterSim::Vec2 {
            RiverSubsystem->WorldToRiverMeters(FlyLineActor->GetCurrentFlyWorldLocation()).X,
            RiverSubsystem->WorldToRiverMeters(FlyLineActor->GetCurrentFlyWorldLocation()).Y },
        TCHAR_TO_UTF8(*FlyLineActor->GetActiveFlyId().ToString()),
        PocketWaterSim::Vec2 {
            RiverSubsystem->WorldToRiverMeters(GetActorLocation()).X,
            RiverSubsystem->WorldToRiverMeters(GetActorLocation()).Y },
        1337);
    bHasFight = true;
    ActiveStrikeCountdown = 0.0f;
}

void AAnglerCharacter::MendUpstreamPressed()
{
    if (FlyLineActor != nullptr)
    {
        FlyLineActor->ApplyMend(true);
    }
}

void AAnglerCharacter::MendDownstreamPressed()
{
    if (FlyLineActor != nullptr)
    {
        FlyLineActor->ApplyMend(false);
    }
}

void AAnglerCharacter::RetrievePressed()
{
    if (FlyLineActor != nullptr)
    {
        FlyLineActor->ApplyRetrieve();
    }
}

void AAnglerCharacter::ToggleFlyBox()
{
    if (APocketWaterPlayerController* PC = Cast<APocketWaterPlayerController>(GetController()))
    {
        PC->ToggleFlyBox();
    }
}

void AAnglerCharacter::ToggleCatchLog()
{
    if (APocketWaterPlayerController* PC = Cast<APocketWaterPlayerController>(GetController()))
    {
        PC->ToggleCatchLog();
    }
}

void AAnglerCharacter::SelectFly1() { SelectFlyIndex(0); }
void AAnglerCharacter::SelectFly2() { SelectFlyIndex(1); }
void AAnglerCharacter::SelectFly3() { SelectFlyIndex(2); }
void AAnglerCharacter::SelectFly4() { SelectFlyIndex(3); }
void AAnglerCharacter::SelectFly5() { SelectFlyIndex(4); }
void AAnglerCharacter::SelectFly6() { SelectFlyIndex(5); }

void AAnglerCharacter::SelectFlyIndex(const int32 FlyIndex)
{
    static const FName FlyIds[6] = {
        TEXT("parachute-adams"),
        TEXT("elk-hair-caddis"),
        TEXT("bwo"),
        TEXT("pheasant-tail"),
        TEXT("zebra-midge"),
        TEXT("woolly-bugger")
    };

    const int32 SafeIndex = FMath::Clamp(FlyIndex, 0, 5);
    if (FlyLineActor != nullptr)
    {
        FlyLineActor->SetActiveFlyId(FlyIds[SafeIndex]);
    }

    if (APocketWaterPlayerController* PC = Cast<APocketWaterPlayerController>(GetController()))
    {
        PC->SetSelectedFlyIndex(SafeIndex);
    }
}

FVector AAnglerCharacter::ResolveAimTarget() const
{
    if (Controller == nullptr)
    {
        return GetActorLocation() + FirstPersonCamera->GetForwardVector() * 2500.0f;
    }

    int32 ViewX = 0;
    int32 ViewY = 0;
    Controller->GetViewportSize(ViewX, ViewY);

    FVector RayOrigin;
    FVector RayDirection;
    if (Controller->DeprojectScreenPositionToWorld(ViewX * 0.5f, ViewY * 0.5f, RayOrigin, RayDirection))
    {
        FHitResult HitResult;
        const FVector TraceEnd = RayOrigin + RayDirection * 6000.0f;
        FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(PocketWaterAimTrace), false, this);
        if (GetWorld()->LineTraceSingleByChannel(HitResult, RayOrigin, TraceEnd, ECC_Visibility, TraceParams))
        {
            return HitResult.ImpactPoint;
        }

        return TraceEnd;
    }

    return GetActorLocation() + FirstPersonCamera->GetForwardVector() * 2500.0f;
}

void AAnglerCharacter::RefreshTroutActors()
{
    TroutActors.Reset();

    TArray<AActor*> FoundActors;
    UGameplayStatics::GetAllActorsOfClass(this, ATroutActor::StaticClass(), FoundActors);
    for (AActor* Actor : FoundActors)
    {
        if (ATroutActor* TroutActor = Cast<ATroutActor>(Actor))
        {
            TroutActors.Add(TroutActor);
        }
    }
}

void AAnglerCharacter::UpdateStrikeWindow(const float DeltaSeconds)
{
    if (bHasFight || FlyLineActor == nullptr || !FlyLineActor->IsInWater() || !RiverSubsystem.IsValid())
    {
        ActiveStrikeCountdown = FMath::Max(0.0f, ActiveStrikeCountdown - DeltaSeconds);
        return;
    }

    if (TroutActors.Num() == 0)
    {
        RefreshTroutActors();
    }

    const PocketWaterSim::LineState& LineState = FlyLineActor->GetLineState();
    const PocketWaterSim::FlyPattern& FlyPattern = PocketWaterSim::GetDefaultFlyPattern(TCHAR_TO_UTF8(*FlyLineActor->GetActiveFlyId().ToString()));

    double BestScore = 0.0;
    TWeakObjectPtr<ATroutActor> BestTrout;
    for (ATroutActor* TroutActor : TroutActors)
    {
        if (TroutActor == nullptr)
        {
            continue;
        }

        const PocketWaterSim::StrikeEvaluation Strike = PocketWaterSim::EvaluateStrikeOpportunity(
            TroutActor->GetSimState(),
            LineState,
            FlyPattern,
            GetProfileForActor(*TroutActor),
            ActiveHatchPhase,
            RiverSubsystem->GetSimRiver());

        if (Strike.bShouldStrike && Strike.QualityScore > BestScore)
        {
            BestScore = Strike.QualityScore;
            BestTrout = TroutActor;
        }
    }

    if (BestTrout.IsValid())
    {
        HookTargetTrout = BestTrout;
        ActiveStrikeCountdown = 2.5f;
    }
    else
    {
        ActiveStrikeCountdown = FMath::Max(0.0f, ActiveStrikeCountdown - DeltaSeconds);
    }
}

void AAnglerCharacter::UpdateFight(const float DeltaSeconds)
{
    if (!bHasFight || !RiverSubsystem.IsValid())
    {
        return;
    }

    const FVector2D AnglerMeters = RiverSubsystem->WorldToRiverMeters(GetActorLocation());
    const PocketWaterSim::FightStepResult StepResult = PocketWaterSim::StepFight(
        ActiveFightState,
        bFightHoldPressure,
        FightSteerDirection,
        PocketWaterSim::Vec2 { AnglerMeters.X, AnglerMeters.Y },
        RiverSubsystem->GetSimRiver(),
        DeltaSeconds,
        1337);
    ActiveFightState = StepResult.Fight;

    if (HookTargetTrout.IsValid())
    {
        HookTargetTrout->SyncFromFightState(ActiveFightState, *RiverSubsystem.Get());
    }

    if (ActiveFightState.Phase == PocketWaterSim::FightStatePhase::Netted || ActiveFightState.Phase == PocketWaterSim::FightStatePhase::BrokeOff || ActiveFightState.Phase == PocketWaterSim::FightStatePhase::SpitHook)
    {
        if (HookTargetTrout.IsValid())
        {
            HookTargetTrout->ClearFightPose();
        }

        if (ActiveFightState.Phase == PocketWaterSim::FightStatePhase::Netted)
        {
            FCatchRecord CatchRecord;
            CatchRecord.Species = HookTargetTrout.IsValid() && HookTargetTrout->GetSimState().Species == PocketWaterSim::TroutSpecies::Brown ? ETroutSpeciesKind::Brown : (HookTargetTrout.IsValid() && HookTargetTrout->GetSimState().Species == PocketWaterSim::TroutSpecies::Brook ? ETroutSpeciesKind::Brook : ETroutSpeciesKind::Rainbow);
            CatchRecord.SpeciesLabel = CatchRecord.Species == ETroutSpeciesKind::Brown ? TEXT("Brown Trout") : (CatchRecord.Species == ETroutSpeciesKind::Brook ? TEXT("Brook Trout") : TEXT("Rainbow Trout"));
            CatchRecord.LengthInches = static_cast<float>(ActiveFightState.LengthInches);
            CatchRecord.FlyId = FName(ActiveFightState.FlyId.c_str());
            CatchRecord.PocketName = FName(ActiveFightState.PocketName.c_str());
            CatchRecord.CaughtAtSeconds = static_cast<float>(GetWorld()->GetTimeSeconds());
            CatchRecord.BestDragFreeSeconds = FlyLineActor != nullptr ? static_cast<float>(FlyLineActor->GetLineState().DragFreeTimeSeconds) : 0.0f;

            if (APocketWaterPlayerController* PC = Cast<APocketWaterPlayerController>(GetController()))
            {
                PC->AddCatchRecord(CatchRecord);
            }
        }

        bHasFight = false;
        bFightHoldPressure = false;
    }
}

void AAnglerCharacter::UpdateMovementSpeedFromWater()
{
    if (!RiverSubsystem.IsValid())
    {
        GetCharacterMovement()->MaxWalkSpeed = BaseWalkSpeed;
        return;
    }

    const FWaterFlowSample FlowSample = RiverSubsystem->SampleFlowAtLocation(GetActorLocation());
    const bool bWading = FlowSample.DepthMeters > 0.65f;
    const float DepthRatio = FMath::Clamp((FlowSample.DepthMeters - 0.65f) / 1.0f, 0.0f, 1.0f);
    GetCharacterMovement()->MaxWalkSpeed = bWading ? FMath::Lerp(BaseWalkSpeed, WadeWalkSpeed, DepthRatio) : BaseWalkSpeed;
}

void AAnglerCharacter::PushHudState() const
{
    if (APocketWaterPlayerController* PC = Cast<APocketWaterPlayerController>(GetController()))
    {
        if (bHasFight)
        {
            PC->SetPhase(EPocketWaterPhase::Fighting);
            PC->SetFightState(
                ToUEFightState(ActiveFightState.Phase),
                static_cast<float>(ActiveFightState.Tension / 1.2),
                ActiveFightState.MaxStamina > 0.0 ? static_cast<float>(ActiveFightState.Stamina / ActiveFightState.MaxStamina) : 0.0f,
                FightPromptText(ActiveFightState.Phase));
        }
        else
        {
            PC->ClearFightState();
            if (bChargingCast)
            {
                PC->SetPhase(EPocketWaterPhase::Casting);
            }
            else if (FlyLineActor != nullptr && FlyLineActor->IsInWater())
            {
                PC->SetPhase(ActiveStrikeCountdown > 0.0f ? EPocketWaterPhase::StrikeWindow : EPocketWaterPhase::Drifting);
            }
            else
            {
                PC->SetPhase(EPocketWaterPhase::Wading);
            }
        }

        PC->SetStrikeCountdown(ActiveStrikeCountdown);
        PC->SetDriftDrag(FlyLineActor != nullptr ? FlyLineActor->GetDragMagnitude() : 0.0f);
    }
}
