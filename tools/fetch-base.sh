#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
rev=$(cat base.lock)
if [ ! -e base ]; then
    git clone --no-checkout https://github.com/charlesvestal/fm1-base.git base
fi
if [ "$(git -C base rev-parse HEAD)" != "$rev" ] || [ ! -f base/tools/build.py ]; then
    git -C base checkout --detach "$rev"
fi
git -C base submodule update --init --recursive
