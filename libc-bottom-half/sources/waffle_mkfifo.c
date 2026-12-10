// Waffle: mkfifo, mkfifoat, mknod and mknodat's FIFO case over the Waffle
// profile's runtime_fs.path_mkfifo hook.
//
// The import creates FIFOs only. mknod of any other file type fails the way an
// unprivileged POSIX caller's does: EPERM for a known type, EINVAL for bits
// that name no type. A plain link has no hook, imports nothing, and mkfifo
// fails with ENOSYS.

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

int __waffle_mknod_type_error(mode_t mode) {
  switch (mode & S_IFMT) {
  case S_IFIFO:
    return 0;
  case 0:
  case S_IFREG:
  case S_IFDIR:
  case S_IFCHR:
  case S_IFBLK:
  case S_IFSOCK:
    return EPERM;
  default:
    return EINVAL;
  }
}
