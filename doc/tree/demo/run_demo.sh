#!/bin/sh
# Runnable end-to-end demo for the tree CLI / persistent store (round 18).
#
# Usage:
#   sh doc/tree/demo/run_demo.sh                  # builds tree_cli, then runs
#   TREE_CLI=/path/to/tree_cli sh doc/tree/demo/run_demo.sh   # use existing binary
#
# The stdout transcript must match doc/tree/demo/expected_output.txt byte for
# byte (checked by ai/tree-class/validation/demo_check.py).  Build messages go
# to stderr; files are created in a temporary directory that is removed on exit.
set -u

SCRIPT_DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
ROOT="$(CDPATH= cd -- "$SCRIPT_DIR/../../.." && pwd)"
CLI="${TREE_CLI:-}"
COUNT=0

if [ -z "$CLI" ]; then
	OUT_DIR="${TREE_DEMO_OUT:-/tmp/iwant_tree_validation}"
	mkdir -p "$OUT_DIR" 2>/dev/null || {
		echo "tree demo: cannot create $OUT_DIR" >&2
		exit 2
	}
	CLI="$OUT_DIR/tree_cli"
	CXX="${CXX:-}"
	if [ -z "$CXX" ]; then
		if command -v g++ >/dev/null 2>&1; then CXX=g++; elif command -v clang++ >/dev/null 2>&1; then CXX=clang++; fi
	fi
	if [ -z "$CXX" ]; then
		echo "tree demo: no C++ compiler (set CXX or TREE_CLI)" >&2
		exit 2
	fi
	SHADOW="${TREE_SHADOW:-/tmp/iwant_tree_incroot}"
	if [ ! -d "$SHADOW" ]; then
		mkdir -p "$SHADOW" || exit 2
		for d in "$ROOT"/src/*; do
			name="$(basename "$d")"
			[ "$name" = "debug" ] && continue
			ln -s "$d" "$SHADOW/$name" 2>/dev/null
		done
	fi
	echo "tree demo: building tree_cli with $CXX ..." >&2
	if ! "$CXX" -std=gnu++11 -O1 -g -Wall -Wextra -Werror -Wno-unused-parameter \
		-DLINUX_OS=1 -DWINDOWS_OS=0 -DWHERE_I='((void)0)' \
		-I "$ROOT/ai/iwant-class/validation/stub" -I "$SHADOW" -I "$ROOT/src/tree" \
		-o "$CLI" "$ROOT/ai/tree-class/validation/cli_main.cpp" \
		"$ROOT/ai/iwant-class/validation/stub_impl.cpp" "$ROOT"/src/tree/*.cpp >&2; then
		echo "tree demo: build failed" >&2
		exit 2
	fi
fi

WORK="$(mktemp -d "${TMPDIR:-/tmp}/iwant_tree_demo.XXXXXX")" || exit 2
trap 'rm -rf "$WORK"' EXIT INT TERM
cd "$WORK" || exit 2

show_cmd() {
	printf '$ tree_cli'
	for a in "$@"; do
		case "$a" in
			"") printf ' ""' ;;
			*" "*) printf ' "%s"' "$a" ;;
			*) printf ' %s' "$a" ;;
		esac
	done
	printf '\n'
}

run() {
	show_cmd "$@"
	"$CLI" "$@"
	rc=$?
	COUNT=$((COUNT + 1))
	if [ "$rc" -ne 0 ]; then
		echo "tree demo: UNEXPECTED FAILURE rc=$rc" >&2
		exit 1
	fi
}

run_fail() {
	show_cmd "$@"
	"$CLI" "$@"
	rc=$?
	COUNT=$((COUNT + 1))
	if [ "$rc" -eq 0 ]; then
		echo "tree demo: UNEXPECTED SUCCESS" >&2
		exit 1
	fi
}

# ---- build a persistent forest and query it ----
run init --file tree.db
run add-root 10 "root one" --file tree.db
run add-root 20 "root two" --file tree.db
run add-root 30 "" 3 -4 --file tree.db
run add-child 1 40 "child A" --file tree.db
run add-child 1 50 "child B" --file tree.db
run add-child 4 60 "leaf" --file tree.db
run add-child 4 70 "leaf two" --file tree.db
run get 6 --file tree.db
run roots --file tree.db
run children 1 --file tree.db
run children 4 --file tree.db
run path 6 --file tree.db
run subtree 1 --file tree.db
run depth 6 --file tree.db
run parent 6 --file tree.db
run find-label "leaf" --file tree.db
run find-value 70 --file tree.db
run count --file tree.db
run validate --file tree.db

# ---- algorithm actions over the database ----
run lca 6 7 --file tree.db
run lca 6 5 --file tree.db
run distance 6 5 --file tree.db
run path-stats 6 5 --file tree.db

# ---- updates, moves, errors, recursive removal ----
run_fail move 4 6 --file tree.db
run move 5 4 --file tree.db
run children 4 --file tree.db
run path 5 --file tree.db
run update 4 41 "renamed" 5 -6 --file tree.db
run get 4 --file tree.db
run set-value 5 51 --file tree.db
run set-label 5 "label B" --file tree.db
run get 5 --file tree.db
run find-label renamed --file tree.db
run find-label "child A" --file tree.db
run_fail remove 4 --file tree.db
run remove 4 --recursive --file tree.db
run count --file tree.db
run roots --file tree.db
run_fail get 6 --file tree.db
run validate --file tree.db
run dump --file tree.db

# ---- tree-db export/import and tree-codec bridge ----
run export exported.db --file tree.db
run import exported.db --file imported.db
run count --file imported.db
run to-codec out.tree --file tree.db
run from-codec out.tree --file restored.db
run count --file restored.db
run roots --file restored.db
run get 3 --file restored.db
run validate --file restored.db

# ---- payload round-trip: tree-db/2 + tree-codec/2 (G8/G17) ----
run init --file pay.db
run add-root 1 root --file pay.db
run add-child 1 2 child --file pay.db
run add-child 1 3 uchild --file pay.db
run set-payload 1 i64 42 --file pay.db
run set-payload 2 custom.point 312c32 --file pay.db
run set-payload 3 udata.int 2:9 --file pay.db
run get-payload 1 --file pay.db
run get-payload 2 --file pay.db
run get-payload 3 --file pay.db
run find-payload i64 42 --file pay.db
run find-payload custom.point 312c32 --file pay.db
run find-payload udata.int 2:9 --file pay.db
run set-payload 1 u64 42 --file pay.db
run find-payload i64 42 --file pay.db
run set-payload 1 i64 42 --file pay.db
run clear-payload 3 --file pay.db
run get-payload 3 --file pay.db
run find-payload none - --file pay.db
run set-payload 3 udata.int 2:9 --file pay.db
run_fail set-payload 1 custom.unknown 312c32 --file pay.db
run_fail get-payload 99 --file pay.db
run count --file pay.db
run validate --file pay.db
run dump --file pay.db
run export pay.db.bin --file pay.db
run import pay.db.bin --file pay2.db
run get-payload 2 --file pay2.db
run get-payload 3 --file pay2.db
run to-codec pay.tree --file pay.db
run from-codec pay.tree --file pay3.db
run get-payload 1 --file pay3.db
run get-payload 2 --file pay3.db
run get-payload 3 --file pay3.db
run find-payload udata.int 2:9 --file pay3.db
run validate --file pay3.db

# ---- built-in deterministic showcase ----
run demo

printf 'tree demo: PASS commands=%d\n' "$COUNT"
