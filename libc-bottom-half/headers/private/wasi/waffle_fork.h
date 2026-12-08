#ifndef __wasi_waffle_fork_h
#define __wasi_waffle_fork_h

// Hooks for Waffle's opt-in Phase 1 fork-to-exec profile (waffle-fork.o).
// Weak declarations keep non-fork builds free of fork imports and libsetjmp.
#ifdef __WAFFLE_FORK_HOOKS_DEFINED
#define __WAFFLE_FORK_HOOK
#else
#define __WAFFLE_FORK_HOOK __attribute__((__weak__))
#endif

__WAFFLE_FORK_HOOK extern _Noreturn void __waffle_fork_longjmp(void);
__WAFFLE_FORK_HOOK extern void __waffle_fork_try_exit(int status);
__WAFFLE_FORK_HOOK extern int __waffle_fork_is_child(void);
__WAFFLE_FORK_HOOK extern void __waffle_fork_check_pipe_landing(int err);

#undef __WAFFLE_FORK_HOOK
#endif
