// Waffle: the one h_errno definition on WASI Preview 1.
//
// <netdb.h> declares h_errno as `extern _Thread_local int` on Preview 1, so
// each thread has its own. herror() in libc.a reads it. The resolver in
// waffle-sockets.o writes it through __h_errno_location(), because wasm-ld -r
// cannot relocate a thread-local access to a symbol defined outside the
// object. musl's own h_errno.c defines a plain int, which does not match the
// declaration.

#include <netdb.h>

_Thread_local int h_errno;

int *__h_errno_location(void) { return &h_errno; }
