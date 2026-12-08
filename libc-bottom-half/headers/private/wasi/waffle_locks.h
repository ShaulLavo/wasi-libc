#ifndef __wasi_waffle_locks_h
#define __wasi_waffle_locks_h

#include <fcntl.h>

// Advisory locks that need Waffle's kernel. libc.a keeps stock WASI behaviour
// (ENOTSUP) as weak defaults; waffle-locks.o replaces them.

// fcntl F_GETLK, F_SETLK or F_SETLKW. Returns 0, or -1 with errno set.
int __waffle_fd_lock(int fd, int cmd, struct flock *lock);
// flock(2). Returns 0, or -1 with errno set.
int __waffle_flock(int fd, int operation);

#endif
