#ifndef __wasi_waffle_process_h
#define __wasi_waffle_process_h

// Descriptor operations that need Waffle's kernel. libc.a keeps stock WASI
// behaviour as weak defaults; waffle-process.o replaces them.
#define WAFFLE_CLOEXEC_CLEAR 0
#define WAFFLE_CLOEXEC_SET 1
#define WAFFLE_CLOEXEC_QUERY 2

// Sets, clears or queries the close-on-exec flag. Returns 0 or 1, or -1 with
// errno set.
int __waffle_fd_cloexec(int fd, int mode);
// F_DUPFD: the lowest free descriptor at or above minfd.
int __waffle_fd_dupfd(int fd, int minfd, int cloexec);

#endif
