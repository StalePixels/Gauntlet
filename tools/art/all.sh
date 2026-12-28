#!/bin/sh
# Paints everything, then writes the palettes and the masks. PYTHON has Pillow.
set -e
cd "$(dirname "$0")/../.."
: "${PYTHON:=python3}"
python3 tools/art/own.py
"$PYTHON" -B tools/art/paint.py
tools/masks.py palette tiles art/things/treasure.png
tools/masks.py palette sprites art/ghost/walk0_0.png
tools/masks.py palette text art/text/game.png
tools/masks.py palette choice art/choice/picture.png
tools/masks.py palette loading art/loading/screen.png
tools/masks.py make
tools/masks.py check
