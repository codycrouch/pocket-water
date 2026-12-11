#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "PocketWaterTypes.generated.h"

UENUM(BlueprintType)
enum class EPocketWaterRiverZone : uint8
{
    HeadRiffle UMETA(DisplayName = "Head Riffle"),
    BoulderPocket UMETA(DisplayName = "Boulder Pocket"),
    MainSeam UMETA(DisplayName = "Main Seam"),
    FarUndercut UMETA(DisplayName = "Far Undercut"),
    Tailout UMETA(DisplayName = "Tailout"),
    NearShallow UMETA(DisplayName = "Near Shallow")
};

UENUM(BlueprintType)
enum class EFlyPatternCategory : uint8
{
    Dry UMETA(DisplayName = "Dry"),
    Nymph UMETA(DisplayName = "Nymph"),
    Streamer UMETA(DisplayName = "Streamer")
};

UENUM(BlueprintType)
enum class ETroutSpeciesKind : uint8
{
    Rainbow UMETA(DisplayName = "Rainbow Trout"),
    Brown UMETA(DisplayName = "Brown Trout"),
    Brook UMETA(DisplayName = "Brook Trout")
};

UENUM(BlueprintType)
enum class EPocketWaterPhase : uint8
{
    Idle UMETA(DisplayName = "Idle"),
    WalkingTrail UMETA(DisplayName = "Walking Trail"),
    Wading UMETA(DisplayName = "Wading"),
    Casting UMETA(DisplayName = "Casting"),
    CastFlight UMETA(DisplayName = "Cast Flight"),
    Drifting UMETA(DisplayName = "Drifting"),
    StrikeWindow UMETA(DisplayName = "Strike Window"),
    Fighting UMETA(DisplayName = "Fighting"),
    Landed UMETA(DisplayName = "Landed")
};

UENUM(BlueprintType)
enum class EFishFightState : uint8
{
    Running UMETA(DisplayName = "Running"),
    Headshaking UMETA(DisplayName = "Headshaking"),
    Tiring UMETA(DisplayName = "Tiring"),
    Netted UMETA(DisplayName = "Netted"),
    BrokeOff UMETA(DisplayName = "Broke Off"),
    SpitHook UMETA(DisplayName = "Spit Hook")
};

USTRUCT(BlueprintType)
struct POCKETWATER_API FHatchWeightSet
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    float NymphMorning = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    float BWOCaddisHatch = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    float EveningRise = 0.0f;
};

USTRUCT(BlueprintType)
struct POCKETWATER_API FFlyPatternRow : public FTableRowBase
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    FName FlyId = NAME_None;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    FString DisplayName;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    FString ShortName;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    EFlyPatternCategory Category = EFlyPatternCategory::Dry;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    FString Size;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    FString Description;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    FString Tip;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    FLinearColor PrimaryColor = FLinearColor::White;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    FLinearColor AccentColor = FLinearColor::White;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    float DragTolerance = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    TArray<EPocketWaterRiverZone> PreferredZones;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    FHatchWeightSet HatchWeights;
};

USTRUCT(BlueprintType)
struct POCKETWATER_API FTroutSpeciesRow : public FTableRowBase
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    ETroutSpeciesKind Species = ETroutSpeciesKind::Rainbow;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    FString DisplayName;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    float MinLengthInches = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    float MaxLengthInches = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    float StrikeWindowSec = 2.5f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    float SpookDurationSec = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    float DragSensitivity = 1.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    float JumpChance = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    float StaminaFactor = 1.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    float RunSpeedMetersPerSecond = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    TArray<EFlyPatternCategory> PreferredCategories;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    TArray<EPocketWaterRiverZone> PreferredZones;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    FLinearColor BackColor = FLinearColor::White;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    FLinearColor FlankColor = FLinearColor::White;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    FLinearColor StripeColor = FLinearColor::White;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    FString Description;
};

USTRUCT(BlueprintType)
struct POCKETWATER_API FCheesmanBoulderRow : public FTableRowBase
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    FName BoulderId = NAME_None;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    FString DisplayName;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    FName PocketName = NAME_None;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    bool bEmergent = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    FVector2D PositionMeters = FVector2D::ZeroVector;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    float RadiusMeters = 0.0f;
};

USTRUCT(BlueprintType)
struct POCKETWATER_API FCatchRecord
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    ETroutSpeciesKind Species = ETroutSpeciesKind::Rainbow;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    FString SpeciesLabel;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    float LengthInches = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    FName FlyId = NAME_None;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    FName PocketName = NAME_None;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    float CaughtAtSeconds = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    float BestDragFreeSeconds = 0.0f;
};

USTRUCT(BlueprintType)
struct POCKETWATER_API FWaterFlowSample
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    FVector2D VelocityMetersPerSecond = FVector2D::ZeroVector;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    float SpeedMetersPerSecond = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    float DepthMeters = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    float Turbulence = 0.0f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    EPocketWaterRiverZone RiverZone = EPocketWaterRiverZone::MainSeam;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    FName PocketName = NAME_None;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Pocket Water")
    bool bInFoamSeam = false;
};
