#include "RiverHydrodynamicsSubsystem.h"

#include "DrawDebugHelpers.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "TimerManager.h"

namespace
{
EPocketWaterRiverZone ToUERiverZone(const PocketWaterSim::RiverZone Zone)
{
    switch (Zone)
    {
        case PocketWaterSim::RiverZone::HeadRiffle:
            return EPocketWaterRiverZone::HeadRiffle;
        case PocketWaterSim::RiverZone::BoulderPocket:
            return EPocketWaterRiverZone::BoulderPocket;
        case PocketWaterSim::RiverZone::FarUndercut:
            return EPocketWaterRiverZone::FarUndercut;
        case PocketWaterSim::RiverZone::Tailout:
            return EPocketWaterRiverZone::Tailout;
        case PocketWaterSim::RiverZone::NearShallow:
            return EPocketWaterRiverZone::NearShallow;
        case PocketWaterSim::RiverZone::MainSeam:
        default:
            return EPocketWaterRiverZone::MainSeam;
    }
}
}

void URiverHydrodynamicsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    BuildFallbackRiver();
}

void URiverHydrodynamicsSubsystem::Deinitialize()
{
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(DebugMarkerTimerHandle);
    }

    Super::Deinitialize();
}

void URiverHydrodynamicsSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);

    if (bDrawDebugMarkers)
    {
        InWorld.GetTimerManager().SetTimer(DebugMarkerTimerHandle, this, &URiverHydrodynamicsSubsystem::RefreshDebugPocketMarkers, 1.0f, true, 0.1f);
    }
}

FWaterFlowSample URiverHydrodynamicsSubsystem::SampleFlowAtLocation(const FVector& WorldLocation) const
{
    const FVector2D RiverMeters = WorldToRiverMeters(WorldLocation);
    const PocketWaterSim::FlowSample Sample = PocketWaterSim::SampleFlow(SimRiver, PocketWaterSim::Vec2 { RiverMeters.X, RiverMeters.Y });

    FWaterFlowSample Result;
    Result.VelocityMetersPerSecond = FVector2D(static_cast<float>(Sample.VelocityMetersPerSecond.X), static_cast<float>(Sample.VelocityMetersPerSecond.Y));
    Result.SpeedMetersPerSecond = static_cast<float>(Sample.SpeedMetersPerSecond);
    Result.DepthMeters = static_cast<float>(Sample.DepthMeters);
    Result.Turbulence = static_cast<float>(Sample.Turbulence);
    Result.RiverZone = ToUERiverZone(Sample.Zone);
    Result.PocketName = FName(Sample.PocketName.c_str());
    Result.bInFoamSeam = Sample.bInFoamSeam;
    return Result;
}

FName URiverHydrodynamicsSubsystem::GetNearestPocketName(const FVector& WorldLocation) const
{
    const FVector2D RiverMeters = WorldToRiverMeters(WorldLocation);
    return FName(PocketWaterSim::GetNearestPocketName(SimRiver, PocketWaterSim::Vec2 { RiverMeters.X, RiverMeters.Y }).c_str());
}

bool URiverHydrodynamicsSubsystem::IsInFoamSeam(const FVector& WorldLocation, const float WidthMeters) const
{
    const FVector2D RiverMeters = WorldToRiverMeters(WorldLocation);
    return PocketWaterSim::IsInFoamSeam(SimRiver, PocketWaterSim::Vec2 { RiverMeters.X, RiverMeters.Y }, WidthMeters);
}

FVector URiverHydrodynamicsSubsystem::RiverMetersToWorld(const FVector2D& RiverMeters, const float WorldZ) const
{
    return FVector(
        RiverOriginWorld.X + RiverMeters.X * CentimetersPerRiverMeter,
        RiverOriginWorld.Y + RiverMeters.Y * CentimetersPerRiverMeter,
        WorldZ);
}

FVector2D URiverHydrodynamicsSubsystem::WorldToRiverMeters(const FVector& WorldLocation) const
{
    return FVector2D(
        (WorldLocation.X - RiverOriginWorld.X) / CentimetersPerRiverMeter,
        (WorldLocation.Y - RiverOriginWorld.Y) / CentimetersPerRiverMeter);
}

const PocketWaterSim::RiverMap& URiverHydrodynamicsSubsystem::GetSimRiver() const
{
    return SimRiver;
}

void URiverHydrodynamicsSubsystem::RefreshDebugPocketMarkers()
{
    UWorld* World = GetWorld();
    if (World == nullptr)
    {
        return;
    }

    for (const FCheesmanBoulderRow& Boulder : BoulderRows)
    {
        const FVector MarkerLocation = RiverMetersToWorld(Boulder.PositionMeters, 30.0f);
        DrawDebugSphere(World, MarkerLocation, Boulder.RadiusMeters * CentimetersPerRiverMeter, 16, FColor(40, 160, 255), false, 1.1f, 0, 2.0f);
        DrawDebugString(World, MarkerLocation + FVector(0.0f, 0.0f, 55.0f), Boulder.PocketName.ToString(), nullptr, FColor::White, 1.1f, false);
    }
}

void URiverHydrodynamicsSubsystem::BuildFallbackRiver()
{
    if (UDataTable* BoulderTable = LoadObject<UDataTable>(nullptr, TEXT("/Game/Data/DT_CheesmanBoulders.DT_CheesmanBoulders")))
    {
        SimRiver = PocketWaterSim::CreateDefaultRiverMap();
        BoulderRows.Reset();
        SimRiver.Boulders.clear();

        static const FString ContextString(TEXT("PocketWaterBoulders"));
        TArray<FCheesmanBoulderRow*> Rows;
        BoulderTable->GetAllRows(ContextString, Rows);
        for (const FCheesmanBoulderRow* Row : Rows)
        {
            if (Row == nullptr)
            {
                continue;
            }

            BoulderRows.Add(*Row);
            SimRiver.Boulders.push_back(PocketWaterSim::Boulder {
                TCHAR_TO_UTF8(*Row->BoulderId.ToString()),
                TCHAR_TO_UTF8(*Row->DisplayName),
                TCHAR_TO_UTF8(*Row->PocketName.ToString()),
                PocketWaterSim::Vec2 { Row->PositionMeters.X, Row->PositionMeters.Y },
                Row->RadiusMeters,
                Row->bEmergent
            });
        }
        return;
    }

    SimRiver = PocketWaterSim::CreateDefaultRiverMap();
    BoulderRows.Reset();

    for (const PocketWaterSim::Boulder& Boulder : SimRiver.Boulders)
    {
        FCheesmanBoulderRow Row;
        Row.BoulderId = FName(Boulder.Id.c_str());
        Row.DisplayName = UTF8_TO_TCHAR(Boulder.DisplayName.c_str());
        Row.PocketName = FName(Boulder.PocketName.c_str());
        Row.bEmergent = Boulder.bEmergent;
        Row.PositionMeters = FVector2D(static_cast<float>(Boulder.PositionMeters.X), static_cast<float>(Boulder.PositionMeters.Y));
        Row.RadiusMeters = static_cast<float>(Boulder.RadiusMeters);
        BoulderRows.Add(Row);
    }
}
