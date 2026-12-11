#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PocketWaterSimCore.h"
#include "PocketWaterTypes.h"
#include "TroutActor.generated.h"

class UStaticMeshComponent;
class URiverHydrodynamicsSubsystem;

UCLASS()
class POCKETWATER_API ATroutActor : public AActor
{
    GENERATED_BODY()

public:
    ATroutActor();

    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

    void InitializeFromState(const PocketWaterSim::TroutState& InState, const URiverHydrodynamicsSubsystem& RiverSubsystem);
    const PocketWaterSim::TroutState& GetSimState() const;

    void SyncFromFightState(const PocketWaterSim::FightState& FightState, const URiverHydrodynamicsSubsystem& RiverSubsystem);
    void ClearFightPose();

protected:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pocket Water")
    TObjectPtr<UStaticMeshComponent> TroutMesh;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pocket Water")
    ETroutSpeciesKind TroutSpecies = ETroutSpeciesKind::Rainbow;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pocket Water")
    float LengthInches = 15.0f;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pocket Water")
    FName PocketName = NAME_None;

private:
    FVector HomeWorldLocation = FVector::ZeroVector;
    float SwimClock = 0.0f;
    bool bFightPoseActive = false;
    PocketWaterSim::TroutState SimState;
};
