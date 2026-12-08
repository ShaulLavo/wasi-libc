// Waffle's SIGABRT implementation for abort().
//
// Kept in its own archive member so Waffle commands (waffle-command-cwd.o) and
// fork-profile binaries (waffle-fork.o) can resolve abort()'s weak hook without
// pulling waffle-signal.o or the exported __waffle_signal_dispatch thunk.

#include <signal.h>
#include <stdint.h>
#include <wasi/waffle_fork.h>

#define WAFFLE_IMPORT(name) \
  __attribute__((__import_module__("runtime_proc"), __import_name__(#name)))

WAFFLE_IMPORT(signal) int __waffle_runtime_signal(int signal, int mode);
WAFFLE_IMPORT(signal_mask)
int __waffle_runtime_signal_mask(int how, const uint64_t *set, uint64_t *old);

__attribute__((__weak__, __visibility__("hidden"))) extern void
__waffle_signal_reset_abort(void);

static int check_fork_landing(int rc) {
  if (rc > 0 && __waffle_fork_longjmp) __waffle_fork_longjmp();
  return rc;
}

// As musl's abort.c: raise SIGABRT (the host dispatches any installed handler
// synchronously); if a handler returned or SIGABRT was blocked or ignored,
// block every signal, restore SIGABRT's default in both libc and the kernel,
// raise it again and unblock it.
void __waffle_abort(void) {
  check_fork_landing(__waffle_runtime_signal(SIGABRT, 3));
  uint64_t all = ~UINT64_C(0);
  uint64_t abrt = UINT64_C(1) << (SIGABRT - 1);
  check_fork_landing(__waffle_runtime_signal_mask(SIG_BLOCK, &all, 0));
  if (__waffle_signal_reset_abort) __waffle_signal_reset_abort();
  check_fork_landing(__waffle_runtime_signal(SIGABRT, 0));
  check_fork_landing(__waffle_runtime_signal(SIGABRT, 3));
  check_fork_landing(__waffle_runtime_signal_mask(SIG_UNBLOCK, &abrt, 0));
}
