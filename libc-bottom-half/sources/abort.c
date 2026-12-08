#include <stdlib.h>

// Defined with the signal calls in waffle-signal.c. A Waffle command, which links
// waffle-command-cwd.o, and any program that links a signal call get abort's SIGABRT semantics.
// A stock link of neither keeps no runtime_proc import, and abort traps.
extern void __waffle_abort(void) __attribute__((__weak__));

void abort(void) {
  if (__waffle_abort) __waffle_abort();
  // wasm has no other way to halt the program.
  __builtin_trap();
}
