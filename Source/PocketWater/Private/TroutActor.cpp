#include "TroutActor.h"

#include "Components/StaticMeshComponent.h"
#include "RiverHydrodynamicsSubsystem.h"

namespace
{
PocketWaterSim::TroutSpecies ToSimSpecies(const ETroutSpeciesKind Species)
{
    switch (Species)
    {
        case ETroutSpeciesKind::Brown:
            return PocketWaterSim::TroutSpecies::Brown;
        case ETroutSpeciesKind::Brook:
            return PocketWaterSim::TroutSpecies::Brook;
        case ETroutSpeciesKind::Rainbow:
        default:
            return PocketWaterSim::TroutSpecies::Rainbow;
    }
}
}

ATroutActor::ATroutActor()
{
    PrimaryActorTick.bCanEverTick = true;

    TroutMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("TroutMesh"));
    SetRootComponent(TroutMesh);
    TroutMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    TroutMesh->SetGenerateOverlapEvents(false);
}

void ATroutActor::BeginPlay()
{
    Super::BeginPlay();

    HomeWorldLocation = GetActorLocation();
    SimState.Id = TCHAR_TO_UTF8(*GetName());
    SimState.Species = ToSimSpecies(TroutSpecies);
    SimState.LengthInches = LengthInches;
    SimState.PocketName = TCHAR_TO_UTF8(*PocketName.ToString());
}

void ATroutActor::Tick(const float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);

    SwimClock += DeltaSeconds;
    if (bFightPoseActive)
    {
        return;
    }

    const FVector Offset(
        FMath::Sin(SwimClock * 0.72f) * 8.0f,
        FMath::Cos(SwimClock * 0.58f) * 12.0f,
        FMath::Sin(SwimClock * 0.35f) * 2.0f);
    SetActorLocation(HomeWorldLocation + Offset);

    const FRotator Facing(0.0f, 180.0f + FMath::Sin(SwimClock * 0.4f) * 8.0f, 0.0f);
    SetActorRotation(Facing);
}

void ATroutActor::InitializeFromState(const PocketWaterSim::TroutState& InState, const URiverHydrodynamicsSubsystem& RiverSubsystem)
{
    SimState = InState;
    TroutSpecies = SimState.Species == PocketWaterSim::TroutSpecies::Brown ? ETroutSpeciesKind::Brown : (SimState.Species == PocketWaterSim::TroutSpecies::Brook ? ETroutSpeciesKind::Brook : ETroutSpeciesKind::Rainbow);
    LengthInches = static_cast<float>(SimState.LengthInches);
    PocketName = FName(SimState.PocketName.c_str());
    HomeWorldLocation = RiverSubsystem.RiverMetersToWorld(FVector2D(static_cast<float>(SimState.HomePositionMeters.X), static_cast<float>(SimState.HomePositionMeters.Y)), GetActorLocation().Z);
    SetActorLocation(HomeWorldLocation);
}

const PocketWaterSim::TroutState& ATroutActor::GetSimState() const
{
    return SimState;
}

void ATroutActor::SyncFromFightState(const PocketWaterSim::FightState& FightState, const URiverHydrodynamicsSubsystem& RiverSubsystem)
{
    bFightPoseActive = true;

    const FVector FishWorld = RiverSubsystem.RiverMetersToWorld(
        FVector2D(static_cast<float>(FightState.FishPositionMeters.X), static_cast<float>(FightState.FishPositionMeters.Y)),
        GetActorLocation().Z + (FightState.bShouldLeap ? 65.0f * static_cast<float>(FightState.LeapIntensity) : 0.0f));

    SetActorLocation(FMath::VInterpTo(GetActorLocation(), FishWorld, GetWorld()->GetDeltaSeconds(), 8.0f));
    const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(FightState.FishVelocityMetersPerSecond.Y, FightState.FishVelocityMetersPerSecond.X));
    SetActorRotation(FRotator(0.0f, Yaw, FightState.bShouldLeap ? -10.0f : 0.0f));
}

void ATroutActor::ClearFightPose()
{
    bFightPoseActive = false;
}
