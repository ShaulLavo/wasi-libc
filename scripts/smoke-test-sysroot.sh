#!/usr/bin/env bash
set -euo pipefail

# Smoke-compile and import-isolation proofs for a built Waffle wasm32-wasip1 sysroot.
# Usage: smoke-test-sysroot.sh SYSROOT_DIR

readonly sysroot=${1:?Usage: smoke-test-sysroot.sh SYSROOT_DIR}
readonly sdk=${WASI_SDK_PATH:-/work/cache/wasi-sdk-34.0-x86_64-linux}
readonly clang="$sdk/bin/clang"
readonly objdump="$sdk/bin/llvm-objdump"
readonly libdir="$sysroot/lib/wasm32-wasip1"

if [[ -n "${WASI_LIBC_SCRATCH_ROOT:-}" ]]; then
  readonly scratch=$WASI_LIBC_SCRATCH_ROOT
elif [[ -d /work/tmp && -w /work/tmp ]]; then
  readonly scratch=/work/tmp
else
  readonly scratch=${TMPDIR:-/tmp}
fi

readonly work=$(mktemp -d "$scratch/waffle-sysroot-smoke-XXXXXX")
trap 'rm -rf -- "$work"' EXIT

inspect_wasm() {
  python3 - "$1" <<'PY'
import sys

data = open(sys.argv[1], "rb").read()
assert data[:8] == b"\x00asm\x01\x00\x00\x00", "invalid wasm header"
off = 8

def read_u32():
    global off
    val = 0
    shift = 0
    while True:
        b = data[off]
        off += 1
        val |= (b & 0x7F) << shift
        if not (b & 0x80):
            return val
        shift += 7

def read_str():
    global off
    n = read_u32()
    s = data[off:off + n].decode("utf-8")
    off += n
    return s

imports = []
exports = []
tag_count = 0
while off < len(data):
    sec_id = data[off]
    off += 1
    sec_len = read_u32()
    sec_end = off + sec_len
    if sec_id == 2:
        count = read_u32()
        for _ in range(count):
            mod = read_str()
            name = read_str()
            kind = data[off]
            off += 1
            if kind == 0:
                read_u32()
            elif kind == 1:
                off += 1
                flags = data[off]; off += 1
                read_u32()
                if flags & 1:
                    read_u32()
            elif kind == 2:
                flags = data[off]; off += 1
                read_u32()
                if flags & 1:
                    read_u32()
            elif kind == 3:
                off += 2
            elif kind == 4:
                off += 1
                read_u32()
            imports.append(f"{mod}.{name}")
    elif sec_id == 7:
        count = read_u32()
        for _ in range(count):
            name = read_str()
            kind = data[off]
            off += 1
            read_u32()
            exports.append(f"{kind}:{name}")
    elif sec_id == 13:
        tag_count = read_u32()
    off = sec_end

print(f"TAGS={tag_count}")
for imp in imports:
    print(f"IMPORT={imp}")
for exp in exports:
    print(f"EXPORT={exp}")
PY
}

# 1. Stock WASI guest: zero runtime_proc/runtime_fs/runtime_net imports, patched preopen scanner.
cat > "$work/stock.c" <<'EOF'
#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
int main(void) {
  int fd = open("/hello", O_RDONLY);
  if (fd >= 0) close(fd);
  puts("ok");
  return 0;
}
EOF
"$clang" --target=wasm32-wasip1 --sysroot="$sysroot" -O2 \
  -Wl,--max-memory=268435456 "$work/stock.c" -o "$work/stock.wasm"
stock_info=$(inspect_wasm "$work/stock.wasm")
if printf '%s\n' "$stock_info" | grep -E '^IMPORT=runtime_(proc|fs|net)\.'; then
  echo "FAIL: stock WASI guest unexpectedly imported runtime_*" >&2
  exit 1
fi
if ! "$objdump" --disassemble-symbols=__wasilibc_populate_preopens "$work/stock.wasm" | grep -q 'call'; then
  echo "FAIL: stock WASI guest missing __wasilibc_populate_preopens" >&2
  exit 1
fi
if ! printf '%s\n' "$stock_info" | grep -qx 'IMPORT=wasi_snapshot_preview1.fd_fdstat_get'; then
  echo "FAIL: stock WASI guest missing wasi_snapshot_preview1.fd_fdstat_get import" >&2
  exit 1
fi

# 2. Command-cwd guest: imports runtime_proc.cwd and calls __waffle_init_command_cwd from _start.
"$clang" --target=wasm32-wasip1 --sysroot="$sysroot" -O2 \
  -Wl,--max-memory=268435456 "$work/stock.c" "$libdir/waffle-command-cwd.o" \
  -o "$work/command-cwd.wasm"
cwd_info=$(inspect_wasm "$work/command-cwd.wasm")
if ! printf '%s\n' "$cwd_info" | grep -qx 'IMPORT=runtime_proc.cwd'; then
  echo "FAIL: command-cwd guest missing runtime_proc.cwd import" >&2
  exit 1
fi

# 3. Fork-profile guest: imports runtime_proc.fork_{begin,exit,restore} and uses exnref EH tag.
cat > "$work/fork.c" <<'EOF'
#include <unistd.h>
#include <sys/wait.h>
int main(void) {
  pid_t pid = fork();
  if (pid == 0) _exit(0);
  int st = 0;
  waitpid(pid, &st, 0);
  return 0;
}
EOF
"$clang" --target=wasm32-wasip1 --sysroot="$sysroot" -O2 \
  -D_WAFFLE_FORK_PROFILE \
  -mllvm -wasm-enable-sjlj -mllvm -wasm-use-legacy-eh=false \
  -Wl,--max-memory=268435456 \
  -Wl,-mllvm,-wasm-enable-sjlj -Wl,-mllvm,-wasm-use-legacy-eh=false \
  "$work/fork.c" "$libdir/waffle-command-cwd.o" "$libdir/waffle-process.o" "$libdir/waffle-fork.o" \
  -lsetjmp -o "$work/fork.wasm"
fork_info=$(inspect_wasm "$work/fork.wasm")
for fn in fork_begin fork_exit fork_restore; do
  if ! printf '%s\n' "$fork_info" | grep -qx "IMPORT=runtime_proc.$fn"; then
    echo "FAIL: fork-profile guest missing runtime_proc.$fn import" >&2
    exit 1
  fi
done
if ! printf '%s\n' "$fork_info" | grep -Eq '^TAGS=[1-9]'; then
  echo "FAIL: fork-profile guest missing Wasm exception tag" >&2
  exit 1
fi

# 4. Sockets guest: --gc-sections drops unused runtime_net imports; used socket() keeps runtime_net.socket.
"$clang" --target=wasm32-wasip1 --sysroot="$sysroot" -O2 \
  -Wl,--gc-sections -Wl,--max-memory=268435456 \
  "$work/stock.c" "$libdir/waffle-sockets.o" -o "$work/sockets-unused.wasm"
if inspect_wasm "$work/sockets-unused.wasm" | grep -q '^IMPORT=runtime_net\.'; then
  echo "FAIL: unused waffle-sockets.o leaked runtime_net imports under --gc-sections" >&2
  exit 1
fi

cat > "$work/sockets-used.c" <<'EOF'
#include <sys/socket.h>
#include <unistd.h>
int main(void) {
  int fd = socket(AF_INET, SOCK_STREAM, 0);
  if (fd >= 0) close(fd);
  return 0;
}
EOF
"$clang" --target=wasm32-wasip1 --sysroot="$sysroot" -O2 \
  -Wl,--gc-sections -Wl,--max-memory=268435456 \
  "$work/sockets-used.c" "$libdir/waffle-sockets.o" -o "$work/sockets-used.wasm"
if ! inspect_wasm "$work/sockets-used.wasm" | grep -qx 'IMPORT=runtime_net.socket'; then
  echo "FAIL: sockets guest missing runtime_net.socket import" >&2
  exit 1
fi

# 5. Signal dispatch export hygiene under --gc-sections:
#    - stock, abort-only, and raise-only guests must NOT export __waffle_signal_dispatch or import claim_signal;
#    - sigaction/sigsuspend guests MUST export __waffle_signal_dispatch and import claim_signal + sigsuspend.
cat > "$work/abort-only.c" <<'EOF'
#include <stdlib.h>
int main(void) { abort(); }
EOF
"$clang" --target=wasm32-wasip1 --sysroot="$sysroot" -O2 \
  -Wl,--gc-sections -Wl,--max-memory=268435456 \
  "$work/abort-only.c" "$libdir/waffle-command-cwd.o" -o "$work/abort-only.wasm"
abort_info=$(inspect_wasm "$work/abort-only.wasm")
if printf '%s\n' "$abort_info" | grep -q '^EXPORT=0:__waffle_signal_dispatch$'; then
  echo "FAIL: abort-only command unexpectedly exported __waffle_signal_dispatch" >&2
  exit 1
fi
if printf '%s\n' "$abort_info" | grep -q '^IMPORT=runtime_proc\.claim_signal$'; then
  echo "FAIL: abort-only command unexpectedly imported runtime_proc.claim_signal" >&2
  exit 1
fi

cat > "$work/raise-only.c" <<'EOF'
#include <signal.h>
int main(void) { return raise(SIGTERM); }
EOF
"$clang" --target=wasm32-wasip1 --sysroot="$sysroot" -O2 \
  -Wl,--gc-sections -Wl,--max-memory=268435456 \
  "$work/raise-only.c" -o "$work/raise-only.wasm"
raise_info=$(inspect_wasm "$work/raise-only.wasm")
if printf '%s\n' "$raise_info" | grep -q '^EXPORT=0:__waffle_signal_dispatch$'; then
  echo "FAIL: raise-only guest unexpectedly exported __waffle_signal_dispatch" >&2
  exit 1
fi
if printf '%s\n' "$raise_info" | grep -q '^IMPORT=runtime_proc\.claim_signal$'; then
  echo "FAIL: raise-only guest unexpectedly imported runtime_proc.claim_signal" >&2
  exit 1
fi

cat > "$work/sigaction-used.c" <<'EOF'
#include <signal.h>
#include <unistd.h>
static void on_sig(int s) { (void)s; }
int main(void) {
  struct sigaction sa = {0};
  sa.sa_handler = on_sig;
  sigaction(SIGUSR1, &sa, 0);
  sigset_t empty;
  sigemptyset(&empty);
  sigsuspend(&empty);
  return pause();
}
EOF
"$clang" --target=wasm32-wasip1 --sysroot="$sysroot" -O2 \
  -Wl,--gc-sections -Wl,--max-memory=268435456 \
  "$work/sigaction-used.c" -o "$work/sigaction-used.wasm"
sig_info=$(inspect_wasm "$work/sigaction-used.wasm")
if ! printf '%s\n' "$sig_info" | grep -qx 'EXPORT=0:__waffle_signal_dispatch'; then
  echo "FAIL: sigaction guest missing __waffle_signal_dispatch export" >&2
  exit 1
fi
for fn in signal signal_mask claim_signal sigsuspend; do
  if ! printf '%s\n' "$sig_info" | grep -qx "IMPORT=runtime_proc.$fn"; then
    echo "FAIL: sigaction/sigsuspend guest missing runtime_proc.$fn import" >&2
    exit 1
  fi
done

echo "All 5 Waffle sysroot smoke proofs passed."
