#!/bin/sh
# Prints the app version, e.g. 1.0.3. The first two numbers come from the
# VERSION file (edit it for a major update). The last counts the commits that
# changed the app, plus one while there are uncommitted changes to it, so it
# goes up by itself with every update.
cd "$(dirname "$0")" || exit 1
base=$(cat VERSION)
paths="src packaging Makefile VERSION"
n=0
if [ -e .git ] && command -v git >/dev/null 2>&1; then
    n=$(git rev-list --count HEAD -- $paths)
    [ -n "$(git status --porcelain -- $paths)" ] && n=$((n + 1))
fi
echo "$base.$n"
