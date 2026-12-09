#ifndef ERRNO_H
#define ERRNO_H

#include "../../include/errno.h"

#ifdef __wasilibc_unmodified_upstream // Use alternate WASI libc headers
#ifdef __GNUC__
__attribute__((const))
#endif
hidden int *___errno_location(void);

#undef errno
#define errno (*___errno_location())
#else
// Use the WASI libc errno.
#ifdef __waffle_relocatable_object
// Waffle: wasm-ld -r rejects a thread-local access to a symbol the object does
// not define, so code linked into a relocatable object reaches libc.a's errno
// through its accessor.
#undef errno
#define errno (*__errno_location())
#endif
#endif

#endif
