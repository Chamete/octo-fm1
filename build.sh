#!/bin/sh
# Builds OCTO: app/build/octo.fwsc. ./build.sh --release X.Y: octo-X.Y.fwsc. ./build.sh --host: the simulator.
cd "$(dirname "$0")" || exit 1
[ -n "$PYTHON" ] || { [ -x base/.venv/bin/python ] && PYTHON=base/.venv/bin/python || PYTHON=python3; }
exec "$PYTHON" base/tools/build.py app "$@"
