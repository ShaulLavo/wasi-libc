// Signal dispositions, the signal mask and handler dispatch over Waffle's kernel.
//
// The kernel owns each signal's disposition, its pending delivery and whether the process
// mask blocks it; sigaction reads the disposition back from it, so one inherited across exec
// is reported. libc keeps only the handler data, since the kernel cannot call into the image:
// it dequeues deliverable handled signals through `runtime_proc.signal(0, 0)` and runs them
// before sigprocmask, pthread_sigmask, raise, self-kill, and EINTR I/O calls return.
// WebAssembly has no preemption, so an asynchronous signal reaches a handler only at those calls.
// The mask is per process; images that call these functions are single-threaded.

#include <errno.h>
#include <signal.h>
#include <stdint.h>
#include <string.h>
#include <wasi/waffle_fork.h>

#define WAFFLE_IMPORT(name) \
  __attribute__((__import_module__("runtime_proc"), __import_name__(#name)))

// mode 0 default, 1 ignore, 2 handle, 3 raise, 5 read the disposition (0, 1 or 2);
// signal(0, 0) dequeues a handled delivery.
WAFFLE_IMPORT(signal) int __waffle_runtime_signal(int signal, int mode);
// sigprocmask over 64-bit sets, bit `signal - 1`; a null set only reads the mask.
WAFFLE_IMPORT(signal_mask)
int __waffle_runtime_signal_mask(int how, const uint64_t *set, uint64_t *old);
// The signals that are both blocked and pending.
WAFFLE_IMPORT(signal_pending) int __waffle_runtime_signal_pending(uint64_t *set);

__attribute__((__visibility__("hidden"))) int __sigaction(int, const struct sigaction *,
                                                          struct sigaction *);

static struct sigaction actions[_NSIG];

// Function pointer 1 is valid on wasm, so SIG_IGN and SIG_ERR name these instead. Neither is
// ever called as a handler.
void __SIG_IGN(int sig) { (void)sig; }
void __SIG_ERR(int sig) {
  (void)sig;
  __builtin_trap();
}

static int fail(int result) {
  if (result >= 0) return result;
  errno = -result;
  return -1;
}

// Child-mode terminal signal/mask imports return +1 to latch a pending parent landing.
// Every terminal-capable raw import routes through this helper before any further import.
static int check_fork_landing(int rc) {
  if (rc > 0 && __waffle_fork_longjmp) __waffle_fork_longjmp();
  return rc;
}

static int valid_signal(int sig) {
  return sig >= 1 && sig < _NSIG && (sig < 32 || sig > 33);
}

static uint64_t low_bits(const sigset_t *set) {
  uint64_t bits;
  memcpy(&bits, set, sizeof bits);
  return bits;
}

static void store_bits(sigset_t *set, uint64_t bits) {
  memset(set, 0, sizeof *set);
  memcpy(set, &bits, sizeof bits);
}

static int kernel_mode(void (*handler)(int)) {
  if (handler == SIG_DFL) return 0;
  if (handler == SIG_IGN) return 1;
  return 2;
}

static void run_handler(int sig) {
  struct sigaction action = actions[sig];
  if (action.sa_handler == SIG_DFL || action.sa_handler == SIG_IGN) return;
  uint64_t block = low_bits(&action.sa_mask);
  if (!(action.sa_flags & SA_NODEFER)) block |= UINT64_C(1) << (sig - 1);
  uint64_t old;
  check_fork_landing(__waffle_runtime_signal_mask(SIG_BLOCK, &block, &old));
  // Reset only once the handler mask holds: another delivery of this signal that arrived after
  // the dequeue then stays pending until the mask is restored, instead of ending the process
  // before this handler runs.
  if (action.sa_flags & SA_RESETHAND) {
    actions[sig].sa_handler = SIG_DFL;
    actions[sig].sa_flags &= ~SA_SIGINFO;
    check_fork_landing(__waffle_runtime_signal(sig, 0));
  }
  if (action.sa_flags & SA_SIGINFO) {
    siginfo_t info;
    memset(&info, 0, sizeof info);
    info.si_signo = sig;
    info.si_code = SI_USER;
    action.sa_sigaction(sig, &info, 0);
  } else {
    action.sa_handler(sig);
  }
  // Restoring the mask may unblock a pending terminating signal, which ends the process here.
  check_fork_landing(__waffle_runtime_signal_mask(SIG_SETMASK, &old, 0));
}

// Run every handled signal that is pending and not blocked. Exported hidden so
// waffle-process.c:kill() can dispatch deliverable handled signals on self-kill.
__attribute__((__visibility__("hidden"))) void __waffle_signal_dispatch(void) {
  for (int sig; (sig = __waffle_runtime_signal(0, 0)) > 0;) run_handler(sig);
}

int __sigaction(int sig, const struct sigaction *restrict sa, struct sigaction *restrict old) {
  if (!valid_signal(sig) || (sa && (sig == SIGKILL || sig == SIGSTOP))) {
    errno = EINVAL;
    return -1;
  }
  struct sigaction previous = actions[sig];
  int disposition = __waffle_runtime_signal(sig, 5);
  if (disposition < 0) return fail(disposition);
  // A disposition this image did not install, such as one inherited across exec, has no
  // handler data here.
  if (disposition != kernel_mode(previous.sa_handler)) {
    memset(&previous, 0, sizeof previous);
    previous.sa_handler = disposition == 1 ? SIG_IGN : SIG_DFL;
  }
  if (sa) {
    actions[sig] = *sa;
    int result = check_fork_landing(__waffle_runtime_signal(sig, kernel_mode(sa->sa_handler)));
    if (result < 0) {
      actions[sig] = previous;
      return fail(result);
    }
  }
  if (old) *old = previous;
  return 0;
}

extern __typeof(__sigaction) sigaction __attribute__((__weak__, __alias__("__sigaction")));

int pthread_sigmask(int how, const sigset_t *restrict set, sigset_t *restrict old) {
  if (set && how != SIG_BLOCK && how != SIG_UNBLOCK && how != SIG_SETMASK) return EINVAL;
  uint64_t bits = set ? low_bits(set) : 0, previous;
  int result = check_fork_landing(__waffle_runtime_signal_mask(how, set ? &bits : 0, &previous));
  if (result < 0) return -result;
  if (old) store_bits(old, previous);
  // Deliver every handled signal this change unblocked before returning.
  __waffle_signal_dispatch();
  return 0;
}

int sigpending(sigset_t *set) {
  uint64_t bits;
  int result = __waffle_runtime_signal_pending(&bits);
  if (result < 0) return fail(result);
  store_bits(set, bits);
  return 0;
}

int raise(int sig) {
  if (!valid_signal(sig)) {
    errno = EINVAL;
    return -1;
  }
  // A terminating default ends the process inside the call. A handled signal runs here.
  int result = check_fork_landing(__waffle_runtime_signal(sig, 3));
  if (result < 0) return fail(result);
  __waffle_signal_dispatch();
  return 0;
}

// abort() calls this when the program is a Waffle command, whose waffle-command-cwd.o references
// it, or links any signal call; otherwise abort traps. As musl's
// abort.c: raise SIGABRT, then, if a handler returned or SIGABRT was blocked or ignored,
// block every signal, restore SIGABRT's default, raise it again and unblock it.
void __waffle_abort(void) {
  raise(SIGABRT);
  uint64_t all = ~UINT64_C(0), abrt = UINT64_C(1) << (SIGABRT - 1);
  check_fork_landing(__waffle_runtime_signal_mask(SIG_BLOCK, &all, 0));
  actions[SIGABRT].sa_handler = SIG_DFL;
  check_fork_landing(__waffle_runtime_signal(SIGABRT, 0));
  check_fork_landing(__waffle_runtime_signal(SIGABRT, 3));
  check_fork_landing(__waffle_runtime_signal_mask(SIG_UNBLOCK, &abrt, 0));
}
