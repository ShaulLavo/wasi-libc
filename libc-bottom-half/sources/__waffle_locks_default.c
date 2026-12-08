#include <errno.h>
#include <fcntl.h>
#include <wasi/api.h>
#include <wasi/waffle_locks.h>
#if defined(__wasip1__)
// Stock WASI has no advisory locks. As upstream wasi-libc does for fcntl,
// report ENOTSUP without importing runtime_fs.
__attribute__((__weak__)) int __waffle_fd_lock(int fd, int cmd,
                                               struct flock *lock) {
  (void)fd;
  (void)cmd;
  (void)lock;
  errno = ENOTSUP;
  return -1;
}

__attribute__((__weak__)) int __waffle_flock(int fd, int operation) {
  (void)fd;
  (void)operation;
  errno = ENOTSUP;
  return -1;
}
#endif
