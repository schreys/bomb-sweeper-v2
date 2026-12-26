#!/bin/sh
# Usage: run.sh [build|assets|test|play|editor]   (default: build if needed, then play)
set -e
DIR="$(cd "$(dirname "$0")" && pwd)"
PROJECT="$DIR/TunnelRescue.uproject"
UE="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}/Engine"
EDITOR="$UE/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
CMD="$UE/Binaries/Mac/UnrealEditor-Cmd"

build() {
	"$UE/Build/BatchFiles/Mac/Build.sh" TunnelRescueEditor Mac Development -project="$PROJECT" -waitmutex
}
assets() {
	python3 "$DIR/Scripts/make_textures.py"
	"$CMD" "$PROJECT" -run=pythonscript -script="$DIR/Scripts/make_assets.py" -AllowCommandletRendering -unattended -nosplash
}
ensure() {
	[ -f "$DIR/Binaries/Mac/UnrealEditor-TunnelRescue.dylib" ] || build
	[ -f "$DIR/Content/Maps/Tunnel.umap" ] || assets
}

case "${1:-play}" in
build) build ;;
assets) assets ;;
test)
	ensure
	"$CMD" "$PROJECT" -ExecCmds="Automation RunTests TunnelRescue; Quit" -unattended -nullrhi -nosplash -stdout
	;;
play)
	ensure
	"$EDITOR" "$PROJECT" -game -windowed -ResX=1280 -ResY=720 -nosplash
	;;
editor)
	ensure
	"$EDITOR" "$PROJECT"
	;;
*) echo "Usage: $0 [build|assets|test|play|editor]" >&2; exit 1 ;;
esac
