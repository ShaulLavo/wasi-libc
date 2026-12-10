// fork() for Waffle's opt-in continuation profile (waffle-continuation-fork.o).
//
// The program is built with -D_WAFFLE_CONTINUATION_FORK and post-processed by
// the wafflify pass, which replaces the wafflify.suspend import below with a
// generated function. The pass captures the call stack into the arena and
// returns from _start; the runtime copies the image into a child instance and
// rewinds both instances back into this function, where wafflify.suspend
// returns WAFFLIFY_RESUMED in each. A module that still imports wafflify.* is
// refused by the runtime loader, so this object is only usable after the pass.
//
// fork() makes three runtime calls, in order:
// 1. runtime_proc.fork_reserve() admits and stages the fork, returning 0 or
//    -errno. Its restart class is NOINTR: when a deliverable signal is pending
//    the runtime runs the handlers and retries inside the call, before the
//    signal deferral below opens, so libc sees one call and one pair of
//    prepare and parent handler passes.
// 2. wafflify.suspend(arena, len) captures and later resumes.
// 3. runtime_proc.fork_resume() returns 0 in the child, or the child's PID or
//    -errno in the parent.

// <unistd.h> declares fork() only in the continuation profile; the declaration
// is checked against the definition below.
#define _WAFFLE_CONTINUATION_FORK
#include <wasi/api.h>
#if !defined(__wasip1__)
#error "waffle-continuation-fork.c is only built for WASI preview 1"
#endif

#include <errno.h>
#include <stdint.h>
#include <unistd.h>
#include <wasi/waffle_signal_modes.h>

#include "libc.h"

#define RUNTIME_PROC(name) \
  __attribute__((__import_module__("runtime_proc"), __import_name__(name)))

RUNTIME_PROC("fork_reserve") extern int32_t __waffle_rp_fork_reserve(void);
RUNTIME_PROC("fork_resume") extern int32_t __waffle_rp_fork_resume(void);
RUNTIME_PROC("signal") extern int32_t __waffle_rp_signal(int32_t signal, int32_t mode);

// Build-time intrinsic; the wafflify pass replaces it. It returns to libc only
// when the stack has been rewound.
__attribute__((__import_module__("wafflify"), __import_name__("suspend")))
extern int32_t __wafflify_suspend(int32_t arena, int32_t len);

#define WAFFLIFY_RESUMED 1

// The arena is a zeroed static buffer, so nothing is allocated between the
// prepare handlers and the capture. libc never reads or writes it: the pass
// writes its header, chunk headers and records. Test builds of this object may
// set __WAFFLE_TEST_FORK_ARENA_BYTES to exercise the pass's chunk growth; the
// shipped object always uses 64 KiB.
#ifdef __WAFFLE_TEST_FORK_ARENA_BYTES
#define WAFFLE_FORK_ARENA_BYTES __WAFFLE_TEST_FORK_ARENA_BYTES
#else
#define WAFFLE_FORK_ARENA_BYTES (64 * 1024)
#endif
#define WAFFLE_FORK_ARENA_ALIGN 16
// The pass's 32-byte arena header and the first 16-byte chunk header.
#define WAFFLE_FORK_ARENA_HEADERS_BYTES 48

_Static_assert(WAFFLE_FORK_ARENA_BYTES % WAFFLE_FORK_ARENA_ALIGN == 0,
               "the fork arena size must be a multiple of its alignment");
_Static_assert(WAFFLE_FORK_ARENA_BYTES > WAFFLE_FORK_ARENA_HEADERS_BYTES,
               "the fork arena must hold the pass's headers and a record");

__attribute__((__visibility__("hidden"), __aligned__(WAFFLE_FORK_ARENA_ALIGN)))
uint8_t __waffle_fork_arena[WAFFLE_FORK_ARENA_BYTES];

static pid_t fail(int32_t rc) {
  errno = -rc;
  return -1;
}

pid_t fork(void) {
  const struct __atfork_funcs *handlers = __fork_prepare();

  int32_t rc = __waffle_rp_fork_reserve();
  if (rc < 0) {
    // A refusal still pairs the prepare handlers that ran with the parent
    // handlers. No deferral was opened.
    __fork_unlock();
    __fork_complete(handlers, 0);
    return fail(rc);
  }

  // The deferral is opened here rather than through waffle-signal.c's helper
  // so no function entry (an interrupt checkpoint that may dispatch) sits
  // between the admission and the deferral. The child instance starts with
  // this deferral open once, so both branches close it below.
  __waffle_rp_signal(0, RP_SIGNAL_CRITICAL_ENTER);
  if (__wafflify_suspend((int32_t)(uintptr_t)__waffle_fork_arena,
                         (int32_t)sizeof __waffle_fork_arena) != WAFFLIFY_RESUMED)
    __builtin_trap();
  rc = __waffle_rp_fork_resume();

  // Callback-free bookkeeping, then the deferral ends: pending handled signals
  // are dispatched before any parent or child handler runs.
  __fork_unlock();
  (void)__waffle_rp_signal(0, RP_SIGNAL_CRITICAL_EXIT_DISPATCH);

  __fork_complete(handlers, rc == 0);
  if (rc < 0)
    return fail(rc);
  return rc;
}
