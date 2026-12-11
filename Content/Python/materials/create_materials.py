"""
Create all Pocket Water master materials and the MPC_PocketWater
Material Parameter Collection in /Game/Materials/.

Runs inside UE5.4 or UE5.5 Editor Python. Every API call is wrapped
through ue5_compat so a missing symbol never crashes the build.
"""

import sys, os
sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..'))

from ue5_compat import (
    IN_EDITOR, log, log_warning, log_error,
    has_class, get_class, safe_set_editor_property,
    asset_tools, editor_asset_lib, ensure_directory, save_asset
)

if IN_EDITOR:
    import unreal

MATERIALS_PATH = '/Game/Materials'

# ---------- colour constants (linear) ----------

def _srgb_to_linear(r, g, b):
    def ch(c):
        c /= 255.0
        return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4
    return (ch(r), ch(g), ch(b))

GRANITE_FELDSPAR   = _srgb_to_linear(0xC8, 0x7A, 0x62)
GRANITE_OCHRE      = _srgb_to_linear(0x7A, 0x4C, 0x40)
GRANITE_CREVICE    = _srgb_to_linear(0x3A, 0x2D, 0x38)
WATER_SHALLOW_AMBER = _srgb_to_linear(0xC9, 0xA0, 0x5A)
WATER_EMERALD      = _srgb_to_linear(0x24, 0x7B, 0x5E)
WATER_DEEP_TEAL    = _srgb_to_linear(0x1A, 0x4A, 0x44)

# ---------- helpers ----------

def _get_or_create_material(name, path=MATERIALS_PATH):
    full = f'{path}/{name}'
    eal = editor_asset_lib()
    if eal and eal.does_asset_exist(full):
        log(f'Material exists: {full}')
        return unreal.load_asset(full)
    at = asset_tools()
    if at is None:
        return None
    factory = unreal.MaterialFactoryNew()
    mat = at.create_asset(name, path, unreal.Material, factory)
    log(f'Created material: {full}')
    return mat


def _make_scalar_param(mat, name, default_val, group='Base'):
    try:
        expr = unreal.MaterialEditingLibrary.create_material_expression(
            mat, unreal.MaterialExpressionScalarParameter, -400, 0)
        safe_set_editor_property(expr, 'parameter_name', name)
        safe_set_editor_property(expr, 'default_value', default_val)
        if hasattr(expr, 'group'):
            safe_set_editor_property(expr, 'group', group)
        return expr
    except Exception as exc:
        log_warning(f'scalar param {name}: {exc}')
        return None


def _make_vector_param(mat, name, r, g, b, a=1.0, group='Base'):
    try:
        expr = unreal.MaterialEditingLibrary.create_material_expression(
            mat, unreal.MaterialExpressionVectorParameter, -400, 0)
        safe_set_editor_property(expr, 'parameter_name', name)
        safe_set_editor_property(expr, 'default_value', unreal.LinearColor(r=r, g=g, b=b, a=a))
        if hasattr(expr, 'group'):
            safe_set_editor_property(expr, 'group', group)
        return expr
    except Exception as exc:
        log_warning(f'vector param {name}: {exc}')
        return None


def _connect(mat, expr, expr_output_idx, prop_name):
    try:
        mel = unreal.MaterialEditingLibrary
        mel.connect_material_property(expr, str(expr_output_idx), getattr(unreal.MaterialProperty, prop_name))
    except Exception as exc:
        log_warning(f'connect {prop_name}: {exc}')


def _add_world_position_node(mat, x=-600, y=0):
    try:
        return unreal.MaterialEditingLibrary.create_material_expression(
            mat, unreal.MaterialExpressionWorldPosition, x, y)
    except Exception:
        return None


def _add_time_node(mat, x=-600, y=200):
    try:
        return unreal.MaterialEditingLibrary.create_material_expression(
            mat, unreal.MaterialExpressionTime, x, y)
    except Exception:
        return None


def _add_noise_node(mat, x=-300, y=0):
    try:
        cls = get_class('MaterialExpressionNoise')
        if cls is None:
            cls = get_class('MaterialExpressionVectorNoise', unreal.MaterialExpressionNoise)
        return unreal.MaterialEditingLibrary.create_material_expression(mat, cls, x, y)
    except Exception:
        return None


def _set_shading_model(mat, model_name):
    prop_map = {
        'DefaultLit': 1,
        'SingleLayerWater': None,
        'Translucent': None,
    }
    try:
        if model_name == 'SingleLayerWater' and hasattr(unreal, 'MSM_SINGLE_LAYER_WATER'):
            safe_set_editor_property(mat, 'shading_model', unreal.MSM_SINGLE_LAYER_WATER)
        elif model_name == 'SingleLayerWater':
            sm_cls = getattr(unreal, 'MaterialShadingModel', None)
            if sm_cls and hasattr(sm_cls, 'MSM_SINGLE_LAYER_WATER'):
                safe_set_editor_property(mat, 'shading_model', sm_cls.MSM_SINGLE_LAYER_WATER)
            else:
                log_warning('SingleLayerWater shading model unavailable; using translucent refraction fallback')
                safe_set_editor_property(mat, 'blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
        elif model_name == 'Translucent':
            safe_set_editor_property(mat, 'blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
    except Exception as exc:
        log_warning(f'set_shading_model({model_name}): {exc}')


def _recompile(mat):
    try:
        mel = unreal.MaterialEditingLibrary
        if hasattr(mel, 'recompile_material'):
            mel.recompile_material(mat)
    except Exception:
        pass

# ---------- Material Parameter Collection ----------

def create_mpc():
    mpc_path = f'{MATERIALS_PATH}/MPC_PocketWater'
    eal = editor_asset_lib()
    if eal and eal.does_asset_exist(mpc_path):
        log(f'MPC exists: {mpc_path}')
        return unreal.load_asset(mpc_path)

    at = asset_tools()
    if at is None:
        return None

    factory_cls = get_class('MaterialParameterCollectionFactoryNew')
    if factory_cls is None:
        log_warning('MaterialParameterCollectionFactoryNew not found; skipping MPC')
        return None

    mpc = at.create_asset('MPC_PocketWater', MATERIALS_PATH,
                          unreal.MaterialParameterCollection, factory_cls())

    boulder_data = [
        ('Boulder0_Pos',  (11.5 * 100, 10.5 * 100, 0, 160)),
        ('Boulder1_Pos',  (18.2 * 100, 13.8 * 100, 0, 190)),
        ('Boulder2_Pos',  (23.4 * 100,  8.8 * 100, 0, 150)),
        ('Boulder3_Pos',  (15.0 * 100,  7.4 * 100, 0, 110)),
        ('Boulder4_Pos',  (26.5 * 100, 15.5 * 100, 0, 120)),
    ]

    try:
        for name, (x, y, z, r) in boulder_data:
            param = unreal.CollectionVectorParameter()
            safe_set_editor_property(param, 'parameter_name', name)
            safe_set_editor_property(param, 'default_value',
                                     unreal.LinearColor(r=x, g=y, b=z, a=r))
            mpc.vector_parameters.append(param)

        flow_param = unreal.CollectionScalarParameter()
        safe_set_editor_property(flow_param, 'parameter_name', 'FlowSpeed')
        safe_set_editor_property(flow_param, 'default_value', 0.82)
        mpc.scalar_parameters.append(flow_param)

        foam_param = unreal.CollectionScalarParameter()
        safe_set_editor_property(foam_param, 'parameter_name', 'FoamIntensity')
        safe_set_editor_property(foam_param, 'default_value', 0.65)
        mpc.scalar_parameters.append(foam_param)

    except Exception as exc:
        log_warning(f'MPC parameter setup: {exc}')

    save_asset(mpc_path)
    log(f'Created MPC: {mpc_path}')
    return mpc

# ---------- M_PikesPeakGranite ----------

def create_granite_material():
    mat = _get_or_create_material('M_PikesPeakGranite')
    if mat is None:
        return None

    _make_vector_param(mat, 'FeldsparColor', *GRANITE_FELDSPAR, group='GraniteColors')
    _make_vector_param(mat, 'OchreColor', *GRANITE_OCHRE, group='GraniteColors')
    _make_vector_param(mat, 'CreviceColor', *GRANITE_CREVICE, group='GraniteColors')
    _make_scalar_param(mat, 'StrataNoise_Scale', 0.004, group='Strata')
    _make_scalar_param(mat, 'TriplanarSharpness', 8.0, group='Strata')
    _make_scalar_param(mat, 'RoughnessBase', 0.72, group='Surface')
    _make_scalar_param(mat, 'RoughnessVariation', 0.15, group='Surface')
    _make_scalar_param(mat, 'WaterlineDarkenZ_Min', 0.0, group='Wetness')
    _make_scalar_param(mat, 'WaterlineDarkenZ_Max', 65.0, group='Wetness')
    _make_scalar_param(mat, 'WetDarkenStrength', 0.6, group='Wetness')
    _make_scalar_param(mat, 'WetSpecularSheen', 0.85, group='Wetness')

    wp = _add_world_position_node(mat)
    noise = _add_noise_node(mat)

    base_color = _make_vector_param(mat, 'BaseColor_Override',
                                    *GRANITE_FELDSPAR, group='Output')
    if base_color:
        _connect(mat, base_color, 0, 'MP_BASE_COLOR')

    rough = _make_scalar_param(mat, 'Roughness_Out', 0.72, group='Output')
    if rough:
        _connect(mat, rough, 0, 'MP_ROUGHNESS')

    _recompile(mat)
    save_asset(f'{MATERIALS_PATH}/M_PikesPeakGranite')
    return mat

# ---------- M_SouthPlatteWater ----------

def create_water_material():
    mat = _get_or_create_material('M_SouthPlatteWater')
    if mat is None:
        return None

    _set_shading_model(mat, 'SingleLayerWater')

    safe_set_editor_property(mat, 'two_sided', False)

    _make_vector_param(mat, 'ShallowColor', *WATER_SHALLOW_AMBER, group='WaterColor')
    _make_vector_param(mat, 'MidColor', *WATER_EMERALD, group='WaterColor')
    _make_vector_param(mat, 'DeepColor', *WATER_DEEP_TEAL, group='WaterColor')
    _make_scalar_param(mat, 'AbsorptionScale', 0.08, group='WaterColor')
    _make_scalar_param(mat, 'DepthFade_ShallowEnd', 30.0, group='WaterColor')
    _make_scalar_param(mat, 'DepthFade_DeepEnd', 180.0, group='WaterColor')

    _make_scalar_param(mat, 'RippleNormal_Speed_A', 0.04, group='Ripples')
    _make_scalar_param(mat, 'RippleNormal_Speed_B', -0.025, group='Ripples')
    _make_scalar_param(mat, 'RippleNormal_Scale_A', 0.012, group='Ripples')
    _make_scalar_param(mat, 'RippleNormal_Scale_B', 0.008, group='Ripples')
    _make_scalar_param(mat, 'RippleNormal_Strength', 0.6, group='Ripples')

    _make_scalar_param(mat, 'FresnelPower', 4.0, group='Reflection')
    _make_scalar_param(mat, 'SpecularIntensity', 0.5, group='Reflection')
    _make_scalar_param(mat, 'RefractionIndex', 1.333, group='Refraction')

    _make_scalar_param(mat, 'FoamVoronoiScale', 0.025, group='Foam')
    _make_scalar_param(mat, 'FoamScrollSpeed', 0.06, group='Foam')
    _make_scalar_param(mat, 'FoamWhiteness', 0.92, group='Foam')
    _make_scalar_param(mat, 'FoamPillowRadius_cm', 180.0, group='Foam')
    _make_scalar_param(mat, 'FoamVSeamWidth_cm', 60.0, group='Foam')
    _make_scalar_param(mat, 'FoamVSeamLength_cm', 450.0, group='Foam')
    _make_scalar_param(mat, 'BubbleLaneOpacity', 0.4, group='Foam')

    time_node = _add_time_node(mat)
    wp = _add_world_position_node(mat)

    shallow = _make_vector_param(mat, 'Color_Out', *WATER_EMERALD, group='Output')
    if shallow:
        _connect(mat, shallow, 0, 'MP_BASE_COLOR')

    _make_scalar_param(mat, 'Opacity_Out', 0.75, group='Output')

    _recompile(mat)
    save_asset(f'{MATERIALS_PATH}/M_SouthPlatteWater')
    return mat

# ---------- M_RiverCobble ----------

def create_cobble_material():
    mat = _get_or_create_material('M_RiverCobble')
    if mat is None:
        return None

    _make_vector_param(mat, 'DryGravelColor', 0.45, 0.38, 0.32, group='Cobble')
    _make_vector_param(mat, 'WetGravelColor', 0.22, 0.18, 0.15, group='Cobble')
    _make_scalar_param(mat, 'RoughnessBase', 0.78, group='Cobble')
    _make_scalar_param(mat, 'WetnessGradient_Height_cm', 65.0, group='Cobble')
    _make_scalar_param(mat, 'WetnessGradient_Width_cm', 20.0, group='Cobble')
    _make_scalar_param(mat, 'GravelDetail_Scale', 0.1, group='Cobble')

    base_color = _make_vector_param(mat, 'BaseColor_Out', 0.35, 0.30, 0.26, group='Output')
    if base_color:
        _connect(mat, base_color, 0, 'MP_BASE_COLOR')

    rough = _make_scalar_param(mat, 'Roughness_Out', 0.78, group='Output')
    if rough:
        _connect(mat, rough, 0, 'MP_ROUGHNESS')

    _recompile(mat)
    save_asset(f'{MATERIALS_PATH}/M_RiverCobble')
    return mat

# ---------- M_ColoradoPine ----------

def create_pine_material():
    mat = _get_or_create_material('M_ColoradoPine')
    if mat is None:
        return None

    safe_set_editor_property(mat, 'two_sided', True)

    _make_vector_param(mat, 'BarkColor', 0.28, 0.14, 0.08, group='Pine')
    _make_vector_param(mat, 'NeedleColor', 0.12, 0.22, 0.08, group='Pine')
    _make_scalar_param(mat, 'BarkRoughness', 0.88, group='Pine')
    _make_scalar_param(mat, 'NeedleSubsurface', 0.35, group='Pine')
    _make_scalar_param(mat, 'WindSpeed', 0.8, group='WindAnimation')
    _make_scalar_param(mat, 'WindAmplitude', 4.0, group='WindAnimation')
    _make_scalar_param(mat, 'WindGustFrequency', 0.3, group='WindAnimation')

    bc = _make_vector_param(mat, 'BaseColor_Out', 0.12, 0.22, 0.08, group='Output')
    if bc:
        _connect(mat, bc, 0, 'MP_BASE_COLOR')

    _recompile(mat)
    save_asset(f'{MATERIALS_PATH}/M_ColoradoPine')
    return mat

# ---------- M_StreamsideWillow ----------

def create_willow_material():
    mat = _get_or_create_material('M_StreamsideWillow')
    if mat is None:
        return None

    safe_set_editor_property(mat, 'two_sided', True)
    safe_set_editor_property(mat, 'blend_mode', unreal.BlendMode.BLEND_MASKED)

    _make_vector_param(mat, 'LeafColor', 0.18, 0.32, 0.10, group='Willow')
    _make_vector_param(mat, 'BranchColor', 0.25, 0.18, 0.10, group='Willow')
    _make_scalar_param(mat, 'LeafRoughness', 0.55, group='Willow')
    _make_scalar_param(mat, 'SubsurfaceStrength', 0.45, group='Willow')
    _make_scalar_param(mat, 'WindSpeed', 1.2, group='WindAnimation')
    _make_scalar_param(mat, 'WindAmplitude', 6.0, group='WindAnimation')
    _make_scalar_param(mat, 'WindPhaseOffset', 0.5, group='WindAnimation')

    bc = _make_vector_param(mat, 'BaseColor_Out', 0.18, 0.32, 0.10, group='Output')
    if bc:
        _connect(mat, bc, 0, 'MP_BASE_COLOR')

    _recompile(mat)
    save_asset(f'{MATERIALS_PATH}/M_StreamsideWillow')
    return mat

# ---------- Gear materials ----------

def _create_simple_pbr(name, base_r, base_g, base_b, roughness, metallic=0.0):
    mat = _get_or_create_material(name)
    if mat is None:
        return None
    _make_vector_param(mat, 'BaseColor', base_r, base_g, base_b, group='PBR')
    _make_scalar_param(mat, 'Roughness', roughness, group='PBR')
    _make_scalar_param(mat, 'Metallic', metallic, group='PBR')

    bc = _make_vector_param(mat, 'BC_Out', base_r, base_g, base_b, group='Output')
    if bc:
        _connect(mat, bc, 0, 'MP_BASE_COLOR')
    r = _make_scalar_param(mat, 'R_Out', roughness, group='Output')
    if r:
        _connect(mat, r, 0, 'MP_ROUGHNESS')
    m = _make_scalar_param(mat, 'M_Out', metallic, group='Output')
    if m:
        _connect(mat, m, 0, 'MP_METALLIC')

    _recompile(mat)
    save_asset(f'{MATERIALS_PATH}/{name}')
    return mat


def create_gear_materials():
    mats = {}
    mats['FlyRodGraphite'] = _create_simple_pbr(
        'M_FlyRodGraphite', 0.08, 0.08, 0.10, 0.25, 0.0)
    mats['CorkGrip'] = _create_simple_pbr(
        'M_CorkGrip', 0.62, 0.52, 0.38, 0.92, 0.0)
    mats['ChartreuseLine'] = _create_simple_pbr(
        'M_ChartreuseLine', 0.72, 0.88, 0.12, 0.35, 0.0)
    mats['TroutRainbow'] = _create_simple_pbr(
        'M_TroutRainbow', 0.52, 0.58, 0.48, 0.65, 0.0)
    mats['TroutBrown'] = _create_simple_pbr(
        'M_TroutBrown', 0.42, 0.32, 0.18, 0.68, 0.0)
    return mats

# ---------- orchestrator ----------

def build_all_materials():
    log('=== Pocket Water: Building Materials ===')
    ensure_directory(MATERIALS_PATH)

    mpc = create_mpc()
    granite = create_granite_material()
    water = create_water_material()
    cobble = create_cobble_material()
    pine = create_pine_material()
    willow = create_willow_material()
    gear = create_gear_materials()

    log('=== Materials build complete ===')
    return {
        'MPC_PocketWater': mpc,
        'M_PikesPeakGranite': granite,
        'M_SouthPlatteWater': water,
        'M_RiverCobble': cobble,
        'M_ColoradoPine': pine,
        'M_StreamsideWillow': willow,
        **{f'M_{k}': v for k, v in (gear or {}).items()},
    }


if __name__ == '__main__':
    build_all_materials()
