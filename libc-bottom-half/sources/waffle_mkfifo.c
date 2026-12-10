// Waffle: FIFO creation over the Waffle profile's runtime_fs.path_mkfifo hook.
// mkfifo (posix.c) and mkfifoat, mknod and mknodat (at_fdcwd.c) end here. A
// plain link has no hook, imports nothing, and fails with ENOSYS.

#include <errno.h>
#include <sys/stat.h>
#include <wasi/api.h>
#include <wasi/waffle_posix.h>

int __waffle_nocwd_mkfifoat(int dirfd, const char *path, mode_t mode) {
  __wasi_errno_t error = __WASI_ERRNO_NOSYS;
  if (__waffle_path_mkfifo_hook)
    error = __waffle_path_mkfifo_hook(dirfd, path, mode & 07777);
  if (error == 0)
    return 0;
  errno = error;
  return -1;
}
