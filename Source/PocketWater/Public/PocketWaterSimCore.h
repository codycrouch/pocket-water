#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace PocketWaterSim
{
enum class RiverZone
{
    HeadRiffle,
    BoulderPocket,
    MainSeam,
    FarUndercut,
    Tailout,
    NearShallow
};

enum class FlyCategory
{
    Dry,
    Nymph,
    Streamer
};

enum class HatchPhase
{
    NymphMorning,
    BWOCaddisHatch,
    EveningRise
};

enum class TroutSpecies
{
    Rainbow,
    Brown,
    Brook
};

enum class StrikeCueType
{
    DryRise,
    IndicatorDrop,
    StreamerJolt
};

enum class MendDirection
{
    Upstream,
    Downstream
};

enum class FightStatePhase
{
    Running,
    Headshaking,
    Tiring,
    Netted,
    BrokeOff,
    SpitHook
};

struct Vec2
{
    double X = 0.0;
    double Y = 0.0;
};

struct Boulder
{
    std::string Id;
    std::string DisplayName;
    std::string PocketName;
    Vec2 PositionMeters;
    double RadiusMeters = 0.0;
    bool bEmergent = false;
};

struct FoamSeam
{
    std::string Id;
    std::vector<Vec2> Points;
};

struct RiverMap
{
    double LengthMeters = 36.0;
    double WidthMeters = 22.0;
    std::vector<Boulder> Boulders;
    std::vector<FoamSeam> FoamSeams;
};

struct FlowSample
{
    Vec2 VelocityMetersPerSecond;
    double SpeedMetersPerSecond = 0.0;
    double DepthMeters = 0.0;
    double Turbulence = 0.0;
    RiverZone Zone = RiverZone::MainSeam;
    bool bInFoamSeam = false;
    std::string PocketName;
};

struct HatchWeightSet
{
    double NymphMorning = 0.0;
    double BWOCaddisHatch = 0.0;
    double EveningRise = 0.0;
};

struct FlyPattern
{
    std::string Id;
    std::string DisplayName;
    std::string ShortName;
    FlyCategory Category = FlyCategory::Dry;
    std::string Size;
    std::string Description;
    std::string Tip;
    double DragTolerance = 0.0;
    std::vector<RiverZone> PreferredZones;
    HatchWeightSet HatchWeights;
};

struct TroutSpeciesProfile
{
    TroutSpecies Species = TroutSpecies::Rainbow;
    std::string DisplayName;
    double MinLengthInches = 0.0;
    double MaxLengthInches = 0.0;
    double StrikeWindowSeconds = 2.5;
    double SpookDurationSeconds = 0.0;
    double DragSensitivity = 1.0;
    double JumpChance = 0.0;
    double StaminaFactor = 1.0;
    double RunSpeedMetersPerSecond = 0.0;
    std::vector<FlyCategory> PreferredCategories;
    std::vector<RiverZone> PreferredZones;
};

struct TroutState
{
    std::string Id;
    TroutSpecies Species = TroutSpecies::Rainbow;
    double LengthInches = 0.0;
    Vec2 HomePositionMeters;
    Vec2 PositionMeters;
    double FacingRadians = 0.0;
    RiverZone HoldingZone = RiverZone::MainSeam;
    std::string PocketName;
    double Interest = 0.0;
    double DragSensitivity = 1.0;
};

struct LineNode
{
    Vec2 PositionMeters;
    Vec2 VelocityMetersPerSecond;
};

struct LineState
{
    std::vector<LineNode> Nodes;
    Vec2 FlyPositionMeters;
    Vec2 FlyVelocityMetersPerSecond;
    Vec2 IndicatorPositionMeters;
    bool bHasIndicator = false;
    double DragMagnitude = 0.0;
    double DragFreeTimeSeconds = 0.0;
    double MendCooldownSeconds = 0.0;
    int LastMendDirection = 0;
    double LastMendWindowSeconds = 0.0;
    double StripPulse = 0.0;
    bool bInWater = false;
    double DriftTimeSeconds = 0.0;
    double PresentationScore = 1.0;
    double LineLengthMeters = 0.65;
};

struct CastState
{
    bool bActive = false;
    bool bInFlight = false;
    Vec2 TargetMeters;
    double Load = 0.0;
    int LoadDirection = 1;
    double FlightProgress = 0.0;
    double FlightDurationSeconds = 0.5;
    Vec2 StartMeters;
    Vec2 LandMeters;
    double PresentationScore = 1.0;
};

struct ReleaseCastResult
{
    CastState Cast;
    LineState Line;
};

struct CastFlightResult
{
    LineState Line;
    CastState Cast;
    bool bLanded = false;
    double PresentationScore = 0.0;
};

struct LineMutationResult
{
    LineState Line;
    bool bApplied = false;
};

struct StrikeEvaluation
{
    bool bShouldStrike = false;
    double QualityScore = 0.0;
    double StrikeWindowSeconds = 0.0;
    StrikeCueType Cue = StrikeCueType::DryRise;
    std::string Prompt;
};

struct FightState
{
    std::string TroutId;
    TroutSpecies Species = TroutSpecies::Rainbow;
    double LengthInches = 0.0;
    std::string PocketName;
    std::string FlyId;
    Vec2 FishPositionMeters;
    Vec2 FishVelocityMetersPerSecond;
    FightStatePhase Phase = FightStatePhase::Running;
    double PhaseTimeRemainingSeconds = 0.0;
    double PhaseDurationSeconds = 0.0;
    double Tension = 0.0;
    double Stamina = 0.0;
    double MaxStamina = 0.0;
    double LineOutMeters = 0.0;
    bool bAnglerHolding = false;
    int SteerDirection = 0;
    double OverTensionTimeSeconds = 0.0;
    double SlackTimeSeconds = 0.0;
    double ElapsedSeconds = 0.0;
    bool bShouldLeap = false;
    double LeapIntensity = 0.0;
    std::uint32_t RandomState = 0;
};

struct FightStepResult
{
    FightState Fight;
    std::string Prompt;
};

RiverMap CreateDefaultRiverMap();
std::vector<FlyPattern> CreateDefaultFlyPatterns();
std::vector<TroutSpeciesProfile> CreateDefaultSpeciesProfiles();
const FlyPattern& GetDefaultFlyPattern(const std::string& FlyId);
const TroutSpeciesProfile& GetDefaultSpeciesProfile(TroutSpecies Species);

FlowSample SampleFlow(const RiverMap& River, const Vec2& PositionMeters);
bool IsInFoamSeam(const RiverMap& River, const Vec2& PositionMeters, double WidthMeters);
std::string GetNearestPocketName(const RiverMap& River, const Vec2& PositionMeters);
double DistanceToNearestBoulder(const RiverMap& River, const Vec2& PositionMeters);

LineState CreateIdleLine(const Vec2& AnglerPositionMeters);
CastState StartCast(const Vec2& AnglerPositionMeters, const Vec2& TargetMeters);
CastState UpdateCastLoad(const CastState& Cast, double DtSeconds);
ReleaseCastResult ReleaseCast(
    const Vec2& AnglerPositionMeters,
    const CastState& Cast,
    const Vec2& TargetMeters,
    const FlyPattern& Fly);
CastFlightResult StepCastFlight(
    const LineState& Line,
    const CastState& Cast,
    const Vec2& AnglerPositionMeters,
    double DtSeconds);
LineState StepLineDrift(
    const LineState& Line,
    const RiverMap& River,
    const FlyPattern& Fly,
    const Vec2& AnglerPositionMeters,
    double DtSeconds);
LineMutationResult ApplyMend(const LineState& Line, MendDirection Direction);
LineMutationResult ApplyStrip(const LineState& Line, const Vec2& AnglerPositionMeters);

StrikeEvaluation EvaluateStrikeOpportunity(
    const TroutState& Trout,
    const LineState& Line,
    const FlyPattern& Fly,
    const TroutSpeciesProfile& Profile,
    HatchPhase Hatch,
    const RiverMap& River);

FightState StartFight(
    const TroutState& Trout,
    const TroutSpeciesProfile& Profile,
    const Vec2& FlyPositionMeters,
    const std::string& FlyId,
    const Vec2& AnglerPositionMeters,
    std::uint32_t RandomSeed);
FightStepResult StepFight(
    const FightState& Fight,
    bool bAnglerHolding,
    int SteerDirection,
    const Vec2& AnglerPositionMeters,
    const RiverMap& River,
    double DtSeconds,
    std::uint32_t RandomSeed);
} // namespace PocketWaterSim
