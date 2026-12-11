#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "PocketWaterSimCore.h"
#include "FlyLineActor.generated.h"

class UStaticMesh;
class UStaticMeshComponent;
class UMaterialInterface;
class USplineComponent;
class USplineMeshComponent;
class URiverHydrodynamicsSubsystem;

UCLASS()
class POCKETWATER_API AFlyLineActor : public AActor
{
    GENERATED_BODY()

public:
    AFlyLineActor();

    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;

    void SetRodSourceActor(const AActor* InRodSourceActor);
    void SetActiveFlyId(const FName& InActiveFlyId);
    FName GetActiveFlyId() const;

    void StartCastAtWorldLocation(const FVector& TargetWorldLocation);
    void ReleaseCastAtWorldLocation(const FVector& TargetWorldLocation);
    void UpdateCastLoad(float DeltaSeconds);
    bool ApplyMend(bool bUpstream);
    bool ApplyRetrieve();

    bool IsInWater() const;
    float GetDragMagnitude() const;
    float GetPresentationScore() const;
    FVector GetCurrentFlyWorldLocation() const;
    const PocketWaterSim::LineState& GetLineState() const;

protected:
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pocket Water")
    TObjectPtr<USplineComponent> LineSpline;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pocket Water")
    TObjectPtr<UStaticMeshComponent> FlyMesh;

    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Pocket Water")
    TObjectPtr<UStaticMeshComponent> RippleMesh;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pocket Water")
    TObjectPtr<UStaticMesh> SplineSegmentMesh = nullptr;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pocket Water")
    TObjectPtr<UMaterialInterface> LineMaterial = nullptr;

private:
    FVector GetRodWorldLocation() const;
    void EnsureSplineMeshCount(int32 DesiredSegmentCount);
    void RefreshVisuals();
    FVector RiverMetersToWorld(const PocketWaterSim::Vec2& RiverMeters, float WorldZOffset = 0.0f) const;
    FVector2D WorldToRiverMeters(const FVector& WorldLocation) const;

    TArray<TObjectPtr<USplineMeshComponent>> SplineSegments;
    TWeakObjectPtr<const AActor> RodSourceActor;
    TWeakObjectPtr<URiverHydrodynamicsSubsystem> RiverSubsystem;
    FName ActiveFlyId = TEXT("parachute-adams");
    float WaterSurfaceWorldZ = 0.0f;
    float FixedStepAccumulator = 0.0f;
    PocketWaterSim::LineState SimLine;
    PocketWaterSim::CastState SimCast;
};
