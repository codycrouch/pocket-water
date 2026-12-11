#pragma once

#include "CoreMinimal.h"
#include "PocketWaterSimCore.h"
#include "PocketWaterTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "RiverHydrodynamicsSubsystem.generated.h"

UCLASS()
class POCKETWATER_API URiverHydrodynamicsSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;

    UFUNCTION(BlueprintCallable, Category = "Pocket Water|River")
    FWaterFlowSample SampleFlowAtLocation(const FVector& WorldLocation) const;

    UFUNCTION(BlueprintCallable, Category = "Pocket Water|River")
    FName GetNearestPocketName(const FVector& WorldLocation) const;

    UFUNCTION(BlueprintCallable, Category = "Pocket Water|River")
    bool IsInFoamSeam(const FVector& WorldLocation, float WidthMeters = 0.9f) const;

    UFUNCTION(BlueprintCallable, Category = "Pocket Water|River")
    FVector RiverMetersToWorld(const FVector2D& RiverMeters, float WorldZ = 0.0f) const;

    UFUNCTION(BlueprintCallable, Category = "Pocket Water|River")
    FVector2D WorldToRiverMeters(const FVector& WorldLocation) const;

    const PocketWaterSim::RiverMap& GetSimRiver() const;

private:
    void RefreshDebugPocketMarkers();
    void BuildFallbackRiver();

    PocketWaterSim::RiverMap SimRiver;
    TArray<FCheesmanBoulderRow> BoulderRows;
    FVector RiverOriginWorld = FVector::ZeroVector;
    float CentimetersPerRiverMeter = 100.0f;
    bool bDrawDebugMarkers = true;
    FTimerHandle DebugMarkerTimerHandle;
};
