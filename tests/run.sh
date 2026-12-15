#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
testdir=$(mktemp -d)
trap 'rm -f "$testdir/keymap-test"; rmdir "$testdir"' EXIT
"${CC:-cc}" -std=c11 -Wall -Wextra -Werror -Itests/host -Ifirmware/mcmacro04/src \
  tests/keymap.c firmware/mcmacro04/src/keymap.c -o "$testdir/keymap-test"
"$testdir/keymap-test"
node --test tests/feature-reports.test.mjs
