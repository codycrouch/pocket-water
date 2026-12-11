#include "FlyLineActor.h"

#include "Components/SplineComponent.h"
#include "Components/SplineMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DrawDebugHelpers.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "RiverHydrodynamicsSubsystem.h"

AFlyLineActor::AFlyLineActor()
{
    PrimaryActorTick.bCanEverTick = true;

    LineSpline = CreateDefaultSubobject<USplineComponent>(TEXT("LineSpline"));
    SetRootComponent(LineSpline);

    FlyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FlyMesh"));
    FlyMesh->SetupAttachment(LineSpline);
    FlyMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    RippleMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RippleMesh"));
    RippleMesh->SetupAttachment(LineSpline);
    RippleMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AFlyLineActor::BeginPlay()
{
    Super::BeginPlay();

    RiverSubsystem = GetWorld() != nullptr ? GetWorld()->GetSubsystem<URiverHydrodynamicsSubsystem>() : nullptr;
    SimLine = PocketWaterSim::CreateIdleLine(PocketWaterSim::Vec2 { 2.0, 2.1 });
    SimCast = PocketWaterSim::StartCast(PocketWaterSim::Vec2 { 2.0, 2.1 }, PocketWaterSim::Vec2 { 8.0, 10.0 });
    SimCast.bActive = false;
    RefreshVisuals();
}

void AFlyLineActor::Tick(const float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    const FVector RodWorld = GetRodWorldLocation();
    const FVector2D RodMeters = WorldToRiverMeters(RodWorld);

    if (SimCast.bInFlight)
    {
        const PocketWaterSim::CastFlightResult Flight = PocketWaterSim::StepCastFlight(
            SimLine,
            SimCast,
            PocketWaterSim::Vec2 { RodMeters.X, RodMeters.Y },
            DeltaSeconds);
        SimLine = Flight.Line;
        SimCast = Flight.Cast;
    }

    if (SimLine.bInWater && RiverSubsystem.IsValid())
    {
        FixedStepAccumulator += DeltaSeconds;
        const PocketWaterSim::FlyPattern& FlyPattern = PocketWaterSim::GetDefaultFlyPattern(TCHAR_TO_UTF8(*ActiveFlyId.ToString()));
        while (FixedStepAccumulator >= (1.0f / 120.0f))
        {
            SimLine = PocketWaterSim::StepLineDrift(
                SimLine,
                RiverSubsystem->GetSimRiver(),
                FlyPattern,
                PocketWaterSim::Vec2 { RodMeters.X, RodMeters.Y },
                1.0 / 120.0);
            FixedStepAccumulator -= 1.0f / 120.0f;
        }
    }
    else
    {
        FixedStepAccumulator = 0.0f;
    }

    RefreshVisuals();
}

void AFlyLineActor::SetRodSourceActor(const AActor* InRodSourceActor)
{
    RodSourceActor = InRodSourceActor;
}

void AFlyLineActor::SetActiveFlyId(const FName& InActiveFlyId)
{
    ActiveFlyId = InActiveFlyId;
}

FName AFlyLineActor::GetActiveFlyId() const
{
    return ActiveFlyId;
}

void AFlyLineActor::StartCastAtWorldLocation(const FVector& TargetWorldLocation)
{
    const FVector RodWorld = GetRodWorldLocation();
    const FVector2D RodMeters = WorldToRiverMeters(RodWorld);
    const FVector2D TargetMeters = WorldToRiverMeters(TargetWorldLocation);
    SimCast = PocketWaterSim::StartCast(
        PocketWaterSim::Vec2 { RodMeters.X, RodMeters.Y },
        PocketWaterSim::Vec2 { TargetMeters.X, TargetMeters.Y });
}

void AFlyLineActor::ReleaseCastAtWorldLocation(const FVector& TargetWorldLocation)
{
    const FVector RodWorld = GetRodWorldLocation();
    const FVector2D RodMeters = WorldToRiverMeters(RodWorld);
    const FVector2D TargetMeters = WorldToRiverMeters(TargetWorldLocation);
    const PocketWaterSim::ReleaseCastResult Release = PocketWaterSim::ReleaseCast(
        PocketWaterSim::Vec2 { RodMeters.X, RodMeters.Y },
        SimCast,
        PocketWaterSim::Vec2 { TargetMeters.X, TargetMeters.Y },
        PocketWaterSim::GetDefaultFlyPattern(TCHAR_TO_UTF8(*ActiveFlyId.ToString())));
    SimCast = Release.Cast;
    SimLine = Release.Line;
}

void AFlyLineActor::UpdateCastLoad(const float DeltaSeconds)
{
    SimCast = PocketWaterSim::UpdateCastLoad(SimCast, DeltaSeconds);
}

bool AFlyLineActor::ApplyMend(const bool bUpstream)
{
    const PocketWaterSim::LineMutationResult Mend = PocketWaterSim::ApplyMend(
        SimLine,
        bUpstream ? PocketWaterSim::MendDirection::Upstream : PocketWaterSim::MendDirection::Downstream);
    SimLine = Mend.Line;
    return Mend.bApplied;
}

bool AFlyLineActor::ApplyRetrieve()
{
    const FVector RodWorld = GetRodWorldLocation();
    const FVector2D RodMeters = WorldToRiverMeters(RodWorld);
    const PocketWaterSim::LineMutationResult Strip = PocketWaterSim::ApplyStrip(SimLine, PocketWaterSim::Vec2 { RodMeters.X, RodMeters.Y });
    SimLine = Strip.Line;
    return Strip.bApplied;
}

bool AFlyLineActor::IsInWater() const
{
    return SimLine.bInWater;
}

float AFlyLineActor::GetDragMagnitude() const
{
    return static_cast<float>(SimLine.DragMagnitude);
}

float AFlyLineActor::GetPresentationScore() const
{
    return static_cast<float>(SimLine.PresentationScore);
}

FVector AFlyLineActor::GetCurrentFlyWorldLocation() const
{
    return RiverMetersToWorld(SimLine.FlyPositionMeters);
}

const PocketWaterSim::LineState& AFlyLineActor::GetLineState() const
{
    return SimLine;
}

FVector AFlyLineActor::GetRodWorldLocation() const
{
    return RodSourceActor.IsValid() ? RodSourceActor->GetActorLocation() : GetActorLocation();
}

void AFlyLineActor::EnsureSplineMeshCount(const int32 DesiredSegmentCount)
{
    if (SplineSegmentMesh == nullptr)
    {
        return;
    }

    while (SplineSegments.Num() < DesiredSegmentCount)
    {
        USplineMeshComponent* Segment = NewObject<USplineMeshComponent>(this);
        Segment->SetStaticMesh(SplineSegmentMesh);
        Segment->SetMobility(EComponentMobility::Movable);
        Segment->CreationMethod = EComponentCreationMethod::UserConstructionScript;
        Segment->AttachToComponent(LineSpline, FAttachmentTransformRules::KeepRelativeTransform);
        if (LineMaterial != nullptr)
        {
            Segment->SetMaterial(0, LineMaterial);
        }
        Segment->RegisterComponent();
        SplineSegments.Add(Segment);
    }

    for (int32 Index = 0; Index < SplineSegments.Num(); ++Index)
    {
        SplineSegments[Index]->SetVisibility(Index < DesiredSegmentCount);
    }
}

void AFlyLineActor::RefreshVisuals()
{
    LineSpline->ClearSplinePoints(false);
    for (const PocketWaterSim::LineNode& Node : SimLine.Nodes)
    {
        const FVector WorldPoint = RiverMetersToWorld(Node.PositionMeters);
        LineSpline->AddSplinePoint(WorldPoint, ESplineCoordinateSpace::World, false);
    }
    LineSpline->UpdateSpline();

    const int32 SegmentCount = FMath::Max(0, LineSpline->GetNumberOfSplinePoints() - 1);
    EnsureSplineMeshCount(SegmentCount);
    for (int32 Index = 0; Index < SegmentCount && Index < SplineSegments.Num(); ++Index)
    {
        FVector StartPosition;
        FVector StartTangent;
        FVector EndPosition;
        FVector EndTangent;
        LineSpline->GetLocationAndTangentAtSplinePoint(Index, StartPosition, StartTangent, ESplineCoordinateSpace::Local);
        LineSpline->GetLocationAndTangentAtSplinePoint(Index + 1, EndPosition, EndTangent, ESplineCoordinateSpace::Local);
        SplineSegments[Index]->SetStartAndEnd(StartPosition, StartTangent, EndPosition, EndTangent);
    }

    FlyMesh->SetWorldLocation(GetCurrentFlyWorldLocation());
    RippleMesh->SetWorldLocation(FVector(GetCurrentFlyWorldLocation().X, GetCurrentFlyWorldLocation().Y, WaterSurfaceWorldZ + 0.5f));
    RippleMesh->SetVisibility(SimLine.bInWater);

    if (SplineSegmentMesh == nullptr && GetWorld() != nullptr)
    {
        for (int32 Index = 1; Index < LineSpline->GetNumberOfSplinePoints(); ++Index)
        {
            DrawDebugLine(
                GetWorld(),
                LineSpline->GetLocationAtSplinePoint(Index - 1, ESplineCoordinateSpace::World),
                LineSpline->GetLocationAtSplinePoint(Index, ESplineCoordinateSpace::World),
                FColor(154, 255, 74),
                false,
                0.0f,
                0,
                1.3f);
        }
    }
}

FVector AFlyLineActor::RiverMetersToWorld(const PocketWaterSim::Vec2& RiverMeters, const float WorldZOffset) const
{
    if (RiverSubsystem.IsValid())
    {
        return RiverSubsystem->RiverMetersToWorld(FVector2D(static_cast<float>(RiverMeters.X), static_cast<float>(RiverMeters.Y)), WaterSurfaceWorldZ + WorldZOffset);
    }

    return FVector(RiverMeters.X * 100.0, RiverMeters.Y * 100.0, WaterSurfaceWorldZ + WorldZOffset);
}

FVector2D AFlyLineActor::WorldToRiverMeters(const FVector& WorldLocation) const
{
    if (RiverSubsystem.IsValid())
    {
        return RiverSubsystem->WorldToRiverMeters(WorldLocation);
    }

    return FVector2D(WorldLocation.X / 100.0f, WorldLocation.Y / 100.0f);
}
