#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "PocketWaterTypes.h"
#include "PocketWaterPlayerController.generated.h"

UCLASS()
class POCKETWATER_API APocketWaterPlayerController : public APlayerController
{
    GENERATED_BODY()

public:
    APocketWaterPlayerController();

    virtual void BeginPlay() override;

    void SetSelectedFlyIndex(int32 InSelectedFlyIndex);
    int32 GetSelectedFlyIndex() const;

    void SetPhase(EPocketWaterPhase InPhase);
    EPocketWaterPhase GetPhase() const;

    void SetDriftDrag(float InDriftDrag);
    float GetDriftDrag() const;

    void SetStrikeCountdown(float InStrikeCountdown);
    float GetStrikeCountdown() const;

    void SetFightState(EFishFightState InFightState, float InTensionNormalized, float InFishStaminaNormalized, const FString& InFightPrompt);
    void ClearFightState();
    bool HasFightState() const;
    EFishFightState GetFightState() const;
    float GetTensionNormalized() const;
    float GetFishStaminaNormalized() const;
    const FString& GetFightPrompt() const;

    void ToggleFlyBox();
    bool IsFlyBoxOpen() const;

    void ToggleCatchLog();
    bool IsCatchLogOpen() const;

    void AddCatchRecord(const FCatchRecord& CatchRecord);
    const TArray<FCatchRecord>& GetCatchLog() const;

private:
    int32 SelectedFlyIndex = 0;
    EPocketWaterPhase CurrentPhase = EPocketWaterPhase::Idle;
    float DriftDrag = 0.0f;
    float StrikeCountdown = 0.0f;
    bool bFlyBoxOpen = false;
    bool bCatchLogOpen = false;
    bool bHasFightData = false;
    EFishFightState CurrentFightState = EFishFightState::Running;
    float TensionNormalized = 0.0f;
    float FishStaminaNormalized = 1.0f;
    FString FightPrompt;
    TArray<FCatchRecord> CatchLog;
};
