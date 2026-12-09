#!/usr/bin/env bash
set -euo pipefail

# Link-closure proofs for a built Waffle sysroot.
# Usage: check-sysroot-closure.sh SYSROOT_DIR [wasm32-wasip1|wasm32-wasip1-threads]
#
# 1. Every member of every archive, and every opt-in waffle-*.o object, links against the
#    sysroot alone. --no-gc-sections makes wasm-ld report undefined symbols in code the program
#    never calls, which an ordinary link drops, so an archive member that needs an opt-in object
#    fails here instead of in the first program that calls it.
# 2. Every function a public header declares is defined somewhere in the sysroot. Build systems
#    probe for functions by compiling against the headers alone (CPython's PY_CHECK_FUNC, for
#    one), so a declaration without a definition turns into a link error in the program.
#    Upstream wasi-libc already declares some functions it never defines; those are listed in
#    scripts/declared-undefined/<target>.txt. The list only shrinks: a new gap fails, and so
#    does a listed name that is now defined.

readonly sysroot=${1:?Usage: check-sysroot-closure.sh SYSROOT_DIR [TARGET]}
readonly target=${2:-wasm32-wasip1}
readonly sdk=${WASI_SDK_PATH:-/work/cache/wasi-sdk-34.0-x86_64-linux}
readonly clang="$sdk/bin/clang"
readonly nm="$sdk/bin/llvm-nm"
readonly libdir="$sysroot/lib/$target"
readonly includedir="$sysroot/include/$target"
readonly baseline="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/declared-undefined/$target.txt"

if [[ -n "${WASI_LIBC_SCRATCH_ROOT:-}" ]]; then
  readonly scratch=$WASI_LIBC_SCRATCH_ROOT
elif [[ -d /work/tmp && -w /work/tmp ]]; then
  readonly scratch=/work/tmp
else
  readonly scratch=${TMPDIR:-/tmp}
fi

readonly work=$(mktemp -d "$scratch/waffle-sysroot-closure-XXXXXX")
trap 'rm -rf -- "$work"' EXIT

link_flags=(--target="$target" --sysroot="$sysroot" -Wl,--no-gc-sections
  -Wl,-mllvm,-wasm-enable-sjlj -Wl,-mllvm,-wasm-use-legacy-eh=false)
if [[ "$target" == *-threads ]]; then
  link_flags+=(-pthread)
fi

printf 'int main(void) { return 0; }\n' > "$work/main.c"
failed=0

for archive in "$libdir"/*.a; do
  if ! "$clang" "${link_flags[@]}" "$work/main.c" \
    -Wl,--whole-archive "$archive" -Wl,--no-whole-archive \
    -o "$work/archive.wasm" 2> "$work/link.err"; then
    echo "FAIL: $(basename "$archive") does not link on its own:" >&2
    grep -v '^>>>' "$work/link.err" >&2
    failed=1
  fi
done

# waffle-fork.o needs waffle-process.o, as wasiBuildConfiguration's fork profile links them.
for objects in waffle-command-cwd.o waffle-locks.o waffle-process.o waffle-sockets.o \
  "waffle-process.o waffle-fork.o"; do
  inputs=()
  for object in $objects; do
    inputs+=("$libdir/$object")
  done
  if ! "$clang" "${link_flags[@]}" "$work/main.c" "${inputs[@]}" -lsetjmp \
    -o "$work/object.wasm" 2> "$work/link.err"; then
    echo "FAIL: $objects does not link against the sysroot:" >&2
    grep -v '^>>>' "$work/link.err" >&2
    failed=1
  fi
done

(cd "$includedir" && find . -name '*.h' -not -path './bits/*' | sed 's|^\./||' | LC_ALL=C sort |
  sed 's/.*/#include <&>/') > "$work/all-headers.c"
"$clang" --target="$target" --sysroot="$sysroot" -D_GNU_SOURCE -D_ALL_SOURCE \
  -D_WASI_EMULATED_MMAN -D_WASI_EMULATED_PROCESS_CLOCKS -D_WASI_EMULATED_SIGNAL \
  -D_WASI_EMULATED_GETPID -mllvm -wasm-enable-sjlj -Wno-#warnings \
  -Xclang -ast-dump=json -fsyntax-only "$work/all-headers.c" > "$work/ast.json"

for library in "$libdir"/*.a "$libdir"/*.o; do
  "$nm" --defined-only --extern-only --format=just-symbols "$library" 2>/dev/null
done | LC_ALL=C sort -u > "$work/defined.txt"

python3 - "$work/ast.json" "$work/defined.txt" "$baseline" <<'PY' || failed=1
import json
import sys

ast_path, defined_path, baseline_path = sys.argv[1:]
declared = set()
for node in json.load(open(ast_path)).get("inner", []):
    if node.get("kind") != "FunctionDecl" or node.get("isImplicit"):
        continue
    if node.get("storageClass") == "static" or node.get("inline"):
        continue
    if any(child.get("kind") == "CompoundStmt" for child in node.get("inner", [])):
        continue
    if node["name"].startswith("__builtin"):
        continue
    declared.add(node["name"])
defined = set(open(defined_path).read().split())
known = set(open(baseline_path).read().split())
missing = declared - defined
new = sorted(missing - known)
fixed = sorted(known - missing)
if new:
    print("FAIL: public headers declare functions the sysroot does not define:", file=sys.stderr)
    for name in new:
        print(f"  {name}", file=sys.stderr)
if fixed:
    print(f"FAIL: {baseline_path} lists names that are now defined or no longer declared;"
          " remove them:", file=sys.stderr)
    for name in fixed:
        print(f"  {name}", file=sys.stderr)
sys.exit(1 if new or fixed else 0)
PY

if [[ "$failed" != 0 ]]; then
  exit 1
fi
echo "Waffle sysroot link closure holds for $target."
