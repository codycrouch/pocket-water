"""
Import DataTables (DT_FlyPatterns, DT_TroutSpecies, DT_CheesmanBoulders)
from Content/Data/*.json into /Game/Data/ using UE5 DataTableFactory +
AssetImportTask, mapping to the C++ row structs from PocketWaterTypes.h.
"""

import json
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(__file__), '..'))

from ue5_compat import (
    IN_EDITOR, log, log_warning, log_error,
    has_class, get_class, safe_set_editor_property,
    asset_tools, editor_asset_lib, ensure_directory, save_asset
)

if IN_EDITOR:
    import unreal

DATA_ASSET_PATH = '/Game/Data'
ROW_STRUCT_MAP = {
    'DT_FlyPatterns':       '/Script/PocketWater.FFlyPatternRow',
    'DT_TroutSpecies':      '/Script/PocketWater.FTroutSpeciesRow',
    'DT_CheesmanBoulders':  '/Script/PocketWater.FCheesmanBoulderRow',
}


def _find_json_dir():
    script_dir = os.path.dirname(os.path.abspath(__file__))
    data_dir = os.path.abspath(os.path.join(script_dir, '..', '..', 'Data'))
    return data_dir


def _load_json(filename):
    data_dir = _find_json_dir()
    filepath = os.path.join(data_dir, filename)
    if not os.path.exists(filepath):
        log_warning(f'JSON file not found: {filepath}')
        return None
    with open(filepath, 'r') as f:
        return json.load(f)


def _import_datatable_json(table_name, json_filename, row_struct_path):
    if not IN_EDITOR:
        log(f'  [dry-run] Would import {table_name} from {json_filename}')
        return None

    asset_path = f'{DATA_ASSET_PATH}/{table_name}'
    eal = editor_asset_lib()
    if eal and eal.does_asset_exist(asset_path):
        log(f'  DataTable exists: {asset_path}')
        return unreal.load_asset(asset_path)

    data_dir = _find_json_dir()
    filepath = os.path.join(data_dir, json_filename)
    if not os.path.exists(filepath):
        log_warning(f'  Source JSON missing: {filepath}')
        return None

    at = asset_tools()
    if at is None:
        return None

    factory_cls = get_class('DataTableFactory')
    if factory_cls is None:
        factory_cls = get_class('CSVImportFactory')
    if factory_cls is None:
        log_warning('No DataTableFactory or CSVImportFactory found; using AssetImportTask fallback')
        return _import_via_task(table_name, filepath)

    try:
        factory = factory_cls()

        row_struct = None
        try:
            row_struct = unreal.load_object(name=row_struct_path, outer=None)
        except Exception:
            pass
        if row_struct is None:
            try:
                row_struct = unreal.find_object(name=row_struct_path)
            except Exception:
                pass

        if row_struct and hasattr(factory, 'set_editor_property'):
            safe_set_editor_property(factory, 'automated_import_settings',
                                     unreal.DataTableImportOptions())

        dt = at.create_asset(table_name, DATA_ASSET_PATH,
                             unreal.DataTable, factory)
        if dt:
            log(f'  Created DataTable shell: {asset_path}')
            save_asset(asset_path)
        return dt

    except Exception as exc:
        log_warning(f'  DataTableFactory approach failed for {table_name}: {exc}')
        return _import_via_task(table_name, filepath)


def _import_via_task(table_name, filepath):
    at = asset_tools()
    if at is None:
        return None

    task = unreal.AssetImportTask()
    safe_set_editor_property(task, 'filename', filepath)
    safe_set_editor_property(task, 'destination_path', DATA_ASSET_PATH)
    safe_set_editor_property(task, 'destination_name', table_name)
    safe_set_editor_property(task, 'replace_existing', True)
    safe_set_editor_property(task, 'automated', True)
    safe_set_editor_property(task, 'save', True)

    try:
        at.import_asset_tasks([task])
        asset_path = f'{DATA_ASSET_PATH}/{table_name}'
        log(f'  Imported via AssetImportTask: {asset_path}')
        return unreal.load_asset(asset_path)
    except Exception as exc:
        log_warning(f'  AssetImportTask failed for {table_name}: {exc}')
        return None


def build_all_datatables():
    log('=== Pocket Water: Importing DataTables ===')
    ensure_directory(DATA_ASSET_PATH)

    results = {}
    table_files = {
        'DT_FlyPatterns':      'DT_FlyPatterns.json',
        'DT_TroutSpecies':     'DT_TroutSpecies.json',
        'DT_CheesmanBoulders': 'DT_CheesmanBoulders.json',
    }

    for table_name, json_file in table_files.items():
        row_struct = ROW_STRUCT_MAP.get(table_name, '')
        dt = _import_datatable_json(table_name, json_file, row_struct)
        results[table_name] = dt

    log('=== DataTable import complete ===')
    return results


if __name__ == '__main__':
    build_all_datatables()
