#!/bin/sh
# Type-check every Lean proof and cross-check the Lean model against the C state machine.
# Needs `lake` (Lean 4, see lean/lean-toolchain) on PATH or in $LEAN_HOME/bin or /opt/lean/*/bin.
set -eu
cd "$(dirname "$0")/.."

if ! command -v lake >/dev/null 2>&1; then
    for d in "${LEAN_HOME:-}"/bin /opt/lean/*/bin "$HOME/.elan/bin"; do
        [ -x "$d/lake" ] && PATH="$d:$PATH" && break
    done
fi
command -v lake >/dev/null 2>&1 || { echo "SKIP: Lean 4 not installed (see docs/formal-verification.md)"; exit 0; }

if grep -rn "sorry" lean/MRAJG lean/Trace.lean; then echo "FAIL: 'sorry' found"; exit 1; fi
( cd lean && lake build )
echo "proofs: all theorems type-check"

make -s build/test_nav >/dev/null
steps=300000
c=$(build/test_nav "$steps" | grep "trace hash")
l=$( cd lean && lake exe trace "$steps" )
echo "C   : $c"
echo "Lean: $l"
[ "$c" = "$l" ] && echo "trace cross-check: C and Lean model agree on all transitions" || { echo "FAIL: traces differ"; exit 1; }
