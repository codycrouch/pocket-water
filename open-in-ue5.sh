#!/usr/bin/env bash
# open-in-ue5.sh — One-command build & launch for Pocket Water on macOS
#
# Usage:
#   ./open-in-ue5.sh                                      # auto-detect UE5
#   UE5_ROOT=/path/to/UE_5.5 ./open-in-ue5.sh             # manual override
#   UE5_ROOT=/path/to/UnrealEditor.app ./open-in-ue5.sh   # .app also works
#
# What it does:
#   1. Finds the newest Unreal Engine 5.x on this Mac
#   2. Verifies Xcode / Command Line Tools
#   3. Patches PocketWater.uproject EngineAssociation to match installed version
#   4. Compiles PocketWaterEditor (Mac Development)
#   5. Runs headless build_all.py to generate materials, audio, meshes, and level
#   6. Opens the editor ready to press Play (Option+P)
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$SCRIPT_DIR"
UPROJECT="$PROJECT_DIR/PocketWater.uproject"
LOG_FILE="$PROJECT_DIR/build-ue5.log"

RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[0;33m'
CYAN='\033[0;36m'
NC='\033[0m'

log()   { echo -e "${GREEN}[PW]${NC} $*"; }
warn()  { echo -e "${YELLOW}[PW]${NC} $*"; }
err()   { echo -e "${RED}[PW]${NC} $*" >&2; }
info()  { echo -e "${CYAN}[PW]${NC} $*"; }

# ---------- helpers ----------

_normalize_ue5_root() {
    local path="$1"
    if [[ "$path" == */Engine/Binaries/Mac/UnrealEditor.app* ]]; then
        path="${path%%/Engine/Binaries/Mac/UnrealEditor.app*}"
    elif [[ "$path" == */Engine/Binaries/Mac/UnrealEditor ]]; then
        path="${path%%/Engine/Binaries/Mac/UnrealEditor}"
    elif [[ "$(basename "$path")" == "UnrealEditor.app" ]]; then
        path="${path%%/Engine/Binaries/Mac/UnrealEditor.app}"
        [[ -d "$path" ]] || path="${path%%/UnrealEditor.app}"
    fi
    if [[ -d "$path/Engine" ]]; then
        echo "$path"
    else
        echo ""
    fi
}

_ue5_sort_key() {
    local name
    name="$(basename "$1")"
    if [[ "$name" =~ ^UE_5\.([0-9]+) ]]; then
        printf '%04d' "${BASH_REMATCH[1]}"
    else
        echo "0000"
    fi
}

_pick_highest() {
    local best="" best_minor=-1
    for dir in "$@"; do
        [[ -d "$dir" ]] || continue
        local name
        name="$(basename "$dir")"
        if [[ "$name" =~ ^UE_5\.([0-9]+) ]]; then
            local minor="${BASH_REMATCH[1]}"
            if (( minor > best_minor )); then
                best_minor=$minor
                best="$dir"
            fi
        fi
    done
    echo "$best"
}

# ---------- 1. Find Unreal Engine ----------

find_ue5() {
    # 1a. Honor UE5_ROOT override (accept UE_5.x root or UnrealEditor.app path)
    if [[ -n "${UE5_ROOT:-}" ]]; then
        local normalized
        normalized="$(_normalize_ue5_root "$UE5_ROOT")"
        if [[ -n "$normalized" ]] && [[ -d "$normalized" ]]; then
            UE5_ROOT="$normalized"
            log "Using UE5_ROOT override: $UE5_ROOT"
            return 0
        elif [[ -d "$UE5_ROOT" ]] && [[ -d "$UE5_ROOT/Engine" ]]; then
            log "Using UE5_ROOT override: $UE5_ROOT"
            return 0
        fi
        warn "UE5_ROOT=$UE5_ROOT does not look like a UE5 install (no Engine/ dir). Trying auto-detect..."
    fi

    local -a candidates=()

    # 1b. Read Epic Games Launcher's LauncherInstalled.dat
    local dat_paths=(
        "/Users/Shared/UnrealEngineLauncher/LauncherInstalled.dat"
        "$HOME/Library/Application Support/Epic/UnrealEngineLauncher/LauncherInstalled.dat"
    )
    for dat in "${dat_paths[@]}"; do
        if [[ -f "$dat" ]]; then
            local launcher_hits
            launcher_hits=$(python3 -c "
import json, sys, os
try:
    with open('$dat') as f:
        data = json.load(f)
    for entry in data.get('InstallationList', []):
        loc = entry.get('InstallLocation', '')
        name = entry.get('AppName', '') + '/' + os.path.basename(loc)
        if '/UE_5.' in loc or os.path.basename(loc).startswith('UE_5.'):
            if os.path.isdir(loc):
                print(loc)
except Exception:
    pass
" 2>/dev/null || true)
            while IFS= read -r hit; do
                [[ -n "$hit" ]] && candidates+=("$hit")
            done <<< "$launcher_hits"
        fi
    done

    # 1c. Scan filesystem directories for UE_5.* (not hardcoded versions)
    local search_dirs=(
        "/Users/Shared/Epic Games"
        "/Applications/Epic Games"
        "/Applications"
        "$HOME/Epic Games"
        "$HOME/Applications"
    )
    for dir in "${search_dirs[@]}"; do
        if [[ -d "$dir" ]]; then
            for ue_dir in "$dir"/UE_5.*; do
                [[ -d "$ue_dir" ]] && candidates+=("$ue_dir")
            done
        fi
    done

    # 1c-extra. Scan /Volumes (external drives, depth 1-2)
    if [[ -d /Volumes ]]; then
        for vol in /Volumes/*; do
            [[ -d "$vol" ]] || continue
            [[ "$vol" == "/Volumes/Macintosh HD" ]] && continue
            for ue_dir in "$vol"/UE_5.* "$vol"/Epic\ Games/UE_5.*; do
                [[ -d "$ue_dir" ]] && candidates+=("$ue_dir")
            done
        done
    fi

    # Pick the highest version from candidates found so far
    if (( ${#candidates[@]} > 0 )); then
        UE5_ROOT="$(_pick_highest "${candidates[@]}")"
        if [[ -n "$UE5_ROOT" ]]; then
            log "Found $(basename "$UE5_ROOT") at $UE5_ROOT"
            return 0
        fi
    fi

    # 1d. Spotlight fallback
    if command -v mdfind &>/dev/null; then
        local spotlight_hits
        spotlight_hits=$(mdfind "kMDItemFSName == 'UnrealEditor.app'" 2>/dev/null || true)
        local -a spotlight_candidates=()
        while IFS= read -r app_path; do
            [[ -n "$app_path" ]] || continue
            local root
            root="$(_normalize_ue5_root "$app_path")"
            if [[ -n "$root" ]] && [[ -d "$root" ]]; then
                spotlight_candidates+=("$root")
            fi
        done <<< "$spotlight_hits"
        if (( ${#spotlight_candidates[@]} > 0 )); then
            UE5_ROOT="$(_pick_highest "${spotlight_candidates[@]}")"
            if [[ -n "$UE5_ROOT" ]]; then
                log "Found $(basename "$UE5_ROOT") via Spotlight at $UE5_ROOT"
                return 0
            fi
        fi
    fi

    err "Unreal Engine 5 not found."
    err "Searched: LauncherInstalled.dat, ${search_dirs[*]}, /Volumes/*, Spotlight"
    err "Set UE5_ROOT=/path/to/UE_5.x and re-run."
    exit 1
}

# ---------- 2. Verify Xcode ----------

check_xcode() {
    if ! xcode-select -p &>/dev/null; then
        err "Xcode Command Line Tools not installed."
        err "Run: xcode-select --install"
        exit 1
    fi
    log "Xcode tools: $(xcode-select -p)"
}

# ---------- 3. Detect UE version and patch .uproject ----------

detect_ue_version() {
    local version_file="$UE5_ROOT/Engine/Build/Build.version"
    if [[ -f "$version_file" ]]; then
        read -r UE_MAJOR UE_MINOR UE_PATCH <<< "$(python3 -c "
import json
with open('$version_file') as f:
    d = json.load(f)
print(d.get('MajorVersion', 5), d.get('MinorVersion', 0), d.get('PatchVersion', 0))
")"
        UE_VERSION="${UE_MAJOR}.${UE_MINOR}"
        log "Detected UE version: ${UE_VERSION}.${UE_PATCH} (from Build.version)"
    else
        local dir_name
        dir_name="$(basename "$UE5_ROOT")"
        if [[ "$dir_name" =~ ^UE_([0-9]+\.[0-9]+) ]]; then
            UE_VERSION="${BASH_REMATCH[1]}"
        else
            UE_VERSION="5.5"
            warn "Could not determine UE version; defaulting to $UE_VERSION"
        fi
        UE_MAJOR="${UE_VERSION%%.*}"
        UE_MINOR="${UE_VERSION##*.}"
        log "Detected UE version: $UE_VERSION (from directory name)"
    fi
}

patch_uproject() {
    if [[ ! -f "$UPROJECT" ]]; then
        warn "PocketWater.uproject not found at $UPROJECT"
        warn "Creating minimal .uproject file..."
        cat > "$UPROJECT" << UPROJECT_EOF
{
    "FileVersion": 3,
    "EngineAssociation": "${UE_VERSION}",
    "Category": "",
    "Description": "Pocket Water — Cheesman Canyon fly fishing simulation",
    "Modules": [
        {
            "Name": "PocketWater",
            "Type": "Runtime",
            "LoadingPhase": "Default"
        }
    ],
    "Plugins": [
        { "Name": "Water", "Enabled": true },
        { "Name": "GeometryScripting", "Enabled": true },
        { "Name": "PythonScriptPlugin", "Enabled": true },
        { "Name": "EditorScriptingUtilities", "Enabled": true }
    ]
}
UPROJECT_EOF
        log "Created PocketWater.uproject"
        return
    fi

    local current
    current=$(python3 -c "
import json, sys
with open('$UPROJECT') as f:
    d = json.load(f)
print(d.get('EngineAssociation', ''))
" 2>/dev/null || echo "")

    if [[ "$current" == "$UE_VERSION" ]]; then
        log "EngineAssociation already set to $UE_VERSION"
        return
    fi

    log "Patching EngineAssociation: '$current' -> '$UE_VERSION'"
    python3 -c "
import json
with open('$UPROJECT') as f:
    d = json.load(f)
d['EngineAssociation'] = '$UE_VERSION'
with open('$UPROJECT', 'w') as f:
    json.dump(d, f, indent=4)
"
}

# ---------- 4. Locate engine binaries ----------

find_engine_binaries() {
    UBT_SCRIPT="$UE5_ROOT/Engine/Build/BatchFiles/Mac/Build.sh"
    if [[ ! -f "$UBT_SCRIPT" ]]; then
        UBT_SCRIPT="$UE5_ROOT/Engine/Build/BatchFiles/Mac/RunMono.sh"
    fi

    EDITOR_CMD=""
    for candidate in \
        "$UE5_ROOT/Engine/Binaries/Mac/UnrealEditor-Cmd" \
        "$UE5_ROOT/Engine/Binaries/Mac/UnrealEditor-Cmd.app/Contents/MacOS/UnrealEditor-Cmd" \
        "$UE5_ROOT/Engine/Binaries/Mac/UE4Editor-Cmd" \
        ; do
        if [[ -f "$candidate" ]] || [[ -x "$candidate" ]]; then
            EDITOR_CMD="$candidate"
            break
        fi
    done

    EDITOR_GUI=""
    for candidate in \
        "$UE5_ROOT/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" \
        "$UE5_ROOT/Engine/Binaries/Mac/UnrealEditor" \
        ; do
        if [[ -f "$candidate" ]] || [[ -d "${candidate%.app*}.app" ]]; then
            EDITOR_GUI="$candidate"
            break
        fi
    done

    if [[ -z "$EDITOR_CMD" ]]; then
        warn "UnrealEditor-Cmd not found; build_all.py must run from the Editor GUI"
    else
        log "Editor-Cmd: $EDITOR_CMD"
    fi
}

# ---------- 5. Compile ----------

compile_project() {
    log "Compiling PocketWaterEditor (Mac Development)..."

    if [[ -f "$UBT_SCRIPT" ]]; then
        "$UBT_SCRIPT" PocketWaterEditor Mac Development \
            -project="$UPROJECT" \
            -TargetType=Editor \
            2>&1 | tee -a "$LOG_FILE" || {
                warn "Compile returned non-zero (C++ source may not exist yet)."
                warn "Continuing with Python-only build..."
            }
    else
        warn "Build script not found at $UBT_SCRIPT"
        warn "Skipping compile step (Editor Python pipeline runs without C++ module)."
    fi
}

# ---------- 6. Run build_all.py headless ----------

run_build_pipeline() {
    local py_script="$PROJECT_DIR/Content/Python/build_all.py"
    if [[ ! -f "$py_script" ]]; then
        err "build_all.py not found at $py_script"
        exit 1
    fi

    if [[ -n "$EDITOR_CMD" ]]; then
        log "Running headless build pipeline..."
        "$EDITOR_CMD" "$UPROJECT" \
            -ExecutePythonScript="$py_script" \
            -stdout -FullStdOutLogOutput \
            -unattended -nopause -nosplash \
            2>&1 | tee -a "$LOG_FILE"
        log "Headless build complete. Log: $LOG_FILE"
    else
        warn "No headless editor found."
        warn "Open UE5 Editor, go to Tools > Execute Python Script, and run:"
        warn "  $py_script"
    fi
}

# ---------- 7. Open in Editor ----------

open_editor() {
    if [[ -n "${EDITOR_GUI:-}" ]]; then
        log "Opening PocketWater in Unreal Editor..."
        if [[ "$EDITOR_GUI" == *.app/* ]]; then
            open -a "$(echo "$EDITOR_GUI" | sed 's|/Contents/.*||')" "$UPROJECT"
        else
            open "$UPROJECT"
        fi
        info "Press Option+P to play the Cheesman Canyon dawn scene!"
    else
        log "Opening .uproject with default association..."
        open "$UPROJECT" 2>/dev/null || {
            warn "Could not open .uproject automatically."
            warn "Open $UPROJECT from Unreal Project Browser."
        }
    fi
}

# ---------- Main ----------

main() {
    echo ""
    info "╔══════════════════════════════════════════════════╗"
    info "║   Pocket Water — UE5 Build & Launch             ║"
    info "║   Cheesman Canyon / Lone Rock Campground        ║"
    info "║   South Platte River, Colorado                  ║"
    info "╚══════════════════════════════════════════════════╝"
    echo ""

    : > "$LOG_FILE"

    find_ue5
    check_xcode
    detect_ue_version
    patch_uproject
    find_engine_binaries
    compile_project
    run_build_pipeline
    open_editor

    echo ""
    log "Build complete. Happy fishing, Cody."
    echo ""
}

main "$@"
