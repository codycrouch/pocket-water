"""
build_all.py — Master idempotent orchestrator for Pocket Water UE5 scene.

Run via:
  UnrealEditor-Cmd ... -ExecutePythonScript="$PROJECT_DIR/Content/Python/build_all.py"

Steps:
  1. Create photorealistic master materials + MPC_PocketWater
  2. Import DataTables from Content/Data/*.json
  3. Generate procedural audio WAVs + import as SoundWave assets + place AmbientSound actors
  4. Build CheesmanCanyon.umap with Lumen lighting, canyon geometry, boulders, foliage, camp

Idempotent: re-running skips assets that already exist.
Compatible: UE 5.4 and 5.5 via defensive hasattr/try-except guards.
"""

import os
import sys
import time

script_dir = os.path.dirname(os.path.abspath(__file__))
if script_dir not in sys.path:
    sys.path.insert(0, script_dir)

from ue5_compat import IN_EDITOR, log, log_error, save_all

BUILD_VERSION = '1.0.0'


def _run_step(label, fn):
    log(f'[build_all] ▶ {label}')
    t0 = time.time()
    try:
        result = fn()
        elapsed = time.time() - t0
        log(f'[build_all] ✓ {label} ({elapsed:.1f}s)')
        return result
    except Exception as exc:
        elapsed = time.time() - t0
        log_error(f'[build_all] ✗ {label} FAILED ({elapsed:.1f}s): {exc}')
        import traceback
        traceback.print_exc()
        return None


def main():
    log(f'=== Pocket Water UE5 Build Pipeline v{BUILD_VERSION} ===')
    log(f'  Editor mode: {IN_EDITOR}')
    log(f'  Script dir:  {script_dir}')
    t_start = time.time()

    from materials.create_materials import build_all_materials
    _run_step('Materials & MPC', build_all_materials)

    from data.import_datatables import build_all_datatables
    _run_step('DataTables', build_all_datatables)

    from audio.generate_audio import build_all_audio
    _run_step('Procedural Audio', build_all_audio)

    from level.build_level import build_cheesman_canyon
    _run_step('CheesmanCanyon Level', build_cheesman_canyon)

    save_all()

    total = time.time() - t_start
    log(f'=== Pocket Water UE5 build complete in {total:.1f}s ===')


if __name__ == '__main__':
    main()
