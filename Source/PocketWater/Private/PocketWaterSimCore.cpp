#include "PocketWaterSimCore.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace PocketWaterSim
{
namespace
{
constexpr double kRiverLengthMeters = 36.0;
constexpr double kRiverWidthMeters = 22.0;
constexpr int kLineNodeCount = 16;
constexpr double kMendCooldownSeconds = 0.65;
constexpr double kCastCycleSeconds = 1.15;
constexpr double kCastLoadSpeed = 2.0 / kCastCycleSeconds;
constexpr Vec2 kRodTipOffset { 0.6, 0.9 };

double Clamp(const double Value, const double MinValue, const double MaxValue)
{
    return std::max(MinValue, std::min(MaxValue, Value));
}

double Mix(const double A, const double B, const double Alpha)
{
    return A + (B - A) * Clamp(Alpha, 0.0, 1.0);
}

double Linstep(const double MinValue, const double MaxValue, const double Value)
{
    if (std::abs(MaxValue - MinValue) < 1e-6)
    {
        return Value >= MaxValue ? 1.0 : 0.0;
    }

    return Clamp((Value - MinValue) / (MaxValue - MinValue), 0.0, 1.0);
}

double SmoothStep01(const double Value)
{
    const double T = Clamp(Value, 0.0, 1.0);
    return T * T * (3.0 - 2.0 * T);
}

double SmoothBand(const double MinValue, const double MaxValue, const double Value, const double Feather)
{
    const double Rise = SmoothStep01(Linstep(MinValue - Feather, MinValue + Feather, Value));
    const double Fall = 1.0 - SmoothStep01(Linstep(MaxValue - Feather, MaxValue + Feather, Value));
    return Clamp(Rise * Fall, 0.0, 1.0);
}

double Gaussian(const double Value, const double Center, const double Width)
{
    const double SafeWidth = std::max(Width, 1e-6);
    const double Scaled = (Value - Center) / SafeWidth;
    return std::exp(-(Scaled * Scaled));
}

double Distance(const Vec2& A, const Vec2& B)
{
    return std::hypot(A.X - B.X, A.Y - B.Y);
}

double DistanceToSegment(const Vec2& Point, const Vec2& A, const Vec2& B)
{
    const double SegmentX = B.X - A.X;
    const double SegmentY = B.Y - A.Y;
    const double SegmentLengthSquared = SegmentX * SegmentX + SegmentY * SegmentY;
    if (SegmentLengthSquared <= 1e-8)
    {
        return Distance(Point, A);
    }

    const double Projection = Clamp(
        ((Point.X - A.X) * SegmentX + (Point.Y - A.Y) * SegmentY) / SegmentLengthSquared,
        0.0,
        1.0);
    const Vec2 Closest { A.X + SegmentX * Projection, A.Y + SegmentY * Projection };
    return Distance(Point, Closest);
}

Vec2 RodTipPosition(const Vec2& AnglerPositionMeters)
{
    return Vec2 { AnglerPositionMeters.X + kRodTipOffset.X, AnglerPositionMeters.Y + kRodTipOffset.Y };
}

Vec2 ClampToRiver(const Vec2& PositionMeters, const RiverMap& River)
{
    return Vec2 {
        Clamp(PositionMeters.X, 0.0, River.LengthMeters),
        Clamp(PositionMeters.Y, 0.0, River.WidthMeters)
    };
}

Vec2 ClampPlayable(const Vec2& PositionMeters)
{
    return Vec2 {
        Clamp(PositionMeters.X, 0.5, kRiverLengthMeters - 0.5),
        Clamp(PositionMeters.Y, 1.0, kRiverWidthMeters - 0.5)
    };
}

RiverZone ClassifyZone(const double X, const double Y, const bool bInBoulderPocket)
{
    if (bInBoulderPocket)
    {
        return RiverZone::BoulderPocket;
    }
    if (Y < 4.5)
    {
        return RiverZone::NearShallow;
    }
    if (Y >= 17.5 && X >= 10.0 && X <= 31.0)
    {
        return RiverZone::FarUndercut;
    }
    if (X < 10.0 && Y >= 4.0 && Y <= 18.0)
    {
        return RiverZone::HeadRiffle;
    }
    if (X > 28.0 && Y >= 4.0 && Y <= 18.0)
    {
        return RiverZone::Tailout;
    }
    return RiverZone::MainSeam;
}

std::vector<Boulder> BuildDefaultBoulders()
{
    return {
        Boulder { "boulder-upper", "Upper Granite", "Upper Boulder Pocket", Vec2 { 11.5, 10.5 }, 1.6, true },
        Boulder { "boulder-center", "Split-Current Rock", "Center Boulder Pocket", Vec2 { 18.2, 13.8 }, 1.9, true },
        Boulder { "boulder-lower", "Lower Channel Boulder", "Lower Boulder Pocket", Vec2 { 23.4, 8.8 }, 1.5, true },
        Boulder { "rock-mid-1", "Mid Cushion Stone", "Mid-Stream Cushion", Vec2 { 15.0, 7.4 }, 1.1, false },
        Boulder { "rock-far-1", "Far Shelf Rock", "Far Seam Pocket", Vec2 { 26.5, 15.5 }, 1.2, false }
    };
}

std::vector<FlyPattern> BuildDefaultFlyPatterns()
{
    return {
        FlyPattern {
            "parachute-adams",
            "Parachute Adams",
            "Adams",
            FlyCategory::Dry,
            "#14",
            "High-floating all-around mayfly dry with a bright post.",
            "Dead-drift along foam seams and mend before the belly grabs the line.",
            0.26,
            { RiverZone::MainSeam, RiverZone::BoulderPocket, RiverZone::Tailout },
            { 0.55, 0.95, 0.90 }
        },
        FlyPattern {
            "elk-hair-caddis",
            "Elk Hair Caddis",
            "Caddis",
            FlyCategory::Dry,
            "#16",
            "Buoyant caddis that rides choppy boulder pockets.",
            "Drop it behind granite shoulders and let it skate only a touch.",
            0.38,
            { RiverZone::BoulderPocket, RiverZone::HeadRiffle, RiverZone::FarUndercut },
            { 0.45, 0.95, 0.85 }
        },
        FlyPattern {
            "bwo",
            "Blue-Winged Olive",
            "BWO",
            FlyCategory::Dry,
            "#18",
            "Slender olive mayfly for slick tailouts and selective risers.",
            "Lead a rising fish and protect the float with an early upstream mend.",
            0.18,
            { RiverZone::Tailout, RiverZone::MainSeam, RiverZone::FarUndercut },
            { 0.40, 1.00, 0.80 }
        },
        FlyPattern {
            "pheasant-tail",
            "Pheasant Tail Nymph",
            "PT Nymph",
            FlyCategory::Nymph,
            "#16",
            "Classic bead-head mayfly nymph for head riffles and seams.",
            "Track the indicator and set as soon as it hesitates or dives.",
            0.36,
            { RiverZone::HeadRiffle, RiverZone::MainSeam, RiverZone::BoulderPocket },
            { 1.00, 0.70, 0.55 }
        },
        FlyPattern {
            "zebra-midge",
            "Zebra Midge",
            "Midge",
            FlyCategory::Nymph,
            "#20",
            "Fine deep drifter for slow cushions and clear tailouts.",
            "Let it sink through the soft side of a V-seam and watch for subtle dips.",
            0.28,
            { RiverZone::Tailout, RiverZone::BoulderPocket, RiverZone::NearShallow },
            { 0.90, 0.65, 0.60 }
        },
        FlyPattern {
            "woolly-bugger",
            "Olive Woolly Bugger",
            "Bugger",
            FlyCategory::Streamer,
            "#8",
            "Weighted marabou streamer for undercuts and boulder tails.",
            "Strip short and pause while the fly swings across the soft edge.",
            1.25,
            { RiverZone::FarUndercut, RiverZone::BoulderPocket, RiverZone::MainSeam },
            { 0.90, 0.65, 0.95 }
        }
    };
}

std::vector<TroutSpeciesProfile> BuildDefaultSpeciesProfiles()
{
    return {
        TroutSpeciesProfile {
            TroutSpecies::Rainbow,
            "Rainbow Trout",
            10.0,
            19.0,
            2.5,
            12.0,
            1.0,
            0.42,
            1.0,
            4.8,
            { FlyCategory::Dry, FlyCategory::Nymph },
            { RiverZone::MainSeam, RiverZone::BoulderPocket, RiverZone::HeadRiffle }
        },
        TroutSpeciesProfile {
            TroutSpecies::Brown,
            "Brown Trout",
            12.0,
            22.0,
            2.5,
            18.0,
            1.35,
            0.18,
            1.25,
            4.4,
            { FlyCategory::Streamer, FlyCategory::Dry, FlyCategory::Nymph },
            { RiverZone::FarUndercut, RiverZone::BoulderPocket, RiverZone::Tailout }
        },
        TroutSpeciesProfile {
            TroutSpecies::Brook,
            "Brook Trout",
            8.0,
            14.0,
            2.5,
            8.0,
            0.8,
            0.22,
            0.78,
            3.6,
            { FlyCategory::Dry, FlyCategory::Nymph },
            { RiverZone::NearShallow, RiverZone::HeadRiffle, RiverZone::BoulderPocket }
        }
    };
}

const std::vector<FlyPattern>& DefaultFlyPatterns()
{
    static const std::vector<FlyPattern> Patterns = BuildDefaultFlyPatterns();
    return Patterns;
}

const std::vector<TroutSpeciesProfile>& DefaultSpeciesProfiles()
{
    static const std::vector<TroutSpeciesProfile> Profiles = BuildDefaultSpeciesProfiles();
    return Profiles;
}

double HatchWeightForPhase(const HatchWeightSet& Weights, const HatchPhase Phase)
{
    switch (Phase)
    {
        case HatchPhase::NymphMorning:
            return Weights.NymphMorning;
        case HatchPhase::BWOCaddisHatch:
            return Weights.BWOCaddisHatch;
        case HatchPhase::EveningRise:
        default:
            return Weights.EveningRise;
    }
}

bool ContainsZone(const std::vector<RiverZone>& Zones, const RiverZone Zone)
{
    return std::find(Zones.begin(), Zones.end(), Zone) != Zones.end();
}

bool ContainsCategory(const std::vector<FlyCategory>& Categories, const FlyCategory Category)
{
    return std::find(Categories.begin(), Categories.end(), Category) != Categories.end();
}

StrikeCueType CueForFly(const FlyPattern& Fly)
{
    switch (Fly.Category)
    {
        case FlyCategory::Dry:
            return StrikeCueType::DryRise;
        case FlyCategory::Nymph:
            return StrikeCueType::IndicatorDrop;
        case FlyCategory::Streamer:
        default:
            return StrikeCueType::StreamerJolt;
    }
}

std::uint32_t AdvanceRandom(std::uint32_t& State)
{
    if (State == 0U)
    {
        State = 0x9E3779B9U;
    }

    State = State * 1664525U + 1013904223U;
    return State;
}

double Random01(std::uint32_t& State)
{
    return static_cast<double>(AdvanceRandom(State)) / static_cast<double>(std::numeric_limits<std::uint32_t>::max());
}

std::vector<LineNode> BuildStraightNodes(const Vec2& StartMeters, const Vec2& EndMeters)
{
    std::vector<LineNode> Nodes;
    Nodes.reserve(static_cast<std::size_t>(kLineNodeCount));

    for (int Index = 0; Index < kLineNodeCount; ++Index)
    {
        const double T = static_cast<double>(Index) / static_cast<double>(kLineNodeCount - 1);
        Nodes.push_back(LineNode {
            Vec2 {
                StartMeters.X + (EndMeters.X - StartMeters.X) * T,
                StartMeters.Y + (EndMeters.Y - StartMeters.Y) * T
            },
            Vec2 { 0.0, 0.0 }
        });
    }

    return Nodes;
}

std::vector<LineNode> BuildCurvedNodes(const Vec2& StartMeters, const Vec2& EndMeters, const double SlackMeters, const double LoopAmount)
{
    std::vector<LineNode> Nodes;
    Nodes.reserve(static_cast<std::size_t>(kLineNodeCount));

    const double Dx = EndMeters.X - StartMeters.X;
    const double Dy = EndMeters.Y - StartMeters.Y;
    const double DistanceMeters = std::hypot(Dx, Dy);
    const double SafeDistance = DistanceMeters > 1e-6 ? DistanceMeters : 1.0;
    const double NormalX = -Dy / SafeDistance;
    const double NormalY = Dx / SafeDistance;

    for (int Index = 0; Index < kLineNodeCount; ++Index)
    {
        const double T = static_cast<double>(Index) / static_cast<double>(kLineNodeCount - 1);
        const double Belly = std::sin(M_PI * T);
        const double HeadLoop = std::exp(-std::pow((T - 0.82) / 0.16, 2.0));
        const double TailLift = std::exp(-std::pow((T - 0.28) / 0.23, 2.0));

        Nodes.push_back(LineNode {
            Vec2 {
                StartMeters.X + Dx * T + NormalX * SlackMeters * Belly - (Dx / SafeDistance) * LoopAmount * HeadLoop * 0.12,
                StartMeters.Y + Dy * T + NormalY * SlackMeters * Belly + TailLift * LoopAmount * 0.08
            },
            Vec2 { 0.0, 0.0 }
        });
    }

    return Nodes;
}

void EnforceBoulderDeflection(std::vector<LineNode>& Nodes, const RiverMap& River)
{
    for (std::size_t Index = 1; Index < Nodes.size(); ++Index)
    {
        for (const Boulder& BoulderRef : River.Boulders)
        {
            if (!BoulderRef.bEmergent)
            {
                continue;
            }

            const double Dx = Nodes[Index].PositionMeters.X - BoulderRef.PositionMeters.X;
            const double Dy = Nodes[Index].PositionMeters.Y - BoulderRef.PositionMeters.Y;
            const double Dist = std::hypot(Dx, Dy);
            const double SafeDist = Dist > 1e-6 ? Dist : 1e-6;
            const double MinDistance = BoulderRef.RadiusMeters + 0.14;

            if (Dist < MinDistance)
            {
                const double Push = MinDistance / SafeDist;
                Nodes[Index].PositionMeters.X = BoulderRef.PositionMeters.X + Dx * Push;
                Nodes[Index].PositionMeters.Y = BoulderRef.PositionMeters.Y + Dy * Push;
                Nodes[Index].VelocityMetersPerSecond.X *= 0.82;
                Nodes[Index].VelocityMetersPerSecond.Y *= 0.82;
            }
        }

        Nodes[Index].PositionMeters = ClampPlayable(Nodes[Index].PositionMeters);
    }
}

FlowSample SampleFlowInternal(const RiverMap& River, const Vec2& PositionMeters, const bool bPopulateMetadata)
{
    const double X = Clamp(PositionMeters.X, 0.0, River.LengthMeters);
    const double Y = Clamp(PositionMeters.Y, 0.0, River.WidthMeters);

    const double NearWeight = std::pow(1.0 - Linstep(0.0, 4.5, Y), 1.1);
    const double MainWeight = Gaussian(Y, 11.5, 4.25);
    const double RiffleWeight = 1.0 - SmoothStep01(Linstep(7.4, 10.1, X));
    const double TailWeight = SmoothStep01(Linstep(27.6, 32.4, X));
    const double FarWeight = SmoothBand(17.5, 21.5, Y, 0.9) * SmoothBand(10.0, 31.0, X, 1.8);

    const double MidVx = 0.82 + 0.88 * MainWeight + 0.18 * Gaussian(Y, 8.6, 2.2);
    const double NearVx = 0.35 + 0.45 * Linstep(0.0, 4.5, Y);
    const double RiffleVx = 1.6 + 0.42 * MainWeight + 0.18 * Gaussian(Y, 14.2, 2.6);
    const double FarVx = 0.85 + 0.4 * Gaussian(Y, 19.2, 1.55);
    const double TailVx = 0.45 + 0.26 * MainWeight + 0.08 * Gaussian(Y, 10.5, 4.8);

    double Vx = MidVx;
    Vx = Mix(Vx, NearVx, NearWeight);
    Vx = Mix(Vx, FarVx, FarWeight);
    Vx = Mix(Vx, RiffleVx, RiffleWeight);
    Vx = Mix(Vx, TailVx, TailWeight);

    double Depth = 0.7 + 0.68 * MainWeight;
    Depth = Mix(Depth, 0.3 + 0.35 * Linstep(0.0, 4.5, Y), NearWeight);
    Depth = Mix(Depth, 1.4 + 0.8 * Gaussian(Y, 19.4, 1.55), FarWeight);
    Depth = Mix(Depth, 0.45 + 0.4 * Gaussian(Y, 11.2, 4.8), RiffleWeight);
    Depth = Mix(Depth, 0.6 + 0.48 * Gaussian(Y, 11.2, 5.4), TailWeight);

    double Turbulence = 0.14 + 0.1 * MainWeight;
    Turbulence = Mix(Turbulence, 0.08 + 0.05 * Linstep(0.0, 4.5, Y), NearWeight);
    Turbulence = Mix(Turbulence, 0.09 + 0.05 * Gaussian(Y, 19.2, 1.6), FarWeight);
    Turbulence = Mix(Turbulence, 0.5 + 0.18 * Gaussian(Y, 11.5, 4.8), RiffleWeight);
    Turbulence = Mix(Turbulence, 0.06 + 0.06 * MainWeight, TailWeight);

    double Vy = 0.04 * std::sin(X * 0.42 + Y * 0.18) * RiffleWeight +
        0.03 * std::sin(X * 0.22 - Y * 0.37) * (1.0 - NearWeight);
    bool bInBoulderPocket = false;

    for (const Boulder& BoulderRef : River.Boulders)
    {
        const double Dx = X - BoulderRef.PositionMeters.X;
        const double Dy = Y - BoulderRef.PositionMeters.Y;
        const double Dist = std::hypot(Dx, Dy);
        const double ShoulderWidth = BoulderRef.RadiusMeters * 0.95;
        const double SeamWidth = BoulderRef.RadiusMeters * 0.9;
        const double WakeLength = BoulderRef.RadiusMeters * (BoulderRef.bEmergent ? 4.5 : 3.1);
        const double WakeWidth = BoulderRef.RadiusMeters * (BoulderRef.bEmergent ? 1.05 : 0.85);

        const double NoseWeight = SmoothBand(-BoulderRef.RadiusMeters * 1.1, BoulderRef.RadiusMeters * 0.25, Dx, BoulderRef.RadiusMeters * 0.25) *
            SmoothBand(-BoulderRef.RadiusMeters * 1.05, BoulderRef.RadiusMeters * 1.05, Dy, BoulderRef.RadiusMeters * 0.12);
        if (NoseWeight > 0.0)
        {
            Vx = Mix(Vx, std::max(0.35, Vx - 0.22 * NoseWeight), NoseWeight * 0.75);
            Vy += (Dy >= 0.0 ? 1.0 : -1.0) * 0.24 * NoseWeight;
            Turbulence += NoseWeight * 0.08;
            Depth = Mix(Depth, BoulderRef.bEmergent ? 0.34 : 0.5, NoseWeight * (BoulderRef.bEmergent ? 0.55 : 0.3));
        }

        const double SeamWeight = SmoothBand(-BoulderRef.RadiusMeters * 0.35, BoulderRef.RadiusMeters * 2.3, Dx, BoulderRef.RadiusMeters * 0.45) *
            Clamp(1.0 - std::abs(std::abs(Dy) - ShoulderWidth) / SeamWidth, 0.0, 1.0);
        if (SeamWeight > 0.0)
        {
            Vx += Mix(0.35, 0.55, SeamWeight) * (BoulderRef.bEmergent ? 1.0 : 0.55);
            Vy += (Dy >= 0.0 ? 1.0 : -1.0) * 0.2 * SeamWeight * (Dx < BoulderRef.RadiusMeters * 0.45 ? 1.0 : -0.3);
            Turbulence += SeamWeight * 0.18;
        }

        const double WakeWeight = SmoothBand(BoulderRef.RadiusMeters * 0.35, WakeLength, Dx, BoulderRef.RadiusMeters * 0.3) *
            SmoothBand(-WakeWidth, WakeWidth, Dy, BoulderRef.RadiusMeters * 0.1);
        if (WakeWeight > 0.0)
        {
            const double EddyTarget = 0.2 + 0.35 * (1.0 - Linstep(BoulderRef.RadiusMeters * 0.35, WakeLength, Dx));
            Vx = Mix(Vx, EddyTarget, WakeWeight * (BoulderRef.bEmergent ? 0.9 : 0.65));
            Vy += -(Dy >= 0.0 ? 1.0 : -1.0) * 0.12 * WakeWeight * (1.0 - Linstep(BoulderRef.RadiusMeters * 0.35, WakeLength, Dx));
            Turbulence += WakeWeight * 0.12;
            Depth += WakeWeight * (BoulderRef.bEmergent ? 0.12 : 0.08);
            if (WakeWeight > 0.25)
            {
                bInBoulderPocket = true;
            }
        }

        if (Dist < BoulderRef.RadiusMeters * (BoulderRef.bEmergent ? 1.08 : 0.92))
        {
            Depth = Mix(Depth, BoulderRef.bEmergent ? 0.25 : 0.45, BoulderRef.bEmergent ? 0.95 : 0.45);
            Turbulence += BoulderRef.bEmergent ? 0.08 : 0.03;
        }
    }

    FlowSample Result {};
    Result.VelocityMetersPerSecond = Vec2 { Clamp(Vx, 0.18, 2.35), Clamp(Vy, -0.62, 0.62) };
    Result.SpeedMetersPerSecond = std::hypot(Result.VelocityMetersPerSecond.X, Result.VelocityMetersPerSecond.Y);
    Result.DepthMeters = Clamp(Depth, 0.2, 2.3);
    Result.Turbulence = Clamp(Turbulence, 0.0, 1.0);
    Result.Zone = ClassifyZone(X, Y, bInBoulderPocket);

    if (bPopulateMetadata)
    {
        Result.PocketName = GetNearestPocketName(River, Vec2 { X, Y });
        Result.bInFoamSeam = IsInFoamSeam(River, Vec2 { X, Y }, 0.9);
    }

    return Result;
}

FoamSeam TraceFoamPath(const RiverMap& River, const std::string& Id, const Vec2& StartMeters)
{
    FoamSeam Seam {};
    Seam.Id = Id;

    Vec2 Current = ClampToRiver(StartMeters, River);
    for (int Step = 0; Step < 80 && Current.X < River.LengthMeters - 0.35; ++Step)
    {
        if (Seam.Points.empty() || (Current.X - Seam.Points.back().X) >= 0.7)
        {
            Seam.Points.push_back(Current);
        }

        const FlowSample Flow = SampleFlowInternal(River, Current, false);
        const double Norm = std::max(std::hypot(Flow.VelocityMetersPerSecond.X, Flow.VelocityMetersPerSecond.Y), 1e-6);
        const double DirectionX = std::max(0.3, Flow.VelocityMetersPerSecond.X / Norm);
        const double DirectionY = Flow.VelocityMetersPerSecond.Y / Norm;
        const double StepSize = 0.58 + Flow.Turbulence * 0.18;

        Current = ClampToRiver(Vec2 {
            Current.X + DirectionX * StepSize,
            Current.Y + DirectionY * StepSize
        }, River);

        if (!Seam.Points.empty() && Current.X <= Seam.Points.back().X)
        {
            Current.X = Clamp(Seam.Points.back().X + 0.22, 0.0, River.LengthMeters);
        }
    }

    if (Seam.Points.empty() || Seam.Points.back().X < River.LengthMeters - 0.25)
    {
        Seam.Points.push_back(Vec2 { River.LengthMeters - 0.2, Clamp(Current.Y, 0.0, River.WidthMeters) });
    }

    return Seam;
}

std::vector<FoamSeam> BuildFoamSeams(const RiverMap& River)
{
    return {
        TraceFoamPath(River, "riffle-upper-chute", Vec2 { 1.0, 14.7 }),
        TraceFoamPath(River, "riffle-main-chute", Vec2 { 1.1, 11.5 }),
        TraceFoamPath(River, "riffle-lower-chute", Vec2 { 1.0, 8.0 }),
        TraceFoamPath(River, "upper-boulder-v", Vec2 { 9.8, 12.1 }),
        TraceFoamPath(River, "center-boulder-v", Vec2 { 15.6, 15.7 }),
        TraceFoamPath(River, "far-bank-seam", Vec2 { 6.4, 17.9 })
    };
}

std::string PromptForPhase(const FightStatePhase Phase)
{
    switch (Phase)
    {
        case FightStatePhase::Running:
            return "Fish running - RELEASE";
        case FightStatePhase::Headshaking:
            return "Headshakes - TAP gently";
        case FightStatePhase::Tiring:
            return "Fish tiring - HOLD CLICK or SPACE to reel in";
        case FightStatePhase::Netted:
            return "Fish ready to hand";
        case FightStatePhase::BrokeOff:
            return "Tippet parted";
        case FightStatePhase::SpitHook:
        default:
            return "Fish threw the fly";
    }
}

double NextPhaseDuration(FightStatePhase Phase, std::uint32_t& RandomState)
{
    const double Roll = Random01(RandomState);
    switch (Phase)
    {
        case FightStatePhase::Running:
            return 3.0 + Roll * 2.0;
        case FightStatePhase::Headshaking:
            return 3.0 + Roll * 1.0;
        case FightStatePhase::Tiring:
            return 3.0 + Roll * 2.0;
        default:
            return 0.0;
    }
}

FightStatePhase ChooseNextPhase(const FightState& Fight, const TroutSpeciesProfile& Profile, std::uint32_t& RandomState)
{
    const double Roll = Random01(RandomState);
    if (Fight.Phase == FightStatePhase::Running)
    {
        return Roll < (0.55 + Profile.JumpChance * 0.15) ? FightStatePhase::Headshaking : FightStatePhase::Tiring;
    }
    if (Fight.Phase == FightStatePhase::Headshaking)
    {
        return Roll < 0.48 ? FightStatePhase::Running : FightStatePhase::Tiring;
    }

    if (Fight.Stamina > Fight.MaxStamina * 0.25)
    {
        return Roll < 0.68 ? FightStatePhase::Running : FightStatePhase::Headshaking;
    }

    return FightStatePhase::Tiring;
}
} // namespace

RiverMap CreateDefaultRiverMap()
{
    RiverMap River {};
    River.LengthMeters = kRiverLengthMeters;
    River.WidthMeters = kRiverWidthMeters;
    River.Boulders = BuildDefaultBoulders();
    River.FoamSeams = BuildFoamSeams(River);
    return River;
}

std::vector<FlyPattern> CreateDefaultFlyPatterns()
{
    return DefaultFlyPatterns();
}

std::vector<TroutSpeciesProfile> CreateDefaultSpeciesProfiles()
{
    return DefaultSpeciesProfiles();
}

const FlyPattern& GetDefaultFlyPattern(const std::string& FlyId)
{
    const auto& Patterns = DefaultFlyPatterns();
    const auto It = std::find_if(Patterns.begin(), Patterns.end(), [&FlyId](const FlyPattern& Pattern)
    {
        return Pattern.Id == FlyId;
    });

    if (It == Patterns.end())
    {
        throw std::runtime_error("Unknown fly pattern: " + FlyId);
    }

    return *It;
}

const TroutSpeciesProfile& GetDefaultSpeciesProfile(const TroutSpecies Species)
{
    const auto& Profiles = DefaultSpeciesProfiles();
    const auto It = std::find_if(Profiles.begin(), Profiles.end(), [Species](const TroutSpeciesProfile& Profile)
    {
        return Profile.Species == Species;
    });

    if (It == Profiles.end())
    {
        throw std::runtime_error("Unknown trout species profile");
    }

    return *It;
}

FlowSample SampleFlow(const RiverMap& River, const Vec2& PositionMeters)
{
    return SampleFlowInternal(River, PositionMeters, true);
}

bool IsInFoamSeam(const RiverMap& River, const Vec2& PositionMeters, const double WidthMeters)
{
    for (const FoamSeam& Seam : River.FoamSeams)
    {
        if (Seam.Points.size() < 2)
        {
            continue;
        }

        for (std::size_t Index = 1; Index < Seam.Points.size(); ++Index)
        {
            if (DistanceToSegment(PositionMeters, Seam.Points[Index - 1], Seam.Points[Index]) <= WidthMeters)
            {
                return true;
            }
        }
    }

    return false;
}

std::string GetNearestPocketName(const RiverMap& River, const Vec2& PositionMeters)
{
    for (const Boulder& BoulderRef : River.Boulders)
    {
        const double Dx = PositionMeters.X - BoulderRef.PositionMeters.X;
        const double Dy = PositionMeters.Y - BoulderRef.PositionMeters.Y;
        if (Dx >= -BoulderRef.RadiusMeters * 0.75 && Dx <= BoulderRef.RadiusMeters * 4.8 && std::abs(Dy) <= BoulderRef.RadiusMeters * 1.85)
        {
            return BoulderRef.PocketName;
        }
    }

    if (PositionMeters.X < 10.0 && PositionMeters.Y >= 4.0 && PositionMeters.Y <= 18.0)
    {
        return "Head Riffle";
    }
    if (PositionMeters.Y >= 17.5 && PositionMeters.X >= 10.0 && PositionMeters.X <= 31.0)
    {
        return "Far Willow Undercut";
    }
    if (PositionMeters.X > 28.0 && PositionMeters.Y >= 4.0 && PositionMeters.Y <= 18.0)
    {
        return "Tailout Slick";
    }
    if (PositionMeters.Y < 4.5)
    {
        return "Near Bank Margin";
    }
    return "Main Foam Seam";
}

double DistanceToNearestBoulder(const RiverMap& River, const Vec2& PositionMeters)
{
    double Nearest = std::numeric_limits<double>::infinity();
    for (const Boulder& BoulderRef : River.Boulders)
    {
        const double Dist = Distance(PositionMeters, BoulderRef.PositionMeters) - BoulderRef.RadiusMeters;
        Nearest = std::min(Nearest, Dist);
    }
    return Nearest;
}

LineState CreateIdleLine(const Vec2& AnglerPositionMeters)
{
    const Vec2 Tip = RodTipPosition(AnglerPositionMeters);
    const Vec2 TuckedFly { Tip.X + 0.08, Tip.Y - 0.15 };

    LineState Line {};
    Line.Nodes = BuildStraightNodes(Tip, TuckedFly);
    Line.FlyPositionMeters = TuckedFly;
    Line.FlyVelocityMetersPerSecond = Vec2 { 0.0, 0.0 };
    Line.LineLengthMeters = 0.65;
    Line.PresentationScore = 1.0;
    return Line;
}

CastState StartCast(const Vec2& AnglerPositionMeters, const Vec2& TargetMeters)
{
    CastState Cast {};
    Cast.bActive = true;
    Cast.TargetMeters = ClampPlayable(TargetMeters);
    Cast.Load = 0.12;
    Cast.LoadDirection = 1;
    Cast.FlightDurationSeconds = 0.5;
    Cast.StartMeters = RodTipPosition(AnglerPositionMeters);
    Cast.LandMeters = Cast.TargetMeters;
    Cast.PresentationScore = 0.8;
    return Cast;
}

CastState UpdateCastLoad(const CastState& Cast, const double DtSeconds)
{
    if (!Cast.bActive || Cast.bInFlight)
    {
        return Cast;
    }

    double Load = Cast.Load + static_cast<double>(Cast.LoadDirection) * kCastLoadSpeed * DtSeconds;
    int LoadDirection = Cast.LoadDirection;
    if (Load >= 1.0)
    {
        Load = 1.0 - (Load - 1.0);
        LoadDirection = -1;
    }
    else if (Load <= 0.0)
    {
        Load = std::abs(Load);
        LoadDirection = 1;
    }

    CastState Next = Cast;
    Next.Load = Clamp(Load, 0.0, 1.0);
    Next.LoadDirection = LoadDirection;
    return Next;
}

ReleaseCastResult ReleaseCast(
    const Vec2& AnglerPositionMeters,
    const CastState& Cast,
    const Vec2& TargetMeters,
    const FlyPattern& Fly)
{
    const Vec2 Tip = RodTipPosition(AnglerPositionMeters);
    const Vec2 ClampedTarget = ClampPlayable(TargetMeters);
    const double Dx = ClampedTarget.X - Tip.X;
    const double Dy = ClampedTarget.Y - Tip.Y;
    const double RawDistance = std::hypot(Dx, Dy);
    const double SafeDistance = RawDistance > 1e-6 ? RawDistance : 1.0;
    const double Load = Clamp(Cast.Load, 0.0, 1.0);
    const double UnitX = RawDistance > 1e-6 ? Dx / RawDistance : 1.0;
    const double UnitY = RawDistance > 1e-6 ? Dy / RawDistance : 0.0;
    const double PerpX = -UnitY;
    const double PerpY = UnitX;

    double ReachFactor = 1.0;
    double PresentationScore = 0.82;
    double ScatterAlong = 0.0;
    double ScatterAcross = 0.0;

    if (Load >= 0.65 && Load <= 0.95)
    {
        const double Sweet = 1.0 - std::abs(Load - 0.8) / 0.15;
        ReachFactor = Mix(0.985, 1.003, Clamp(Sweet, 0.0, 1.0));
        PresentationScore = 0.78 + 0.18 * Clamp(Sweet, 0.0, 1.0);
        ScatterAlong = 0.04 * std::cos(Load * 11.0 + RawDistance * 0.25);
        ScatterAcross = 0.05 * std::sin(Load * 9.0 + RawDistance * 0.2);
    }
    else if (Load < 0.35)
    {
        const double Under = Load / 0.35;
        ReachFactor = 0.68 + Under * 0.18;
        PresentationScore = 0.22 + Under * 0.2;
        ScatterAlong = -0.3 - (0.35 - Load) * 1.05;
        ScatterAcross = 0.55 * std::sin(Load * 13.0 + RawDistance * 0.27);
    }
    else if (Load < 0.45)
    {
        const double Under = (Load - 0.35) / 0.1;
        ReachFactor = 0.86 + Under * 0.08;
        PresentationScore = 0.4 + Under * 0.12;
        ScatterAlong = -0.16 * (1.0 - Under);
        ScatterAcross = 0.22 * std::sin(Load * 10.0 + RawDistance * 0.27);
    }
    else if (Load < 0.65)
    {
        const double Building = (Load - 0.45) / 0.2;
        ReachFactor = 0.94 + Building * 0.05;
        PresentationScore = 0.52 + Building * 0.24;
        ScatterAcross = 0.14 * std::sin(Load * 8.0 + RawDistance * 0.18);
    }
    else
    {
        const double Snap = Clamp((Load - 0.95) / 0.05, 0.0, 1.0);
        ReachFactor = 1.01 + Snap * 0.06;
        PresentationScore = 0.42 - Snap * 0.16;
        ScatterAlong = 0.25 + Snap * 0.35;
        ScatterAcross = 0.42 * std::sin(Load * 12.0 + RawDistance * 0.21);
    }

    if (Fly.Category == FlyCategory::Streamer)
    {
        PresentationScore = Clamp(PresentationScore + 0.04, 0.0, 1.0);
    }

    const Vec2 LandMeters = ClampPlayable(Vec2 {
        Tip.X + UnitX * (RawDistance * ReachFactor + ScatterAlong) + PerpX * ScatterAcross,
        Tip.Y + UnitY * (RawDistance * ReachFactor + ScatterAlong) + PerpY * ScatterAcross
    });

    const double LineLength = std::max(2.0, Distance(LandMeters, Tip)) + Mix(0.12, 0.38, 1.0 - Clamp(PresentationScore, 0.0, 1.0));
    const double FlightDuration = Clamp(0.35 + SafeDistance * 0.018, 0.35, 0.75);

    ReleaseCastResult Result {};
    Result.Cast = Cast;
    Result.Cast.bActive = false;
    Result.Cast.bInFlight = true;
    Result.Cast.TargetMeters = ClampedTarget;
    Result.Cast.StartMeters = Tip;
    Result.Cast.LandMeters = LandMeters;
    Result.Cast.FlightProgress = 0.0;
    Result.Cast.FlightDurationSeconds = FlightDuration;
    Result.Cast.PresentationScore = Clamp(PresentationScore, 0.0, 1.0);

    Result.Line = CreateIdleLine(AnglerPositionMeters);
    Result.Line.PresentationScore = Result.Cast.PresentationScore;
    Result.Line.LineLengthMeters = LineLength;
    return Result;
}

CastFlightResult StepCastFlight(
    const LineState& Line,
    const CastState& Cast,
    const Vec2& AnglerPositionMeters,
    const double DtSeconds)
{
    if (!Cast.bInFlight)
    {
        return CastFlightResult { Line, Cast, false, Cast.PresentationScore };
    }

    const Vec2 Tip = RodTipPosition(AnglerPositionMeters);
    const double NextProgress = std::min(1.0, Cast.FlightProgress + DtSeconds / std::max(0.05, Cast.FlightDurationSeconds));
    const double Eased = 1.0 - std::pow(1.0 - NextProgress, 2.2);
    const Vec2 FlyPosition {
        Cast.StartMeters.X + (Cast.LandMeters.X - Cast.StartMeters.X) * Eased,
        Cast.StartMeters.Y + (Cast.LandMeters.Y - Cast.StartMeters.Y) * Eased
    };

    const bool bLanded = NextProgress >= 1.0;
    const double CastSlack = bLanded ? 0.18 : std::max(0.12, (1.0 - NextProgress) * 1.6);
    const double LoopShape = bLanded ? 0.0 : (1.0 - NextProgress) * std::max(0.8, Cast.FlightDurationSeconds * 3.0);

    LineState NextLine = Line;
    NextLine.Nodes = bLanded ? BuildCurvedNodes(Tip, Cast.LandMeters, CastSlack, 0.0) : BuildCurvedNodes(Tip, FlyPosition, CastSlack, LoopShape);
    NextLine.FlyPositionMeters = bLanded ? Cast.LandMeters : FlyPosition;
    NextLine.FlyVelocityMetersPerSecond = Vec2 { 0.0, 0.0 };
    NextLine.bInWater = bLanded;
    NextLine.DriftTimeSeconds = 0.0;
    NextLine.DragMagnitude = 0.0;
    NextLine.DragFreeTimeSeconds = 0.0;
    NextLine.PresentationScore = Cast.PresentationScore;
    NextLine.LineLengthMeters = std::max(2.0, Distance(Cast.LandMeters, Tip));

    CastState NextCast = Cast;
    NextCast.FlightProgress = NextProgress;
    NextCast.bInFlight = !bLanded;

    return CastFlightResult { NextLine, NextCast, bLanded, Cast.PresentationScore };
}

LineState StepLineDrift(
    const LineState& Line,
    const RiverMap& River,
    const FlyPattern& Fly,
    const Vec2& AnglerPositionMeters,
    const double DtSeconds)
{
    if (!Line.bInWater || Line.Nodes.size() < 2)
    {
        return Line;
    }

    const Vec2 Tip = RodTipPosition(AnglerPositionMeters);
    std::vector<Vec2> PreviousPositions;
    PreviousPositions.reserve(Line.Nodes.size());
    std::vector<LineNode> Nodes = Line.Nodes;
    for (const LineNode& Node : Line.Nodes)
    {
        PreviousPositions.push_back(Node.PositionMeters);
    }

    Nodes[0].PositionMeters = Tip;
    Nodes[0].VelocityMetersPerSecond = Vec2 { 0.0, 0.0 };

    const std::size_t LastIndex = Nodes.size() - 1;
    for (std::size_t Index = 1; Index < LastIndex; ++Index)
    {
        const double T = static_cast<double>(Index) / static_cast<double>(LastIndex);
        const FlowSample Flow = SampleFlowInternal(River, Nodes[Index].PositionMeters, false);
        const double WaterInfluence = 0.45 + 0.55 * std::sin(M_PI * T);
        const double StripDx = Tip.X - Nodes[Index].PositionMeters.X;
        const double StripDy = Tip.Y - Nodes[Index].PositionMeters.Y;
        const double StripDistance = std::max(std::hypot(StripDx, StripDy), 1e-6);
        const double StripWeight = std::pow(T, 1.7) * Line.StripPulse;
        const double StripPullX = (StripDx / StripDistance) * 2.35 * StripWeight;
        const double StripPullY = (StripDy / StripDistance) * 2.35 * StripWeight;
        const double NextVelX = Mix(Nodes[Index].VelocityMetersPerSecond.X, Flow.VelocityMetersPerSecond.X + StripPullX, 0.42 * WaterInfluence);
        const double NextVelY = Mix(Nodes[Index].VelocityMetersPerSecond.Y, Flow.VelocityMetersPerSecond.Y + StripPullY, 0.42 * WaterInfluence);
        Nodes[Index].VelocityMetersPerSecond = Vec2 { NextVelX, NextVelY };
        Nodes[Index].PositionMeters.X += NextVelX * DtSeconds;
        Nodes[Index].PositionMeters.Y += NextVelY * DtSeconds;
    }

    LineNode& FlyNode = Nodes[LastIndex];
    LineNode& LeaderNode = Nodes[LastIndex - 1];
    const FlowSample FlyFlow = SampleFlowInternal(River, FlyNode.PositionMeters, false);
    const double FlyToLeaderX = LeaderNode.PositionMeters.X - FlyNode.PositionMeters.X;
    const double FlyToLeaderY = LeaderNode.PositionMeters.Y - FlyNode.PositionMeters.Y;
    const double FlyToLeaderDistance = std::max(std::hypot(FlyToLeaderX, FlyToLeaderY), 1e-6);
    const double SegmentLength = std::max(0.16, Line.LineLengthMeters / static_cast<double>(LastIndex));
    const double Tautness = Clamp((FlyToLeaderDistance - SegmentLength * 0.92) / (SegmentLength * 0.55), 0.0, 1.1);
    const double FlyStripWeight = Line.StripPulse * 2.8;
    const double TipDistance = std::max(1.25, Distance(Tip, FlyNode.PositionMeters));
    const Vec2 NextFlyVelocity {
        Mix(Line.FlyVelocityMetersPerSecond.X, FlyFlow.VelocityMetersPerSecond.X, 0.38) +
            (FlyToLeaderX / FlyToLeaderDistance) * Tautness * 1.8 +
            (Tip.X - FlyNode.PositionMeters.X) / TipDistance * FlyStripWeight,
        Mix(Line.FlyVelocityMetersPerSecond.Y, FlyFlow.VelocityMetersPerSecond.Y, 0.38) +
            (FlyToLeaderY / FlyToLeaderDistance) * Tautness * 1.8 +
            (Tip.Y - FlyNode.PositionMeters.Y) / TipDistance * FlyStripWeight
    };
    FlyNode.VelocityMetersPerSecond = NextFlyVelocity;
    FlyNode.PositionMeters.X += NextFlyVelocity.X * DtSeconds;
    FlyNode.PositionMeters.Y += NextFlyVelocity.Y * DtSeconds;

    for (int Iteration = 0; Iteration < 5; ++Iteration)
    {
        Nodes[0].PositionMeters = Tip;
        for (std::size_t Index = 1; Index < Nodes.size(); ++Index)
        {
            Vec2& Prev = Nodes[Index - 1].PositionMeters;
            Vec2& Curr = Nodes[Index].PositionMeters;
            const double Dx = Curr.X - Prev.X;
            const double Dy = Curr.Y - Prev.Y;
            const double Dist = std::max(std::hypot(Dx, Dy), 1e-6);
            const double Correction = (Dist - SegmentLength) / Dist;

            if (std::abs(Correction) < 1e-4)
            {
                continue;
            }

            if (Index == 1)
            {
                Curr.X -= Dx * Correction;
                Curr.Y -= Dy * Correction;
                continue;
            }

            const double PrevShare = Index == LastIndex ? 0.38 : 0.5;
            const double CurrShare = Index == LastIndex ? 0.62 : 0.5;
            Prev.X += Dx * Correction * PrevShare;
            Prev.Y += Dy * Correction * PrevShare;
            Curr.X -= Dx * Correction * CurrShare;
            Curr.Y -= Dy * Correction * CurrShare;
        }

        EnforceBoulderDeflection(Nodes, River);
    }

    const Vec2 ActualFlyVelocity {
        (FlyNode.PositionMeters.X - PreviousPositions[LastIndex].X) / std::max(DtSeconds, 1e-4),
        (FlyNode.PositionMeters.Y - PreviousPositions[LastIndex].Y) / std::max(DtSeconds, 1e-4)
    };
    const FlowSample WaterAtFly = SampleFlowInternal(River, FlyNode.PositionMeters, false);
    const double RawDrag = std::hypot(
        ActualFlyVelocity.X - WaterAtFly.VelocityMetersPerSecond.X,
        ActualFlyVelocity.Y - WaterAtFly.VelocityMetersPerSecond.Y);
    const double DragMagnitude = Mix(Line.DragMagnitude, RawDrag, 0.32);
    const double DragFreeTime = DragMagnitude <= Fly.DragTolerance ? Line.DragFreeTimeSeconds + DtSeconds : std::max(0.0, Line.DragFreeTimeSeconds - DtSeconds * 0.85);

    const std::size_t IndicatorIndex = std::max<std::size_t>(1, Nodes.size() - 3);
    const bool bHasIndicator = Fly.Category == FlyCategory::Nymph;
    Vec2 IndicatorPosition = Line.IndicatorPositionMeters;
    if (bHasIndicator)
    {
        IndicatorPosition = Vec2 {
            Nodes[IndicatorIndex].PositionMeters.X * 0.72 + Nodes[IndicatorIndex - 1].PositionMeters.X * 0.28,
            Nodes[IndicatorIndex].PositionMeters.Y * 0.72 + Nodes[IndicatorIndex - 1].PositionMeters.Y * 0.28
        };
    }

    for (std::size_t Index = 1; Index < Nodes.size(); ++Index)
    {
        Nodes[Index].VelocityMetersPerSecond = Vec2 {
            (Nodes[Index].PositionMeters.X - PreviousPositions[Index].X) / std::max(DtSeconds, 1e-4),
            (Nodes[Index].PositionMeters.Y - PreviousPositions[Index].Y) / std::max(DtSeconds, 1e-4)
        };
    }

    LineState NextLine = Line;
    NextLine.Nodes = Nodes;
    NextLine.FlyPositionMeters = FlyNode.PositionMeters;
    NextLine.FlyVelocityMetersPerSecond = ActualFlyVelocity;
    NextLine.IndicatorPositionMeters = IndicatorPosition;
    NextLine.bHasIndicator = bHasIndicator;
    NextLine.DragMagnitude = DragMagnitude;
    NextLine.DragFreeTimeSeconds = DragFreeTime;
    NextLine.MendCooldownSeconds = std::max(0.0, Line.MendCooldownSeconds - DtSeconds);
    NextLine.LastMendWindowSeconds = std::max(0.0, Line.LastMendWindowSeconds - DtSeconds);
    NextLine.StripPulse = std::max(0.0, Line.StripPulse - DtSeconds * 2.2);
    NextLine.DriftTimeSeconds = Line.DriftTimeSeconds + DtSeconds;
    return NextLine;
}

LineMutationResult ApplyMend(const LineState& Line, const MendDirection Direction)
{
    if (!Line.bInWater || Line.MendCooldownSeconds > 0.0 || Line.Nodes.size() < 4)
    {
        return LineMutationResult { Line, false };
    }

    const double ShiftSign = Direction == MendDirection::Upstream ? -1.0 : 1.0;
    LineState Result = Line;
    Result.Nodes.clear();
    Result.Nodes.reserve(Line.Nodes.size());

    for (std::size_t Index = 0; Index < Line.Nodes.size(); ++Index)
    {
        const LineNode& Node = Line.Nodes[Index];
        if (Index < 3 || Index > Line.Nodes.size() - 3)
        {
            Result.Nodes.push_back(Node);
            continue;
        }

        const double T = static_cast<double>(Index - 3) / static_cast<double>(std::max<std::size_t>(1, Line.Nodes.size() - 6));
        const double Bell = std::sin(M_PI * T);
        const double ShiftX = ShiftSign * Mix(1.8, 2.6, Bell) * Bell;
        const double ShiftY = -0.18 * Bell;
        Result.Nodes.push_back(LineNode {
            Vec2 {
                Clamp(Node.PositionMeters.X + ShiftX, 0.2, kRiverLengthMeters - 0.2),
                Clamp(Node.PositionMeters.Y + ShiftY, 0.9, kRiverWidthMeters - 0.4)
            },
            Vec2 {
                Node.VelocityMetersPerSecond.X + ShiftSign * 0.55 * Bell,
                Node.VelocityMetersPerSecond.Y - 0.12 * Bell
            }
        });
    }

    Result.MendCooldownSeconds = kMendCooldownSeconds;
    Result.LastMendDirection = Direction == MendDirection::Upstream ? -1 : 1;
    Result.LastMendWindowSeconds = 0.55;
    Result.DragMagnitude = Line.DragMagnitude * 0.32;
    Result.DragFreeTimeSeconds = std::max(Line.DragFreeTimeSeconds, 0.12);
    return LineMutationResult { Result, true };
}

LineMutationResult ApplyStrip(const LineState& Line, const Vec2& AnglerPositionMeters)
{
    if (!Line.bInWater || Line.Nodes.size() < 2)
    {
        return LineMutationResult { Line, false };
    }

    const Vec2 Tip = RodTipPosition(AnglerPositionMeters);
    const double PullDistance = 0.85;
    const double NextLength = std::max(1.5, Line.LineLengthMeters - PullDistance);
    const double Dx = Tip.X - Line.FlyPositionMeters.X;
    const double Dy = Tip.Y - Line.FlyPositionMeters.Y;
    const double Dist = std::hypot(Dx, Dy);
    if (Dist < 1.2)
    {
        return LineMutationResult { Line, false };
    }

    const double Step = std::min(PullDistance, Dist - 1.0);
    const double UnitX = Dx / Dist;
    const double UnitY = Dy / Dist;

    LineState Result = Line;
    Result.Nodes.clear();
    Result.Nodes.reserve(Line.Nodes.size());
    for (std::size_t Index = 0; Index < Line.Nodes.size(); ++Index)
    {
        const double Weight = std::pow(static_cast<double>(Index) / static_cast<double>(Line.Nodes.size() - 1), 1.65);
        Result.Nodes.push_back(LineNode {
            Vec2 {
                Line.Nodes[Index].PositionMeters.X + UnitX * Step * Weight,
                Line.Nodes[Index].PositionMeters.Y + UnitY * Step * Weight
            },
            Vec2 {
                Line.Nodes[Index].VelocityMetersPerSecond.X * 0.35 + UnitX * 3.2 * Weight,
                Line.Nodes[Index].VelocityMetersPerSecond.Y * 0.35 + UnitY * 3.2 * Weight
            }
        });
    }

    Result.FlyPositionMeters = Result.Nodes.back().PositionMeters;
    Result.FlyVelocityMetersPerSecond = Vec2 { UnitX * 3.2, UnitY * 3.2 };
    Result.LineLengthMeters = NextLength;
    Result.StripPulse = 1.0;
    return LineMutationResult { Result, true };
}

StrikeEvaluation EvaluateStrikeOpportunity(
    const TroutState& Trout,
    const LineState& Line,
    const FlyPattern& Fly,
    const TroutSpeciesProfile& Profile,
    const HatchPhase Hatch,
    const RiverMap& River)
{
    StrikeEvaluation Result {};
    Result.Cue = CueForFly(Fly);
    Result.StrikeWindowSeconds = Profile.StrikeWindowSeconds;
    Result.Prompt = "SET HOOK! [SPACE / CLICK]";

    if (!Line.bInWater)
    {
        return Result;
    }

    const double FlyDistance = Distance(Trout.PositionMeters, Line.FlyPositionMeters);
    const bool bStreamerMoving = Line.StripPulse > 0.15 || std::hypot(Line.FlyVelocityMetersPerSecond.X, Line.FlyVelocityMetersPerSecond.Y) > 0.78;
    const double LaneRadius = Fly.Category == FlyCategory::Streamer && bStreamerMoving ? 3.2 : 2.4;
    if (FlyDistance > LaneRadius)
    {
        return Result;
    }

    const RiverZone TroutZone = SampleFlowInternal(River, Trout.PositionMeters, false).Zone;
    const double CategoryScore = ContainsCategory(Profile.PreferredCategories, Fly.Category) ? 1.0 : 0.6;
    const double HatchScore = HatchWeightForPhase(Fly.HatchWeights, Hatch);
    const double ZoneScore = ContainsZone(Fly.PreferredZones, TroutZone) ? 1.0 : 0.72;
    const double SpeciesZoneScore = ContainsZone(Profile.PreferredZones, TroutZone) ? 1.0 : 0.82;
    const double PresentationScore = Clamp(0.3 + Line.PresentationScore * 0.7, 0.25, 1.0);
    const double DragThreshold = Fly.DragTolerance * (1.2 - Trout.DragSensitivity * 0.4);
    const double DragOver = std::max(0.0, Line.DragMagnitude - DragThreshold);

    double DragPenalty = 1.0;
    if (DragOver > 0.0)
    {
        const double OverRatio = DragOver / std::max(0.02, DragThreshold);
        if (Trout.Species == TroutSpecies::Brown || Trout.Species == TroutSpecies::Rainbow)
        {
            DragPenalty = Clamp(1.0 - OverRatio * 2.8, 0.02, 1.0);
        }
        else
        {
            DragPenalty = Clamp(1.0 - OverRatio * 1.5, 0.18, 1.0);
        }
    }

    if ((Trout.Species == TroutSpecies::Brown || Trout.Species == TroutSpecies::Rainbow) && DragPenalty < 0.35)
    {
        return Result;
    }

    const double StreamerMotion = Fly.Category == FlyCategory::Streamer ? (bStreamerMoving ? 1.0 : 0.18) : 1.0;
    double Quality =
        CategoryScore * 0.25 +
        HatchScore * 0.26 +
        ZoneScore * 0.18 +
        SpeciesZoneScore * 0.12 +
        PresentationScore * 0.09 +
        DragPenalty * 0.10;
    Quality *= StreamerMotion;

    if (Line.DragMagnitude <= DragThreshold * 0.85 && Line.PresentationScore >= 0.78)
    {
        Quality += 0.20;
    }
    if (Line.PresentationScore < 0.5)
    {
        Quality *= Clamp(0.35 + Line.PresentationScore * 0.9, 0.2, 0.8);
    }

    Quality = Clamp(Quality, 0.0, 1.2);
    Result.QualityScore = Quality;
    Result.bShouldStrike = Quality >= 0.72;
    return Result;
}

FightState StartFight(
    const TroutState& Trout,
    const TroutSpeciesProfile& Profile,
    const Vec2& FlyPositionMeters,
    const std::string& FlyId,
    const Vec2& AnglerPositionMeters,
    const std::uint32_t RandomSeed)
{
    FightState Fight {};
    Fight.TroutId = Trout.Id;
    Fight.Species = Trout.Species;
    Fight.LengthInches = Trout.LengthInches;
    Fight.PocketName = Trout.PocketName;
    Fight.FlyId = FlyId;
    Fight.FishPositionMeters = FlyPositionMeters;
    Fight.FishVelocityMetersPerSecond = Vec2 { -Profile.RunSpeedMetersPerSecond * 0.52, Profile.RunSpeedMetersPerSecond * 0.18 };
    Fight.Phase = FightStatePhase::Running;
    Fight.RandomState = RandomSeed == 0U ? 1U : RandomSeed;
    Fight.PhaseDurationSeconds = NextPhaseDuration(Fight.Phase, Fight.RandomState);
    Fight.PhaseTimeRemainingSeconds = Fight.PhaseDurationSeconds;
    Fight.Tension = 0.34;
    Fight.LineOutMeters = Clamp(Distance(FlyPositionMeters, AnglerPositionMeters) + 1.4, 4.5, 18.5);
    Fight.MaxStamina = Trout.LengthInches * 1.65 * Profile.StaminaFactor + 26.0;
    Fight.Stamina = Fight.MaxStamina;
    return Fight;
}

FightStepResult StepFight(
    const FightState& Fight,
    const bool bAnglerHolding,
    const int SteerDirection,
    const Vec2& AnglerPositionMeters,
    const RiverMap& River,
    const double DtSeconds,
    const std::uint32_t RandomSeed)
{
    FightStepResult Result {};
    Result.Fight = Fight;
    Result.Fight.bAnglerHolding = bAnglerHolding;
    Result.Fight.SteerDirection = SteerDirection > 0 ? 1 : (SteerDirection < 0 ? -1 : 0);
    Result.Fight.ElapsedSeconds += DtSeconds;
    Result.Fight.bShouldLeap = false;
    Result.Fight.LeapIntensity = 0.0;
    Result.Fight.RandomState = Result.Fight.RandomState == 0U ? (RandomSeed == 0U ? 1U : RandomSeed) : Result.Fight.RandomState;

    if (Fight.Phase == FightStatePhase::Netted || Fight.Phase == FightStatePhase::BrokeOff || Fight.Phase == FightStatePhase::SpitHook)
    {
        Result.Prompt = PromptForPhase(Fight.Phase);
        return Result;
    }

    const TroutSpeciesProfile& Profile = GetDefaultSpeciesProfile(Fight.Species);
    const FlowSample Flow = SampleFlowInternal(River, Fight.FishPositionMeters, false);
    double Tension = Fight.Tension;
    double StaminaDrain = 0.0;
    double LineDelta = 0.0;

    Result.Fight.PhaseTimeRemainingSeconds = std::max(0.0, Fight.PhaseTimeRemainingSeconds - DtSeconds);

    if (Fight.Phase == FightStatePhase::Running)
    {
        const double Surge = Profile.RunSpeedMetersPerSecond * (0.78 + Random01(Result.Fight.RandomState) * 0.42);
        const double Lateral = (Random01(Result.Fight.RandomState) - 0.5) * Profile.RunSpeedMetersPerSecond * 0.65;
        Result.Fight.FishVelocityMetersPerSecond.X = Mix(Fight.FishVelocityMetersPerSecond.X, -Surge * 0.58 + Flow.VelocityMetersPerSecond.X * 0.35, DtSeconds * 2.6);
        Result.Fight.FishVelocityMetersPerSecond.Y = Mix(Fight.FishVelocityMetersPerSecond.Y, Lateral + Flow.VelocityMetersPerSecond.Y * 0.45, DtSeconds * 2.0);
        LineDelta += DtSeconds * (0.35 + Surge * 0.28) * (bAnglerHolding ? 0.55 : 1.0);
        Tension += bAnglerHolding ? DtSeconds * (0.12 + Surge * 0.035) : -DtSeconds * 0.16;
        if (bAnglerHolding)
        {
            StaminaDrain += DtSeconds * (0.75 + Surge * 0.22);
        }

        if (Random01(Result.Fight.RandomState) < Profile.JumpChance * 0.08)
        {
            Result.Fight.bShouldLeap = true;
            Result.Fight.LeapIntensity = 0.45 + Random01(Result.Fight.RandomState) * 0.35;
        }
    }
    else if (Fight.Phase == FightStatePhase::Headshaking)
    {
        const double Oscillation = std::sin(Fight.ElapsedSeconds * 11.5) * 0.10;
        Result.Fight.FishVelocityMetersPerSecond.X = Mix(Fight.FishVelocityMetersPerSecond.X, Flow.VelocityMetersPerSecond.X * 0.4, DtSeconds * 1.8);
        Result.Fight.FishVelocityMetersPerSecond.Y = std::sin(Fight.ElapsedSeconds * 8.0) * 0.95;
        Tension += Oscillation + (bAnglerHolding ? DtSeconds * 0.075 : -DtSeconds * 0.08);
        if (bAnglerHolding)
        {
            StaminaDrain += DtSeconds * 1.05;
        }

        if (Random01(Result.Fight.RandomState) < Profile.JumpChance * 0.05)
        {
            Result.Fight.bShouldLeap = true;
            Result.Fight.LeapIntensity = 0.35 + Random01(Result.Fight.RandomState) * 0.25;
        }
    }
    else if (Fight.Phase == FightStatePhase::Tiring)
    {
        Result.Fight.FishVelocityMetersPerSecond.X = Mix(Fight.FishVelocityMetersPerSecond.X, Flow.VelocityMetersPerSecond.X * 0.22, DtSeconds * 1.4);
        Result.Fight.FishVelocityMetersPerSecond.Y = Mix(Fight.FishVelocityMetersPerSecond.Y, Flow.VelocityMetersPerSecond.Y * 0.22, DtSeconds * 1.4);
        Tension += bAnglerHolding ? DtSeconds * 0.05 : -DtSeconds * 0.09;
        if (bAnglerHolding)
        {
            LineDelta -= DtSeconds * 1.45;
            StaminaDrain += DtSeconds * 1.75;
        }
    }

    if (bAnglerHolding && Result.Fight.SteerDirection != 0 && ((Result.Fight.SteerDirection > 0 && Result.Fight.FishVelocityMetersPerSecond.Y < 0.0) || (Result.Fight.SteerDirection < 0 && Result.Fight.FishVelocityMetersPerSecond.Y > 0.0)))
    {
        StaminaDrain += DtSeconds * 1.2;
        Tension += DtSeconds * 0.045;
    }

    if (!bAnglerHolding)
    {
        Tension -= DtSeconds * 0.06;
    }
    else
    {
        Tension += DtSeconds * 0.025;
    }

    Result.Fight.FishPositionMeters.X = Clamp(Fight.FishPositionMeters.X + Result.Fight.FishVelocityMetersPerSecond.X * DtSeconds, 0.2, River.LengthMeters - 0.2);
    Result.Fight.FishPositionMeters.Y = Clamp(Fight.FishPositionMeters.Y + Result.Fight.FishVelocityMetersPerSecond.Y * DtSeconds, 0.6, River.WidthMeters - 0.6);

    const double FishDistance = Distance(Result.Fight.FishPositionMeters, AnglerPositionMeters);
    const double DesiredLine = FishDistance + (Fight.Phase == FightStatePhase::Running ? 1.25 : 0.6);
    Result.Fight.LineOutMeters = Clamp(Fight.LineOutMeters + LineDelta, 2.5, 27.0);
    Result.Fight.LineOutMeters = Clamp(Result.Fight.LineOutMeters * 0.70 + DesiredLine * 0.30, 2.5, 27.0);

    const double Stretch = Clamp((Result.Fight.LineOutMeters - FishDistance) / std::max(1.0, Result.Fight.LineOutMeters), -0.5, 1.0);
    Tension += Stretch * 0.16;
    Result.Fight.Tension = Clamp(Tension, 0.0, 1.25);
    Result.Fight.Stamina = std::max(0.0, Fight.Stamina - StaminaDrain);

    Result.Fight.OverTensionTimeSeconds = Result.Fight.Tension > 1.08 ? Fight.OverTensionTimeSeconds + DtSeconds : std::max(0.0, Fight.OverTensionTimeSeconds - DtSeconds * 0.75);
    if (Fight.Phase == FightStatePhase::Headshaking)
    {
        Result.Fight.SlackTimeSeconds = Result.Fight.Tension < 0.10 ? Fight.SlackTimeSeconds + DtSeconds : std::max(0.0, Fight.SlackTimeSeconds - DtSeconds * 0.65);
    }
    else
    {
        Result.Fight.SlackTimeSeconds = std::max(0.0, Fight.SlackTimeSeconds - DtSeconds * 0.85);
    }

    if (Result.Fight.OverTensionTimeSeconds >= 0.9)
    {
        Result.Fight.Phase = FightStatePhase::BrokeOff;
        Result.Fight.PhaseTimeRemainingSeconds = 0.0;
        Result.Fight.PhaseDurationSeconds = 0.0;
        Result.Prompt = PromptForPhase(Result.Fight.Phase);
        return Result;
    }

    if (Result.Fight.SlackTimeSeconds >= 1.0)
    {
        Result.Fight.Phase = FightStatePhase::SpitHook;
        Result.Fight.PhaseTimeRemainingSeconds = 0.0;
        Result.Fight.PhaseDurationSeconds = 0.0;
        Result.Prompt = PromptForPhase(Result.Fight.Phase);
        return Result;
    }

    if ((Result.Fight.Stamina <= 0.0 && Result.Fight.LineOutMeters <= 4.8) || (Result.Fight.Stamina <= Result.Fight.MaxStamina * 0.08 && FishDistance <= 5.0 && Result.Fight.LineOutMeters <= 6.0))
    {
        Result.Fight.Phase = FightStatePhase::Netted;
        Result.Fight.PhaseTimeRemainingSeconds = 0.0;
        Result.Fight.PhaseDurationSeconds = 0.0;
        Result.Fight.Tension = Clamp(Result.Fight.Tension, 0.22, 0.58);
        Result.Prompt = PromptForPhase(Result.Fight.Phase);
        return Result;
    }

    if (Result.Fight.PhaseTimeRemainingSeconds <= 0.0)
    {
        Result.Fight.Phase = ChooseNextPhase(Result.Fight, Profile, Result.Fight.RandomState);
        Result.Fight.PhaseDurationSeconds = NextPhaseDuration(Result.Fight.Phase, Result.Fight.RandomState);
        Result.Fight.PhaseTimeRemainingSeconds = Result.Fight.PhaseDurationSeconds;
    }

    Result.Prompt = PromptForPhase(Result.Fight.Phase);
    return Result;
}
} // namespace PocketWaterSim
