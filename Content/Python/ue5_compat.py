"""
UE5.4 / UE5.5 compatibility shim.

Every module imports helpers from here instead of calling raw unreal APIs
that may differ between minor versions. All access is guarded with hasattr
or try/except so the pipeline never crashes on a missing symbol.
"""

import sys

try:
    import unreal
    IN_EDITOR = True
except ImportError:
    IN_EDITOR = False

_log_warned = set()


def log(msg):
    if IN_EDITOR:
        unreal.log(str(msg))
    else:
        print(str(msg))


def log_warning(msg):
    if IN_EDITOR:
        unreal.log_warning(str(msg))
    else:
        print(f"WARNING: {msg}")


def log_error(msg):
    if IN_EDITOR:
        unreal.log_error(str(msg))
    else:
        print(f"ERROR: {msg}", file=sys.stderr)


def has_class(class_name):
    if not IN_EDITOR:
        return False
    return hasattr(unreal, class_name)


def get_class(class_name, fallback=None):
    if not IN_EDITOR:
        return fallback
    return getattr(unreal, class_name, fallback)


def safe_call(obj, method_name, *args, **kwargs):
    fn = getattr(obj, method_name, None)
    if fn is None:
        if method_name not in _log_warned:
            log_warning(f"{type(obj).__name__} has no method '{method_name}' in this UE version")
            _log_warned.add(method_name)
        return None
    try:
        return fn(*args, **kwargs)
    except Exception as exc:
        log_error(f"{method_name} raised: {exc}")
        return None


def safe_set_editor_property(obj, prop, value):
    try:
        obj.set_editor_property(prop, value)
    except Exception as exc:
        if prop not in _log_warned:
            log_warning(f"Cannot set '{prop}' on {type(obj).__name__}: {exc}")
            _log_warned.add(prop)


def editor_asset_lib():
    if not IN_EDITOR:
        return None
    return unreal.EditorAssetLibrary


def asset_tools():
    if not IN_EDITOR:
        return None
    return unreal.AssetToolsHelpers.get_asset_tools()


def editor_level_lib():
    if not IN_EDITOR:
        return None
    return unreal.EditorLevelLibrary


def get_editor_subsystem(cls_name):
    cls = get_class(cls_name)
    if cls is None:
        return None
    try:
        return unreal.get_editor_subsystem(cls)
    except Exception:
        return None


def ensure_directory(package_path):
    if not IN_EDITOR:
        return
    eal = editor_asset_lib()
    if eal and hasattr(eal, 'make_directory'):
        eal.make_directory(package_path)


def save_asset(asset_path, force=True):
    if not IN_EDITOR:
        return
    eal = editor_asset_lib()
    if eal:
        try:
            eal.save_asset(asset_path, only_if_is_dirty=not force)
        except Exception as exc:
            log_warning(f"save_asset({asset_path}): {exc}")


def save_all():
    if not IN_EDITOR:
        return
    eal = editor_asset_lib()
    if eal and hasattr(eal, 'save_loaded_assets'):
        try:
            eal.save_loaded_assets()
        except Exception:
            pass
