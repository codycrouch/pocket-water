#include "../Source/PocketWater/Public/PocketWaterSimCore.h"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

namespace
{
using namespace PocketWaterSim;

void Expect(bool bCondition, const std::string& Message)
{
    if (!bCondition)
    {
        std::cerr << "FAIL: " << Message << '\n';
        std::exit(1);
    }
}

void ExpectNear(double Actual, double Expected, double Tolerance, const std::string& Message)
{
    if (std::fabs(Actual - Expected) > Tolerance)
    {
        std::cerr << "FAIL: " << Message << " expected " << Expected << " got " << Actual << '\n';
        std::exit(1);
    }
}

CastState BuildSweetSpotCast(const FlyPattern& Fly, LineState& OutLine)
{
    const Vec2 Angler { 2.0, 2.1 };
    CastState Cast = StartCast(Angler, Vec2 { 16.4, 11.8 });
    for (int32_t Step = 0; Step < 8; ++Step)
    {
        Cast = UpdateCastLoad(Cast, 0.075);
    }

    ExpectNear(Cast.Load, 0.815217, 0.03, "cast load reaches the sweet window");

    const ReleaseCastResult Release = ReleaseCast(Angler, Cast, Vec2 { 16.4, 11.8 }, Fly);
    OutLine = Release.Line;
    return Release.Cast;
}

void TestFlowField()
{
    const RiverMap River = CreateDefaultRiverMap();
    const FlowSample Seam = SampleFlow(River, Vec2 { 15.6, 15.7 });
    const FlowSample Wake = SampleFlow(River, Vec2 { 19.8, 13.8 });

    Expect(Seam.SpeedMetersPerSecond > 1.0, "main seam keeps fast water");
    Expect(Wake.Zone == RiverZone::BoulderPocket, "wake cushions classify as boulder pockets");
    Expect(Seam.VelocityMetersPerSecond.X > Wake.VelocityMetersPerSecond.X, "foam seam outruns the downstream wake");
    Expect(IsInFoamSeam(River, Vec2 { 16.1, 15.4 }, 0.9), "center seam point reads as foam");
    Expect(!IsInFoamSeam(River, Vec2 { 3.0, 2.0 }, 0.6), "near-bank shallows stay out of foam seams");
    Expect(GetNearestPocketName(River, Vec2 { 18.3, 13.9 }) == "Center Boulder Pocket", "pocket lookup resolves the center boulder");
}

void TestLineDriftAndMend()
{
    const RiverMap River = CreateDefaultRiverMap();
    const FlyPattern Fly = GetDefaultFlyPattern("pheasant-tail");

    LineState Line;
    CastState Cast = BuildSweetSpotCast(Fly, Line);

    for (int32_t Step = 0; Step < 16; ++Step)
    {
        const CastFlightResult Flight = StepCastFlight(Line, Cast, Vec2 { 2.0, 2.1 }, 0.05);
        Line = Flight.Line;
        Cast = Flight.Cast;
    }

    Expect(Line.bInWater, "cast flight lands the line on the water");

    for (int32_t Step = 0; Step < 180; ++Step)
    {
        Line = StepLineDrift(Line, River, Fly, Vec2 { 2.0, 2.1 }, 1.0 / 120.0);
    }

    Expect(Line.DragMagnitude > 0.02, "drift accumulates measurable drag");
    Expect(Line.bHasIndicator, "nymph drift produces an indicator position");

    const double DragBeforeMend = Line.DragMagnitude;
    const LineMutationResult Mend = ApplyMend(Line, MendDirection::Upstream);
    Expect(Mend.bApplied, "upstream mend applies when the line is floating");
    Expect(Mend.Line.DragMagnitude < DragBeforeMend * 0.5, "mend cuts drag sharply");
    Expect(Mend.Line.MendCooldownSeconds >= 0.64, "mend applies the tuned cooldown");

    const LineMutationResult Strip = ApplyStrip(Mend.Line, Vec2 { 2.0, 2.1 });
    Expect(Strip.bApplied, "retrieve strip applies when the fly has room");
    Expect(Strip.Line.LineLengthMeters < Mend.Line.LineLengthMeters, "strip shortens the line");
}

void TestStrikeWindow()
{
    const RiverMap River = CreateDefaultRiverMap();
    const FlyPattern Fly = GetDefaultFlyPattern("parachute-adams");
    const TroutSpeciesProfile Profile = GetDefaultSpeciesProfile(TroutSpecies::Rainbow);

    TroutState Trout {};
    Trout.Id = "test-rainbow";
    Trout.Species = TroutSpecies::Rainbow;
    Trout.LengthInches = 16.0;
    Trout.HomePositionMeters = Vec2 { 16.2, 12.0 };
    Trout.PositionMeters = Trout.HomePositionMeters;
    Trout.HoldingZone = RiverZone::MainSeam;
    Trout.PocketName = "Center V-Seam";
    Trout.DragSensitivity = 1.0;

    LineState Line = CreateIdleLine(Vec2 { 2.0, 2.1 });
    Line.bInWater = true;
    Line.FlyPositionMeters = Vec2 { 16.15, 11.95 };
    Line.FlyVelocityMetersPerSecond = Vec2 { 0.86, 0.02 };
    Line.DragMagnitude = 0.08;
    Line.PresentationScore = 0.94;
    Line.StripPulse = 0.0;

    const StrikeEvaluation Strike = EvaluateStrikeOpportunity(
        Trout,
        Line,
        Fly,
        Profile,
        HatchPhase::BWOCaddisHatch,
        River);

    Expect(Strike.bShouldStrike, "clean dry-fly drift triggers a rise");
    ExpectNear(Strike.StrikeWindowSeconds, 2.5, 0.001, "strike window stays at the requested 2.5 seconds");
    Expect(Strike.Cue == StrikeCueType::DryRise, "dry fly uses the dry-rise cue");

    Line.DragMagnitude = 0.68;
    const StrikeEvaluation Refusal = EvaluateStrikeOpportunity(
        Trout,
        Line,
        Fly,
        Profile,
        HatchPhase::BWOCaddisHatch,
        River);
    Expect(!Refusal.bShouldStrike, "heavy drag kills the eat");
}

void TestFightMath()
{
    const RiverMap River = CreateDefaultRiverMap();
    const TroutSpeciesProfile Profile = GetDefaultSpeciesProfile(TroutSpecies::Rainbow);
    TroutState Trout {};
    Trout.Id = "fight-rainbow";
    Trout.Species = TroutSpecies::Rainbow;
    Trout.LengthInches = 17.0;
    Trout.PocketName = "Center V-Seam";
    Trout.PositionMeters = Vec2 { 16.2, 12.0 };

    FightState Fight = StartFight(Trout, Profile, Vec2 { 16.2, 12.0 }, "parachute-adams", Vec2 { 2.0, 2.1 }, 42);
    Expect(Fight.Phase == FightStatePhase::Running, "fight starts with the fish running");
    Expect(Fight.PhaseDurationSeconds >= 3.0 && Fight.PhaseDurationSeconds <= 5.0, "run phase lasts three to five seconds");

    bool bSawHeadshake = false;
    bool bSawTiring = false;
    for (int32_t Step = 0; Step < 800; ++Step)
    {
        const FightStepResult StepResult = StepFight(Fight, false, 0, Vec2 { 2.0, 2.1 }, River, 0.05, 1337);
        Fight = StepResult.Fight;
        bSawHeadshake |= Fight.Phase == FightStatePhase::Headshaking;
        bSawTiring |= Fight.Phase == FightStatePhase::Tiring;
        if (bSawHeadshake && bSawTiring)
        {
            break;
        }
    }

    Expect(bSawHeadshake, "fight transitions into headshakes");
    Expect(bSawTiring, "fight transitions into a tiring phase");

    FightState BreakFight = Fight;
    BreakFight.Phase = FightStatePhase::Running;
    BreakFight.Tension = 1.14;
    BreakFight.OverTensionTimeSeconds = 0.88;
    const FightStepResult BreakResult = StepFight(BreakFight, true, 0, Vec2 { 2.0, 2.1 }, River, 0.05, 7);
    Expect(BreakResult.Fight.Phase == FightStatePhase::BrokeOff, "sustained over-tension breaks 5X tippet");

    FightState SlackFight = Fight;
    SlackFight.Phase = FightStatePhase::Headshaking;
    SlackFight.Tension = 0.03;
    SlackFight.SlackTimeSeconds = 0.96;
    const FightStepResult SlackResult = StepFight(SlackFight, false, 0, Vec2 { 2.0, 2.1 }, River, 0.05, 11);
    Expect(SlackResult.Fight.Phase == FightStatePhase::SpitHook, "slack during headshakes spits the hook");

    FightState LandingFight = Fight;
    LandingFight.Phase = FightStatePhase::Tiring;
    LandingFight.Stamina = 0.0;
    LandingFight.LineOutMeters = 4.4;
    LandingFight.FishPositionMeters = Vec2 { 5.6, 2.4 };
    const FightStepResult LandingResult = StepFight(LandingFight, true, 0, Vec2 { 2.0, 2.1 }, River, 0.05, 19);
    Expect(LandingResult.Fight.Phase == FightStatePhase::Netted, "spent fish close to hand lands cleanly");
}
} // namespace

int main()
{
    TestFlowField();
    TestLineDriftAndMend();
    TestStrikeWindow();
    TestFightMath();

    std::cout << "All PocketWater sim-core tests passed.\n";
    return 0;
}
