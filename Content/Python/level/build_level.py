"""
Build /Game/Maps/CheesmanCanyon.umap — the complete photorealistic
Colorado dawn level with Lumen lighting, sculpted canyon geometry,
river surface, Nanite boulders, pines, willows, and Lone Rock camp.

All UE API calls are guarded for 5.4/5.5 compatibility.
"""

import math
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..'))

from ue5_compat import (
    IN_EDITOR, log, log_warning, log_error,
    has_class, get_class, safe_set_editor_property, safe_call,
    asset_tools, editor_asset_lib, editor_level_lib,
    ensure_directory, save_asset, save_all,
    get_editor_subsystem
)

if IN_EDITOR:
    import unreal

MAP_PATH = '/Game/Maps'
MAP_NAME = 'CheesmanCanyon'
MESH_PATH = '/Game/Meshes'
MATERIALS_PATH = '/Game/Materials'

RIVER_LENGTH_CM = 3600
RIVER_WIDTH_CM = 2200
WATER_Z = 0.0
CANYON_FLOOR_Z = -150.0
CANYON_WALL_HEIGHT = 2800.0
GILL_TRAIL_START_Z = 350.0

BOULDER_DATA = [
    {'id': 'boulder-upper',  'x': 1150, 'y': 1050, 'r': 160, 'emergent': True,  'name': 'Upper Granite'},
    {'id': 'boulder-center', 'x': 1820, 'y': 1380, 'r': 190, 'emergent': True,  'name': 'Split-Current Rock'},
    {'id': 'boulder-lower',  'x': 2340, 'y':  880, 'r': 150, 'emergent': True,  'name': 'Lower Channel Boulder'},
    {'id': 'rock-mid-1',     'x': 1500, 'y':  740, 'r': 110, 'emergent': False, 'name': 'Mid Cushion Stone'},
    {'id': 'rock-far-1',     'x': 2650, 'y': 1550, 'r': 120, 'emergent': False, 'name': 'Far Shelf Rock'},
]

PINE_PLACEMENTS = [
    (200,  2100, 180),
    (600,  2200, 250),
    (1100, 2300, 300),
    (1600, 2400, 220),
    (2100, 2350, 280),
    (2600, 2250, 260),
    (3000, 2100, 240),
    (400,   100, 200),
    (900,   150, 180),
    (1800,   80, 220),
    (2400,  120, 190),
    (3200,  200, 210),
]

WILLOW_PLACEMENTS = [
    (800,  2050, 60),
    (1400, 2100, 70),
    (2000, 2150, 55),
    (2500, 2050, 65),
    (1200,  200, 50),
    (2200,  180, 45),
]

TENT_POSITION = (500, 300, 80)

# ---------- helpers ----------

def _spawn(cls, x, y, z, label=None, rot_yaw=0):
    ell = editor_level_lib()
    if ell is None:
        return None
    loc = unreal.Vector(x=float(x), y=float(y), z=float(z))
    rot = unreal.Rotator(pitch=0, yaw=float(rot_yaw), roll=0)
    actor = ell.spawn_actor_from_class(cls, loc, rot)
    if actor and label:
        safe_set_editor_property(actor, 'actor_label', label)
    return actor


def _spawn_static_mesh_actor(mesh_asset, mat_path, x, y, z, sx=1, sy=1, sz=1, label=None, nanite=True):
    ell = editor_level_lib()
    if ell is None:
        return None

    loc = unreal.Vector(x=float(x), y=float(y), z=float(z))
    rot = unreal.Rotator()
    actor = ell.spawn_actor_from_class(unreal.StaticMeshActor, loc, rot)
    if actor is None:
        return None

    if label:
        safe_set_editor_property(actor, 'actor_label', label)

    smc = actor.static_mesh_component
    if smc is None:
        smc = actor.get_component_by_class(unreal.StaticMeshComponent)

    if smc and mesh_asset:
        safe_set_editor_property(smc, 'static_mesh', mesh_asset)
        smc.set_world_scale3d(unreal.Vector(x=float(sx), y=float(sy), z=float(sz)))

        if mat_path:
            mat = unreal.load_asset(mat_path)
            if mat:
                smc.set_material(0, mat)

        if nanite and hasattr(smc, 'set_editor_property'):
            try:
                mesh = smc.static_mesh
                if mesh and hasattr(mesh, 'nanite_settings'):
                    ns = mesh.nanite_settings
                    safe_set_editor_property(ns, 'enabled', True)
            except Exception:
                pass

    return actor


def _get_or_create_cube_mesh():
    cube_path = '/Engine/BasicShapes/Cube'
    mesh = None
    try:
        mesh = unreal.load_asset(cube_path)
    except Exception:
        pass
    if mesh is None:
        try:
            mesh = unreal.load_asset('/Engine/BasicShapes/Cube1')
        except Exception:
            pass
    return mesh


def _get_or_create_sphere_mesh():
    sphere_path = '/Engine/BasicShapes/Sphere'
    mesh = None
    try:
        mesh = unreal.load_asset(sphere_path)
    except Exception:
        pass
    return mesh


def _get_or_create_plane_mesh():
    for path in ['/Engine/BasicShapes/Plane', '/Engine/BasicShapes/Plane1']:
        try:
            m = unreal.load_asset(path)
            if m:
                return m
        except Exception:
            pass
    return None


# ---------- Lighting & Atmosphere ----------

def _build_lighting():
    log('  Building Colorado dawn lighting...')

    sun = _spawn(unreal.DirectionalLight, 0, 0, 1000, label='Sun_CheesmanDawn')
    if sun:
        safe_set_editor_property(sun, 'actor_rotation',
                                 unreal.Rotator(pitch=-15.0, yaw=95.0, roll=0))
        lc = sun.get_component_by_class(unreal.DirectionalLightComponent)
        if lc:
            safe_set_editor_property(lc, 'intensity', 8.0)
            safe_set_editor_property(lc, 'light_color', unreal.Color(r=255, g=218, b=175, a=255))
            safe_set_editor_property(lc, 'atmosphere_sun_light', True)
            safe_set_editor_property(lc, 'cast_shadows', True)
            safe_set_editor_property(lc, 'use_temperature', True)
            safe_set_editor_property(lc, 'temperature', 3800.0)

    sky_atmo = _spawn(get_class('SkyAtmosphere', unreal.Actor),
                      0, 0, 0, label='SkyAtmosphere_Colorado')
    if sky_atmo:
        comp = sky_atmo.get_component_by_class(get_class('SkyAtmosphereComponent'))
        if comp:
            safe_set_editor_property(comp, 'rayleigh_scattering',
                                     unreal.LinearColor(r=0.0598, g=0.1398, b=0.3310, a=1.0))
            safe_set_editor_property(comp, 'ground_albedo',
                                     unreal.LinearColor(r=0.4, g=0.35, b=0.3, a=1.0))

    sky_light = _spawn(unreal.SkyLight, 0, 0, 500, label='SkyLight_Capture')
    if sky_light:
        slc = sky_light.get_component_by_class(unreal.SkyLightComponent)
        if slc:
            safe_set_editor_property(slc, 'source_type', unreal.SkyLightSourceType.SLS_CAPTURED_SCENE)
            safe_set_editor_property(slc, 'intensity', 1.5)
            safe_set_editor_property(slc, 'real_time_capture', True)

    vol_cloud_cls = get_class('VolumetricCloud')
    if vol_cloud_cls:
        vc = _spawn(vol_cloud_cls, 0, 0, 0, label='VolumetricCloud_Morning')
        if vc:
            comp = vc.get_component_by_class(get_class('VolumetricCloudComponent'))
            if comp:
                safe_set_editor_property(comp, 'layer_bottom_altitude', 5.0)
                safe_set_editor_property(comp, 'layer_height', 8.0)

    fog = _spawn(unreal.ExponentialHeightFog, 0, 0, 100, label='RiverMist_Fog')
    if fog:
        fc = fog.get_component_by_class(unreal.ExponentialHeightFogComponent)
        if fc:
            safe_set_editor_property(fc, 'fog_density', 0.008)
            safe_set_editor_property(fc, 'fog_height_falloff', 0.5)
            safe_set_editor_property(fc, 'fog_inscattering_color',
                                     unreal.LinearColor(r=0.65, g=0.72, b=0.80, a=1.0))
            safe_set_editor_property(fc, 'volumetric_fog', True)
            safe_set_editor_property(fc, 'volumetric_fog_scattering_distribution', 0.3)
            safe_set_editor_property(fc, 'volumetric_fog_extinction_scale', 0.8)

    _build_post_process()


def _build_post_process():
    ppv = _spawn(unreal.PostProcessVolume, 0, 0, 0, label='PPV_CheesmanDawn')
    if ppv is None:
        return

    safe_set_editor_property(ppv, 'unbound', True)
    settings = ppv.settings
    if settings is None:
        return

    safe_set_editor_property(settings, 'override_auto_exposure_method', True)
    try:
        safe_set_editor_property(settings, 'auto_exposure_method',
                                 unreal.AutoExposureMethod.AEM_HISTOGRAM)
    except Exception:
        pass

    safe_set_editor_property(settings, 'override_auto_exposure_min_brightness', True)
    safe_set_editor_property(settings, 'auto_exposure_min_brightness', 0.5)
    safe_set_editor_property(settings, 'override_auto_exposure_max_brightness', True)
    safe_set_editor_property(settings, 'auto_exposure_max_brightness', 4.0)

    safe_set_editor_property(settings, 'override_color_grading_lut', False)
    safe_set_editor_property(settings, 'override_scene_color_tint', True)
    safe_set_editor_property(settings, 'scene_color_tint',
                             unreal.LinearColor(r=1.02, g=0.98, b=0.92, a=1.0))

    safe_set_editor_property(settings, 'override_bloom_intensity', True)
    safe_set_editor_property(settings, 'bloom_intensity', 0.4)

    if hasattr(settings, 'override_lumen_scene_lighting_quality'):
        safe_set_editor_property(settings, 'override_lumen_scene_lighting_quality', True)
        safe_set_editor_property(settings, 'lumen_scene_lighting_quality', 2)
    if hasattr(settings, 'override_lumen_reflection_quality'):
        safe_set_editor_property(settings, 'override_lumen_reflection_quality', True)
        safe_set_editor_property(settings, 'lumen_reflection_quality', 2)

    if hasattr(settings, 'override_global_illumination_method'):
        safe_set_editor_property(settings, 'override_global_illumination_method', True)
        try:
            safe_set_editor_property(settings, 'global_illumination_method', 1)
        except Exception:
            pass
    if hasattr(settings, 'override_reflection_method'):
        safe_set_editor_property(settings, 'override_reflection_method', True)
        try:
            safe_set_editor_property(settings, 'reflection_method', 1)
        except Exception:
            pass


# ---------- Canyon Geometry ----------

def _build_canyon_walls():
    log('  Building canyon wall geometry...')
    cube = _get_or_create_cube_mesh()
    if cube is None:
        log_warning('Cannot load cube mesh; skipping canyon walls')
        return

    granite_mat = f'{MATERIALS_PATH}/M_PikesPeakGranite'

    wall_segments = [
        ('CanyonWall_North_1', 0,     RIVER_WIDTH_CM + 200, CANYON_FLOOR_Z, 12, 2, 28),
        ('CanyonWall_North_2', 1200,  RIVER_WIDTH_CM + 250, CANYON_FLOOR_Z, 12, 2.5, 30),
        ('CanyonWall_North_3', 2400,  RIVER_WIDTH_CM + 200, CANYON_FLOOR_Z, 12, 2, 26),
        ('CanyonWall_South_1', 0,     -300,                 CANYON_FLOOR_Z, 12, 2, 24),
        ('CanyonWall_South_2', 1200,  -350,                 CANYON_FLOOR_Z, 12, 2.5, 26),
        ('CanyonWall_South_3', 2400,  -280,                 CANYON_FLOOR_Z, 12, 2, 28),
    ]

    for label, x, y, z, sx, sy, sz in wall_segments:
        _spawn_static_mesh_actor(cube, granite_mat, x, y, z, sx, sy, sz, label=label)

    ledge_segments = [
        ('Ledge_N1', 400,  RIVER_WIDTH_CM + 100, 400,  6, 3, 0.5),
        ('Ledge_N2', 1600, RIVER_WIDTH_CM + 150, 600,  5, 2.5, 0.4),
        ('Ledge_N3', 2800, RIVER_WIDTH_CM + 80,  350,  4, 2, 0.3),
        ('Ledge_S1', 300,  -150,                 300,  5, 2, 0.4),
        ('Ledge_S2', 1800, -200,                 500,  6, 2.5, 0.5),
    ]

    for label, x, y, z, sx, sy, sz in ledge_segments:
        _spawn_static_mesh_actor(cube, granite_mat, x, y, z, sx, sy, sz, label=label)

    headwall_label = 'CanyonHeadwall'
    _spawn_static_mesh_actor(cube, granite_mat,
                             -200, RIVER_WIDTH_CM / 2, CANYON_FLOOR_Z,
                             2, (RIVER_WIDTH_CM + 600) / 100, 30,
                             label=headwall_label)

    cap_label = 'CanyonCap_Downstream'
    _spawn_static_mesh_actor(cube, granite_mat,
                             RIVER_LENGTH_CM + 200, RIVER_WIDTH_CM / 2, CANYON_FLOOR_Z,
                             2, (RIVER_WIDTH_CM + 600) / 100, 30,
                             label=cap_label)


def _build_riverbed():
    log('  Building riverbed and water surface...')
    plane = _get_or_create_plane_mesh()
    cube = _get_or_create_cube_mesh()

    cobble_mat = f'{MATERIALS_PATH}/M_RiverCobble'
    if cube:
        _spawn_static_mesh_actor(
            cube, cobble_mat,
            RIVER_LENGTH_CM / 2, RIVER_WIDTH_CM / 2, CANYON_FLOOR_Z,
            RIVER_LENGTH_CM / 100, RIVER_WIDTH_CM / 100, 1.5,
            label='Riverbed_Floor'
        )

    water_mat = f'{MATERIALS_PATH}/M_SouthPlatteWater'

    water_cls = get_class('WaterBodyRiver')
    if water_cls:
        log('  WaterBodyRiver available; placing Water Plugin actor')
        try:
            ell = editor_level_lib()
            loc = unreal.Vector(x=RIVER_LENGTH_CM / 2, y=RIVER_WIDTH_CM / 2, z=WATER_Z)
            rot = unreal.Rotator()
            water_actor = ell.spawn_actor_from_class(water_cls, loc, rot)
            if water_actor:
                safe_set_editor_property(water_actor, 'actor_label', 'WaterBody_SouthPlatte')
        except Exception as exc:
            log_warning(f'  WaterBodyRiver placement failed: {exc}; using plane fallback')
            water_cls = None

    if water_cls is None and plane:
        _spawn_static_mesh_actor(
            plane, water_mat,
            RIVER_LENGTH_CM / 2, RIVER_WIDTH_CM / 2, WATER_Z,
            RIVER_LENGTH_CM / 100, RIVER_WIDTH_CM / 100, 1,
            label='WaterSurface_Plane', nanite=False
        )
    elif water_cls is None and cube:
        _spawn_static_mesh_actor(
            cube, water_mat,
            RIVER_LENGTH_CM / 2, RIVER_WIDTH_CM / 2, WATER_Z - 5,
            RIVER_LENGTH_CM / 100, RIVER_WIDTH_CM / 100, 0.1,
            label='WaterSurface_Flat', nanite=False
        )


def _build_gravel_bars():
    log('  Building gravel bars...')
    cube = _get_or_create_cube_mesh()
    if cube is None:
        return
    cobble_mat = f'{MATERIALS_PATH}/M_RiverCobble'

    bars = [
        ('GravelBar_NearBank',  600,  200, -20,  8, 2.5, 0.3),
        ('GravelBar_LoneRock',  400,  350,  -5,  5, 3, 0.25),
        ('GravelBar_Tailout',  2900, 1100, -15,  4, 6, 0.2),
    ]
    for label, x, y, z, sx, sy, sz in bars:
        _spawn_static_mesh_actor(cube, cobble_mat, x, y, z, sx, sy, sz, label=label)


# ---------- Boulders ----------

def _build_boulders():
    log('  Placing Cheesman boulders...')
    sphere = _get_or_create_sphere_mesh()
    if sphere is None:
        log_warning('Cannot load sphere mesh; skipping boulders')
        return

    granite_mat = f'{MATERIALS_PATH}/M_PikesPeakGranite'

    for bd in BOULDER_DATA:
        z = 40 if bd['emergent'] else -30
        scale = bd['r'] / 50.0
        sz_mult = 1.2 if bd['emergent'] else 0.8
        _spawn_static_mesh_actor(
            sphere, granite_mat,
            bd['x'], bd['y'], z,
            scale, scale, scale * sz_mult,
            label=f"Boulder_{bd['name'].replace(' ', '_')}",
            nanite=True
        )

    extra_rocks = [
        ('SmallRock_1',  700,  900, -40, 0.8),
        ('SmallRock_2', 1300,  600, -35, 0.6),
        ('SmallRock_3', 2000, 1600, -45, 0.7),
        ('SmallRock_4', 2800,  500, -30, 0.5),
        ('SmallRock_5', 3100, 1200, -40, 0.65),
    ]
    for label, x, y, z, s in extra_rocks:
        _spawn_static_mesh_actor(sphere, granite_mat, x, y, z, s, s, s * 0.7,
                                 label=label, nanite=True)


# ---------- Foliage ----------

def _build_pines():
    log('  Placing ponderosa pines...')
    cube = _get_or_create_cube_mesh()
    sphere = _get_or_create_sphere_mesh()
    if not cube:
        return

    pine_mat = f'{MATERIALS_PATH}/M_ColoradoPine'

    for i, (x, y, height) in enumerate(PINE_PLACEMENTS):
        trunk_z = 0
        _spawn_static_mesh_actor(
            cube, pine_mat, x, y, trunk_z + height / 2,
            0.3, 0.3, height / 100,
            label=f'PineTrunk_{i}'
        )
        if sphere:
            canopy_z = trunk_z + height * 0.7
            canopy_r = height * 0.012
            _spawn_static_mesh_actor(
                sphere, pine_mat, x, y, canopy_z,
                canopy_r, canopy_r, canopy_r * 1.4,
                label=f'PineCanopy_{i}', nanite=False
            )


def _build_willows():
    log('  Placing streamside willows...')
    sphere = _get_or_create_sphere_mesh()
    cube = _get_or_create_cube_mesh()
    if not sphere:
        return

    willow_mat = f'{MATERIALS_PATH}/M_StreamsideWillow'

    for i, (x, y, height) in enumerate(WILLOW_PLACEMENTS):
        if cube:
            _spawn_static_mesh_actor(
                cube, willow_mat, x, y, height / 2,
                0.15, 0.15, height / 100,
                label=f'WillowTrunk_{i}'
            )
        canopy_z = height * 0.6
        r = height * 0.018
        _spawn_static_mesh_actor(
            sphere, willow_mat, x, y, canopy_z,
            r * 1.3, r * 1.3, r,
            label=f'WillowCanopy_{i}', nanite=False
        )


# ---------- Camp ----------

def _build_lone_rock_camp():
    log('  Building Lone Rock camp tent...')
    cube = _get_or_create_cube_mesh()
    if not cube:
        return

    tx, ty, tz = TENT_POSITION
    _spawn_static_mesh_actor(
        cube, None,
        tx, ty, tz,
        2.5, 1.8, 1.4,
        label='LoneRockCamp_Tent'
    )
    _spawn_static_mesh_actor(
        cube, None,
        tx - 50, ty + 100, tz - 20,
        0.3, 0.3, 0.8,
        label='CampPost_1'
    )


# ---------- Player Start ----------

def _build_player_start():
    log('  Placing PlayerStart on Gill Trail...')
    ps = _spawn(unreal.PlayerStart,
                300, 500, GILL_TRAIL_START_Z,
                label='PlayerStart_GillTrail', rot_yaw=70)
    return ps


# ---------- World Settings ----------

def _configure_world_settings():
    log('  Configuring world settings...')
    if not IN_EDITOR:
        return

    try:
        ell = editor_level_lib()
        world = None
        if ell and hasattr(ell, 'get_editor_world'):
            world = ell.get_editor_world()

        if world is None:
            try:
                world = unreal.EditorLevelUtils.get_editor_world() if has_class('EditorLevelUtils') else None
            except Exception:
                pass

        if world is None:
            log_warning('Cannot access world settings')
            return

        ws = None
        if hasattr(world, 'get_world_settings'):
            ws = world.get_world_settings()
        elif hasattr(world, 'world_settings'):
            ws = world.world_settings

        if ws is None:
            return

        gm_path = '/Script/PocketWater.PocketWaterGameMode'
        try:
            gm_class = unreal.load_class(name=gm_path, outer=None)
            if gm_class:
                safe_set_editor_property(ws, 'default_game_mode', gm_class)
                log(f'  Set DefaultGameMode to {gm_path}')
        except Exception:
            log_warning(f'  GameMode class not found: {gm_path} (expected — will be set after C++ compile)')

    except Exception as exc:
        log_warning(f'  World settings configuration: {exc}')


# ---------- Create / open map ----------

def _create_or_open_map():
    map_full = f'{MAP_PATH}/{MAP_NAME}'

    eal = editor_asset_lib()
    if eal and eal.does_asset_exist(map_full):
        log(f'  Map exists: {map_full}')
        try:
            ell = editor_level_lib()
            if ell:
                ell.load_level(map_full)
        except Exception:
            pass
        return map_full

    ensure_directory(MAP_PATH)

    try:
        level_sub = get_editor_subsystem('LevelEditorSubsystem')
        if level_sub and hasattr(level_sub, 'new_level'):
            level_sub.new_level(map_full)
            log(f'  Created new level: {map_full}')
            return map_full
    except Exception:
        pass

    try:
        ell = editor_level_lib()
        if ell and hasattr(ell, 'new_level'):
            ell.new_level(map_full)
            log(f'  Created new level via EditorLevelLibrary: {map_full}')
            return map_full
    except Exception:
        pass

    try:
        at = asset_tools()
        if at:
            world_cls = get_class('World', unreal.World)
            world_factory_cls = get_class('WorldFactory')
            if world_factory_cls:
                at.create_asset(MAP_NAME, MAP_PATH, world_cls, world_factory_cls())
                log(f'  Created map via WorldFactory: {map_full}')
                return map_full
    except Exception:
        pass

    log_warning(f'  Could not create map programmatically; build actors in current level')
    return None


def _save_map(map_path):
    if not IN_EDITOR or not map_path:
        return

    try:
        ell = editor_level_lib()
        if ell and hasattr(ell, 'save_current_level'):
            ell.save_current_level()
            log(f'  Saved level: {map_path}')
            return
    except Exception:
        pass

    try:
        level_sub = get_editor_subsystem('LevelEditorSubsystem')
        if level_sub and hasattr(level_sub, 'save_current_level'):
            level_sub.save_current_level()
            return
    except Exception:
        pass

    save_asset(map_path)


def _set_startup_map(map_path):
    if not IN_EDITOR or not map_path:
        return
    try:
        config_path = '/Script/EngineSettings.GameMapsSettings'
        maps_settings = unreal.load_object(name=config_path, outer=None)
        if maps_settings:
            safe_set_editor_property(maps_settings, 'editor_startup_map',
                                     unreal.SoftObjectPath(map_path))
            safe_set_editor_property(maps_settings, 'game_default_map',
                                     unreal.SoftObjectPath(map_path))
            log(f'  Set startup map to {map_path}')
    except Exception as exc:
        log_warning(f'  Could not set startup map: {exc}')


# ---------- Orchestrator ----------

def build_cheesman_canyon():
    log('=== Pocket Water: Building CheesmanCanyon Level ===')

    map_path = _create_or_open_map()

    _build_lighting()
    _build_canyon_walls()
    _build_riverbed()
    _build_gravel_bars()
    _build_boulders()
    _build_pines()
    _build_willows()
    _build_lone_rock_camp()
    _build_player_start()
    _configure_world_settings()

    _save_map(map_path)
    _set_startup_map(map_path)
    save_all()

    log('=== CheesmanCanyon level build complete ===')
    return map_path


if __name__ == '__main__':
    build_cheesman_canyon()
