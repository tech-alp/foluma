#!/bin/sh
set -eu

if [ -n "${FOLUMA_FORMAT_BUILD:-}" ]; then
    exec cfg format --staged --build "$FOLUMA_FORMAT_BUILD" --require qml
fi

case "$(uname -s)" in
    Darwin) platform=mac ;;
    Linux) platform=linux ;;
    *) exec cfg format --staged --require qml ;;
esac

for preset in "user-$platform-dev" "$platform-dev" "user-$platform-release" "$platform-release"; do
    if [ -f "build/$preset/CMakeCache.txt" ]; then
        exec cfg format --staged --build "build/$preset" --require qml
    fi
done

exec cfg format --staged --require qml
