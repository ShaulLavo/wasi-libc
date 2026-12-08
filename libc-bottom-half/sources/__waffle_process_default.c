#include <errno.h>
#include <fcntl.h>
#include <wasi/api.h>
#include <wasi/waffle_process.h>
#if defined(__wasip1__)
// Stock WASI has no exec. As upstream wasi-libc does, report every descriptor
// as close-on-exec and accept changes without importing runtime_proc.
__attribute__((__weak__)) int __waffle_fd_cloexec(int fd, int mode) {
  (void)fd;
  return mode == WAFFLE_CLOEXEC_QUERY ? FD_CLOEXEC : 0;
}

__attribute__((__weak__)) int __waffle_fd_dupfd(int fd, int minfd,
                                                int cloexec) {
  (void)fd;
  (void)minfd;
  (void)cloexec;
  errno = EINVAL;
  return -1;
}
#endif
