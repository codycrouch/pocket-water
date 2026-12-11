"""
Procedural audio generator for Lone Rock Campground dawn soundscape.

Produces .wav files using only Python stdlib (math, wave, struct, random).
Runs both inside UE5 Editor Python and standalone on macOS/Linux for testing.
Imports generated WAVs as UE5 SoundWave assets and places AmbientSound actors.
"""

import math
import os
import random
import struct
import wave
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..'))

from ue5_compat import (
    IN_EDITOR, log, log_warning, safe_set_editor_property,
    asset_tools, editor_asset_lib, ensure_directory, save_asset,
    has_class, get_class, editor_level_lib
)

if IN_EDITOR:
    import unreal

SAMPLE_RATE = 44100
BIT_DEPTH = 16
AUDIO_PATH = '/Game/Audio'


def _clamp(v, lo=-1.0, hi=1.0):
    return max(lo, min(hi, v))


def _write_wav(filepath, samples, sr=SAMPLE_RATE):
    n = len(samples)
    with wave.open(filepath, 'w') as wf:
        wf.setnchannels(1)
        wf.setsampwidth(2)
        wf.setframerate(sr)
        wf.setnframes(n)
        data = b''
        for s in samples:
            clamped = _clamp(s)
            val = int(clamped * 32767)
            data += struct.pack('<h', val)
        wf.writeframes(data)


def _pink_noise(n):
    """Paul Kellet's pink noise approximation."""
    b0 = b1 = b2 = b3 = b4 = b5 = b6 = 0.0
    out = []
    for _ in range(n):
        white = random.uniform(-1, 1)
        b0 = 0.99886 * b0 + white * 0.0555179
        b1 = 0.99332 * b1 + white * 0.0750759
        b2 = 0.96900 * b2 + white * 0.1538520
        b3 = 0.86650 * b3 + white * 0.3104856
        b4 = 0.55000 * b4 + white * 0.5329522
        b5 = -0.7616 * b5 - white * 0.0168980
        pink = b0 + b1 + b2 + b3 + b4 + b5 + b6 + white * 0.5362
        b6 = white * 0.115926
        out.append(pink * 0.11)
    return out


def _sine(freq, duration, amplitude=0.5, phase=0.0, sr=SAMPLE_RATE):
    n = int(duration * sr)
    return [amplitude * math.sin(2 * math.pi * freq * i / sr + phase) for i in range(n)]


def _envelope(samples, attack_s=0.02, release_s=0.02, sr=SAMPLE_RATE):
    n = len(samples)
    att = int(attack_s * sr)
    rel = int(release_s * sr)
    out = list(samples)
    for i in range(min(att, n)):
        out[i] *= i / max(att, 1)
    for i in range(min(rel, n)):
        idx = n - 1 - i
        out[idx] *= i / max(rel, 1)
    return out


def _mix(tracks, master_gain=0.8):
    max_len = max(len(t) for t in tracks)
    out = [0.0] * max_len
    for t in tracks:
        for i, s in enumerate(t):
            out[i] += s
    peak = max(abs(s) for s in out) or 1.0
    return [s / peak * master_gain for s in out]


# ---------- Individual sound generators ----------

def gen_river_cobble_riffle(duration=12.0):
    """South Platte cobble-bed riffle: filtered pink noise with low rumble."""
    n = int(duration * SAMPLE_RATE)
    pink = _pink_noise(n)
    rumble = _sine(55, duration, 0.08)
    mid_burble = _sine(320, duration, 0.04)
    high_splash = []
    for i in range(n):
        t = i / SAMPLE_RATE
        env = 0.5 + 0.5 * math.sin(2 * math.pi * 0.15 * t)
        high_splash.append(random.uniform(-0.03, 0.03) * env)
    combined = _mix([pink, rumble, mid_burble, high_splash], 0.7)
    return _envelope(combined, attack_s=1.0, release_s=1.0)


def gen_canyon_pine_breeze(duration=10.0):
    """Wind through ponderosa canopy: slow-modulated filtered noise."""
    n = int(duration * SAMPLE_RATE)
    out = []
    for i in range(n):
        t = i / SAMPLE_RATE
        wind_env = 0.3 + 0.4 * math.sin(2 * math.pi * 0.08 * t) \
                   + 0.2 * math.sin(2 * math.pi * 0.03 * t + 1.2)
        noise_val = random.uniform(-1, 1)
        filtered = noise_val * 0.4 * wind_env
        whistle = 0.015 * math.sin(2 * math.pi * 1800 * t + 3.0 * math.sin(2 * math.pi * 0.12 * t))
        out.append(filtered + whistle * wind_env)
    return _envelope(out, attack_s=1.5, release_s=1.5)


def gen_canyon_wren(duration=3.5):
    """Canyon wren descending cascade: a series of falling pure tones."""
    n = int(duration * SAMPLE_RATE)
    out = [0.0] * n
    note_count = 14
    note_dur = 0.12
    start_freq = 4200
    end_freq = 1800
    for j in range(note_count):
        t_start = 0.3 + j * 0.18
        freq = start_freq - (start_freq - end_freq) * (j / max(note_count - 1, 1))
        note = _sine(freq, note_dur, 0.35)
        note = _envelope(note, attack_s=0.005, release_s=0.02)
        idx_start = int(t_start * SAMPLE_RATE)
        for k, s in enumerate(note):
            pos = idx_start + k
            if 0 <= pos < n:
                out[pos] += s
    return _envelope(out, attack_s=0.1, release_s=0.3)


def gen_mountain_chickadee(duration=2.5):
    """Chick-a-dee-dee-dee: descending two-tone fee-bee."""
    n = int(duration * SAMPLE_RATE)
    out = [0.0] * n
    fee = _sine(3800, 0.4, 0.3)
    fee = _envelope(fee, 0.01, 0.02)
    bee = _sine(3200, 0.35, 0.28)
    bee = _envelope(bee, 0.01, 0.03)

    for k, s in enumerate(fee):
        pos = int(0.2 * SAMPLE_RATE) + k
        if pos < n:
            out[pos] += s
    for k, s in enumerate(bee):
        pos = int(0.7 * SAMPLE_RATE) + k
        if pos < n:
            out[pos] += s
    for rep in range(3):
        dee = _sine(3000 - rep * 80, 0.12, 0.22)
        dee = _envelope(dee, 0.005, 0.01)
        base = int((1.2 + rep * 0.18) * SAMPLE_RATE)
        for k, s in enumerate(dee):
            pos = base + k
            if pos < n:
                out[pos] += s
    return _envelope(out, 0.05, 0.2)


def gen_fly_cast_whoosh(duration=1.2):
    """Fly cast: accelerating whoosh with line hiss."""
    n = int(duration * SAMPLE_RATE)
    out = []
    for i in range(n):
        t = i / SAMPLE_RATE
        progress = t / duration
        freq = 180 + 600 * progress ** 2
        amp = 0.4 * math.sin(math.pi * progress) ** 1.5
        whoosh = amp * math.sin(2 * math.pi * freq * t)
        hiss = random.uniform(-0.08, 0.08) * amp * 1.5
        out.append(whoosh + hiss)
    return _envelope(out, 0.02, 0.1)


def gen_trout_splash(duration=0.8):
    """Surface rise splash: quick burst of broadband noise with water resonance."""
    n = int(duration * SAMPLE_RATE)
    out = []
    for i in range(n):
        t = i / SAMPLE_RATE
        env = math.exp(-6 * t)
        burst = random.uniform(-1, 1) * 0.5 * env
        ring = 0.2 * math.sin(2 * math.pi * 420 * t) * env
        ring2 = 0.1 * math.sin(2 * math.pi * 680 * t) * math.exp(-8 * t)
        out.append(burst + ring + ring2)
    return _envelope(out, 0.002, 0.05)


def gen_reel_drag_click(duration=0.6):
    """Reel drag: rapid metallic clicking."""
    n = int(duration * SAMPLE_RATE)
    out = []
    click_rate = 12
    for i in range(n):
        t = i / SAMPLE_RATE
        click_phase = (t * click_rate) % 1.0
        click = 0.0
        if click_phase < 0.05:
            click = 0.6 * math.sin(2 * math.pi * 2800 * t) * math.exp(-click_phase * 60)
        ratchet = 0.15 * math.sin(2 * math.pi * 1200 * t) * (1.0 if click_phase < 0.1 else 0.0)
        out.append(click + ratchet)
    return _envelope(out, 0.005, 0.05)


def gen_gravel_wade_step(duration=0.5):
    """Gravel crunch footstep in shallow water."""
    n = int(duration * SAMPLE_RATE)
    out = []
    for i in range(n):
        t = i / SAMPLE_RATE
        env = math.exp(-4 * t)
        crunch = random.uniform(-0.4, 0.4) * env
        water_slosh = 0.12 * math.sin(2 * math.pi * 160 * t) * math.exp(-3 * t)
        pebble = 0.08 * math.sin(2 * math.pi * 2200 * t) * math.exp(-12 * t)
        out.append(crunch + water_slosh + pebble)
    return _envelope(out, 0.003, 0.08)


# ---------- Build all WAVs ----------

def _get_wav_dir():
    script_dir = os.path.dirname(os.path.abspath(__file__))
    project_root = os.path.abspath(os.path.join(script_dir, '..', '..', '..'))
    wav_dir = os.path.join(project_root, 'Content', 'Audio', 'Generated')
    os.makedirs(wav_dir, exist_ok=True)
    return wav_dir


SOUND_SPECS = [
    ('SouthPlatte_CobbleRiffle',   gen_river_cobble_riffle, {'duration': 12.0}),
    ('CanyonPine_Breeze',          gen_canyon_pine_breeze,   {'duration': 10.0}),
    ('CanyonWren_Call',            gen_canyon_wren,          {'duration': 3.5}),
    ('MountainChickadee_Call',     gen_mountain_chickadee,   {'duration': 2.5}),
    ('FlyCast_Whoosh',             gen_fly_cast_whoosh,      {'duration': 1.2}),
    ('Trout_SurfaceSplash',        gen_trout_splash,         {'duration': 0.8}),
    ('Reel_DragClick',             gen_reel_drag_click,      {'duration': 0.6}),
    ('GravelWade_Step',            gen_gravel_wade_step,     {'duration': 0.5}),
]


def generate_all_wavs():
    log('=== Pocket Water: Generating procedural audio WAVs ===')
    wav_dir = _get_wav_dir()
    paths = {}
    random.seed(42)
    for name, gen_fn, kwargs in SOUND_SPECS:
        filepath = os.path.join(wav_dir, f'{name}.wav')
        samples = gen_fn(**kwargs)
        _write_wav(filepath, samples)
        paths[name] = filepath
        log(f'  Generated {name}.wav ({len(samples)} samples)')
    log(f'=== Audio generation complete: {len(paths)} files in {wav_dir} ===')
    return paths


# ---------- Import WAVs into UE5 ----------

def import_wavs_to_ue5(wav_paths):
    if not IN_EDITOR:
        log('Skipping UE5 import (not in editor)')
        return {}

    log('=== Importing audio into UE5 ===')
    ensure_directory(AUDIO_PATH)
    at = asset_tools()
    if at is None:
        log_warning('AssetTools unavailable; skipping audio import')
        return {}

    assets = {}
    for name, filepath in wav_paths.items():
        if not os.path.exists(filepath):
            log_warning(f'WAV not found: {filepath}')
            continue

        task = unreal.AssetImportTask()
        safe_set_editor_property(task, 'filename', filepath)
        safe_set_editor_property(task, 'destination_path', AUDIO_PATH)
        safe_set_editor_property(task, 'destination_name', name)
        safe_set_editor_property(task, 'replace_existing', True)
        safe_set_editor_property(task, 'automated', True)
        safe_set_editor_property(task, 'save', True)

        try:
            at.import_asset_tasks([task])
            assets[name] = f'{AUDIO_PATH}/{name}'
            log(f'  Imported {name}')
        except Exception as exc:
            log_warning(f'  Import failed for {name}: {exc}')

    return assets


# ---------- Place AmbientSound actors ----------

AMBIENT_PLACEMENTS = [
    ('Amb_River_1',    'SouthPlatte_CobbleRiffle', (1800, 1100,  50), 2500, True),
    ('Amb_River_2',    'SouthPlatte_CobbleRiffle', (2500,  900,  50), 2500, True),
    ('Amb_River_3',    'SouthPlatte_CobbleRiffle', (1200, 1300,  50), 2200, True),
    ('Amb_Breeze_1',   'CanyonPine_Breeze',        ( 800, 1600, 400), 3000, True),
    ('Amb_Breeze_2',   'CanyonPine_Breeze',        (2200, 1800, 350), 3000, True),
    ('Amb_Wren',       'CanyonWren_Call',           (1500, 1900, 500), 1800, False),
    ('Amb_Chickadee',  'MountainChickadee_Call',    ( 600, 1400, 300), 1200, False),
]


def place_ambient_sounds(sound_assets):
    if not IN_EDITOR:
        return

    log('=== Placing AmbientSound actors ===')
    ell = editor_level_lib()
    if ell is None:
        log_warning('EditorLevelLibrary unavailable')
        return

    for label, sound_name, (x, y, z), radius, looping in AMBIENT_PLACEMENTS:
        asset_path = sound_assets.get(sound_name)
        if not asset_path:
            continue

        sound_asset = unreal.load_asset(asset_path)
        if sound_asset is None:
            continue

        try:
            loc = unreal.Vector(x=float(x), y=float(y), z=float(z))
            rot = unreal.Rotator()
            actor = ell.spawn_actor_from_class(unreal.AmbientSound, loc, rot)
            if actor is None:
                continue
            safe_set_editor_property(actor, 'actor_label', label)

            audio_comp = actor.get_component_by_class(unreal.AudioComponent)
            if audio_comp:
                safe_set_editor_property(audio_comp, 'sound', sound_asset)
                safe_set_editor_property(audio_comp, 'auto_activate', True)

                try:
                    attenuation = unreal.SoundAttenuation()
                    settings = unreal.SoundAttenuationSettings()
                    safe_set_editor_property(settings, 'falloff_distance', float(radius))
                    safe_set_editor_property(attenuation, 'attenuation', settings)
                except Exception:
                    pass

            log(f'  Placed {label} at ({x},{y},{z})')
        except Exception as exc:
            log_warning(f'  Failed to place {label}: {exc}')


def build_all_audio():
    wav_paths = generate_all_wavs()
    sound_assets = import_wavs_to_ue5(wav_paths)
    place_ambient_sounds(sound_assets)
    return wav_paths, sound_assets


if __name__ == '__main__':
    build_all_audio()
