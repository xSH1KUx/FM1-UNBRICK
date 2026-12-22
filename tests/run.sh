#!/bin/sh
# Hardware-free checks from a source checkout, with artifacts in a scratch directory.
set -eu
cd "$(dirname "$0")/.."
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
trap 'exit 1' HUP INT TERM
ulimit -c 0

test_sketch() {
    echo "Sketch simulation ($1)"
    shift
    "${CXX:-g++}" -std=c++11 -Wall -Wextra -Werror -DARDUINO_ARCH_ESP8266 \
        -Itests -I. "$@" tests/test.cpp -o "$work/sketch"
    "$work/sketch"
}

test_sketch digitalRead
test_sketch GPI -DTEST_GPI
python3 -B -m unittest discover -s tests -p 'test_*.py' -v
