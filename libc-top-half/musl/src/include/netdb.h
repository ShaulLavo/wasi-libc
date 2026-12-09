#ifndef NETDB_H
#define NETDB_H

#include "../../include/netdb.h"

#ifdef __waffle_relocatable_object
// Waffle: wasm-ld -r rejects a thread-local access to a symbol the object does
// not define, so code linked into a relocatable object reaches libc.a's h_errno
// through its accessor.
int *__h_errno_location(void);
#undef h_errno
#define h_errno (*__h_errno_location())
#endif

#endif
