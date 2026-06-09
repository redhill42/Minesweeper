#!/bin/bash
# Minesweeper Launcher
# Build:  mvn package
# Usage:  ./minesweeper.sh

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
JAR="$SCRIPT_DIR/target/minesweeper-1.0.jar"

if [ ! -f "$JAR" ]; then
    echo "Error: $JAR not found."
    echo "Build first: cd $(dirname "$0") && mvn package"
    exit 1
fi

exec java -jar "$JAR" "$@"
