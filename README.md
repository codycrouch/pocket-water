# Pocket Water

A photorealistic first-person fly-fishing simulation set in Cheesman Canyon on Colorado's South Platte River. Built for Unreal Engine 5 (5.4 / 5.5 / 5.6) on macOS.

## Quickstart (macOS)

```bash
git clone https://github.com/codycrouch/pocket-water.git
cd pocket-water
./open-in-ue5.sh
```

The launcher finds your UE5 install, patches `PocketWater.uproject` to match, compiles the C++ module, runs the procedural build pipeline (materials, audio, DataTables, level), and opens the editor. Press **Option+P** to play.

Override the engine path with `UE5_ROOT=/path/to/UE_5.5 ./open-in-ue5.sh`.

## Controls

| Action | Key |
|---|---|
| Walk / Wade | WASD (camera-relative) |
| Look | Mouse |
| Sprint | Shift |
| Cast (hold to load, release to shoot) | Left Click |
| Hook Set | Space / Left Click during strike window |
| Mend Upstream | Q |
| Mend Downstream | E |
| Strip Retrieve | R |
| Open Fly Box | F |
| Open Catch Log | C |
| Select Fly 1-6 | 1-6 |

During a fight: **release** when the fish runs, **tap** during headshakes, **hold click/space** to reel when it tires. Use A/D to side-pressure against the fish's lateral direction for faster stamina drain.

## Project Layout

```
PocketWater/
├── open-in-ue5.sh               # One-command build & launch (macOS)
├── PocketWater.uproject          # UE5 project descriptor
├── Config/
│   ├── DefaultEngine.ini         # Lumen, Nanite, Metal, map paths
│   ├── DefaultGame.ini           # Project metadata, GameMode
│   └── DefaultInput.ini          # Enhanced Input axis/action mappings
├── Content/
│   ├── Audio/Generated/          # 8 procedural WAV soundscapes
│   ├── Data/                     # JSON DataTables (fly patterns, trout, boulders)
│   └── Python/
│       ├── build_all.py          # Master pipeline orchestrator
│       ├── ue5_compat.py         # 5.4/5.5/5.6 API compatibility shim
│       ├── audio/                # Procedural audio generator
│       ├── data/                 # DataTable JSON importer
│       ├── level/                # CheesmanCanyon level builder
│       └── materials/            # PBR material & MPC creator
├── Source/PocketWater/
│   ├── Public/
│   │   ├── PocketWaterTypes.h    # UE-reflected structs, enums, DataTable rows
│   │   ├── PocketWaterSimCore.h  # Pure C++ simulation (zero UE dependencies)
│   │   ├── AnglerCharacter.h     # First-person angler (ACharacter)
│   │   ├── FlyLineActor.h       # Spline-based fly line with physics
│   │   ├── TroutActor.h         # Trout AI actor
│   │   ├── RiverHydrodynamicsSubsystem.h  # World subsystem for flow field
│   │   ├── PocketWaterGameMode.h
│   │   ├── PocketWaterPlayerController.h
│   │   └── PocketWaterHUD.h     # Orvis-palette canvas HUD
│   ├── Private/                  # Implementation files
│   └── PocketWater.Build.cs      # Module dependencies
├── Tests/
│   └── test_sim_core.cpp         # Pure C++ unit tests (g++/clang++ runnable)
└── .gitignore
```

## Simulation Core

`PocketWaterSimCore.h/.cpp` runs the entire fishing simulation with zero Unreal Engine headers. It compiles standalone with any C++20 compiler and powers:

- **Hydrodynamic flow field** with boulder wake cushions, V-seams, foam lanes, depth gradients
- **Cast mechanics** with load-timing sweet spot, presentation scoring, scatter
- **Line drift physics** with 16-node Verlet integration, boulder deflection, drag accumulation
- **Strike evaluation** factoring hatch phase, fly category, zone preference, drag penalty, presentation
- **Fight state machine** with Running / Headshaking / Tiring / Netted / BrokeOff / SpitHook phases, 5X tippet tension, side-pressure stamina drain

## DataTables

Three JSON DataTables in `Content/Data/` feed the simulation and the editor pipeline:

| File | C++ Row Struct | Records |
|---|---|---|
| `DT_FlyPatterns.json` | `FFlyPatternRow` | 6 flies (Adams, Caddis, BWO, PT Nymph, Zebra Midge, Woolly Bugger) |
| `DT_TroutSpecies.json` | `FTroutSpeciesRow` | 3 species (Rainbow, Brown, Brook) |
| `DT_CheesmanBoulders.json` | `FCheesmanBoulderRow` | 5 boulders defining pocket water structure |

Every JSON field maps 1:1 to the `UPROPERTY` declarations in `PocketWaterTypes.h`.

## Upgrading Placeholders to Megascans

The pipeline ships procedural geometry. Swap any placeholder with a photoscanned asset:

1. **Import from Quixel Fab.** Open Quixel Bridge in UE5 (Window > Quixel Bridge). Search "granite boulder", "pine tree", or "river stones". Download and add to project.
2. **Swap the mesh.** Select the placeholder actor in CheesmanCanyon, change its Static Mesh to the Megascans import. Nanite and collision transfer automatically.
3. **Apply Pocket Water materials.** Assign `M_PikesPeakGranite` to slot 0 for the wetline effect. Enable Wind on foliage material instances for vertex animation.

Megascans assets arrive at real-world scale. Adjust actor scale to match boulder radii from `DT_CheesmanBoulders.json`.

## Troubleshooting

| Problem | Fix |
|---|---|
| `open-in-ue5.sh` can't find UE5 | Set `UE5_ROOT=/path/to/UE_5.5` before running |
| Compile fails | Python pipeline runs without C++ source. Materials and level still generate. |
| Water surface flat grey | Enable the Water plugin in Edit > Plugins, restart |
| No audio | Check Edit > Project Settings > Platforms > Audio for default device |
| Lumen reflections missing | Verify GPU supports hardware ray tracing, or switch to Software Lumen |
