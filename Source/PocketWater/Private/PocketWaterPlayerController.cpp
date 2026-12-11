#include "PocketWaterPlayerController.h"

#include "Engine/LocalPlayer.h"

APocketWaterPlayerController::APocketWaterPlayerController()
{
    bShowMouseCursor = false;
}

void APocketWaterPlayerController::BeginPlay()
{
    Super::BeginPlay();
    SetInputMode(FInputModeGameOnly());
}

void APocketWaterPlayerController::SetSelectedFlyIndex(const int32 InSelectedFlyIndex)
{
    SelectedFlyIndex = FMath::Clamp(InSelectedFlyIndex, 0, 5);
}

int32 APocketWaterPlayerController::GetSelectedFlyIndex() const
{
    return SelectedFlyIndex;
}

void APocketWaterPlayerController::SetPhase(const EPocketWaterPhase InPhase)
{
    CurrentPhase = InPhase;
}

EPocketWaterPhase APocketWaterPlayerController::GetPhase() const
{
    return CurrentPhase;
}

void APocketWaterPlayerController::SetDriftDrag(const float InDriftDrag)
{
    DriftDrag = FMath::Clamp(InDriftDrag, 0.0f, 1.5f);
}

float APocketWaterPlayerController::GetDriftDrag() const
{
    return DriftDrag;
}

void APocketWaterPlayerController::SetStrikeCountdown(const float InStrikeCountdown)
{
    StrikeCountdown = FMath::Max(0.0f, InStrikeCountdown);
}

float APocketWaterPlayerController::GetStrikeCountdown() const
{
    return StrikeCountdown;
}

void APocketWaterPlayerController::SetFightState(const EFishFightState InFightState, const float InTensionNormalized, const float InFishStaminaNormalized, const FString& InFightPrompt)
{
    bHasFightData = true;
    CurrentFightState = InFightState;
    TensionNormalized = FMath::Clamp(InTensionNormalized, 0.0f, 1.2f);
    FishStaminaNormalized = FMath::Clamp(InFishStaminaNormalized, 0.0f, 1.0f);
    FightPrompt = InFightPrompt;
}

void APocketWaterPlayerController::ClearFightState()
{
    bHasFightData = false;
    FightPrompt.Reset();
    TensionNormalized = 0.0f;
    FishStaminaNormalized = 1.0f;
}

bool APocketWaterPlayerController::HasFightState() const
{
    return bHasFightData;
}

EFishFightState APocketWaterPlayerController::GetFightState() const
{
    return CurrentFightState;
}

float APocketWaterPlayerController::GetTensionNormalized() const
{
    return TensionNormalized;
}

float APocketWaterPlayerController::GetFishStaminaNormalized() const
{
    return FishStaminaNormalized;
}

const FString& APocketWaterPlayerController::GetFightPrompt() const
{
    return FightPrompt;
}

void APocketWaterPlayerController::ToggleFlyBox()
{
    bFlyBoxOpen = !bFlyBoxOpen;
}

bool APocketWaterPlayerController::IsFlyBoxOpen() const
{
    return bFlyBoxOpen;
}

void APocketWaterPlayerController::ToggleCatchLog()
{
    bCatchLogOpen = !bCatchLogOpen;
}

bool APocketWaterPlayerController::IsCatchLogOpen() const
{
    return bCatchLogOpen;
}

void APocketWaterPlayerController::AddCatchRecord(const FCatchRecord& CatchRecord)
{
    CatchLog.Insert(CatchRecord, 0);
}

const TArray<FCatchRecord>& APocketWaterPlayerController::GetCatchLog() const
{
    return CatchLog;
}
