// Waffle's opt-in Phase 1 C fork-to-exec profile over runtime_proc.fork_{begin,exit,restore}.
// Compiled at -O2 with exnref SjLj (-mllvm -wasm-enable-sjlj -mllvm -wasm-use-legacy-eh=false
// -fno-lto) so __waffle_fork's landing path allocates no shadow stack frame.
#include <wasi/api.h>
#if !defined(__wasip1__)
#error "waffle-fork.c is only built for WASI preview 1"
#endif
#if !defined(__wasm_exception_handling__) || !defined(__WASM_EXCEPTIONS__)
#error "waffle-fork.c requires exnref SjLj compilation flags"
#endif

#include <errno.h>
#include <setjmp.h>
#include <stdint.h>
#include <sys/types.h>
#define __WAFFLE_FORK_HOOKS_DEFINED
#include <wasi/waffle_fork.h>
#include <wasi/waffle_signal_modes.h>

#define RUNTIME_PROC(name) \
  __attribute__((__import_module__("runtime_proc"), __import_name__(name)))

RUNTIME_PROC("fork_begin") extern int32_t __waffle_rp_fork_begin(void);
RUNTIME_PROC("fork_exit") extern int32_t __waffle_rp_fork_exit(int32_t code);
RUNTIME_PROC("fork_restore") extern int32_t __waffle_rp_fork_restore(void);
RUNTIME_PROC("signal") extern int32_t __waffle_rp_signal(int32_t signal, int32_t mode);

// Pull libc's signal abort hook so a fork-profile command calling abort() in
// parent or child mode ends with SIGABRT rather than trapping.
extern void __waffle_abort(void);
__attribute__((__visibility__("hidden"))) void (*const __waffle_fork_abort_link)(void) =
    __waffle_abort;

jmp_buf __waffle_fork_jb[2];
int __waffle_fork_jb_free;
static int __waffle_in_fork_child;

// Single-call fork entry/landing helper invoked by the <unistd.h> fork() macro.
// When landed != 0, fork_restore() copies the parent linear-memory snapshot back
// (restoring __waffle_fork_jb_free and __waffle_in_fork_child automatically) and
// returns the child PID as a Wasm value without reading linear memory.
// When landed == 0, __waffle_fork_jb_free flips only after fork_begin() succeeds
// so a nested fork() in child mode runs setjmp on the spare buffer and receives
// -EAGAIN without touching the live checkpoint.
pid_t __waffle_fork(int landed) {
  if (landed)
    return __waffle_rp_fork_restore();
  int32_t rc = __waffle_rp_fork_begin();
  if (rc < 0) {
    errno = -rc;
    return -1;
  }
  __waffle_fork_jb_free ^= 1;
  __waffle_in_fork_child = 1;
  return 0;
}

_Noreturn void __waffle_fork_longjmp(void) {
  longjmp(__waffle_fork_jb[__waffle_fork_jb_free ^ 1], 1);
}

void __waffle_fork_try_exit(int status) {
  if (!__waffle_fork_is_child())
    return;
  int32_t rc = __waffle_rp_fork_exit(status & 0xff);
  if (rc > 0)
    __waffle_fork_longjmp();
  __builtin_trap();
}

int __waffle_fork_is_child(void) {
  return __waffle_in_fork_child;
}

void __waffle_fork_check_pipe_landing(int err) {
  if (err == EPIPE && __waffle_in_fork_child &&
      __waffle_rp_signal(0, RP_SIGNAL_CHECK_FATAL) > 0)
    __waffle_fork_longjmp();
}
