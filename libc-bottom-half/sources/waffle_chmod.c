// Waffle: fchmod and fchmodat over the Waffle profile's mode hooks.
//
// A plain link has no hooks, imports nothing, and fails with ENOSYS as
// upstream does.

#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <wasi/api.h>
#include <wasi/waffle_posix.h>

static int result(__wasi_errno_t error) {
  if (error == 0)
    return 0;
  errno = error;
  return -1;
}

int fchmod(int fd, mode_t mode) {
  if (!__waffle_fd_filestat_set_mode_hook)
    return result(ENOSYS);
  return result(__waffle_fd_filestat_set_mode_hook(fd, mode & 07777));
}

int __waffle_nocwd_fchmodat(int dirfd, const char *path, mode_t mode,
                            int flag) {
  if ((flag & ~AT_SYMLINK_NOFOLLOW) != 0)
    return result(EINVAL);
  if (!__waffle_path_filestat_set_mode_hook)
    return result(ENOSYS);
  __wasi_lookupflags_t lookupflags = (flag & AT_SYMLINK_NOFOLLOW) != 0
                                         ? 0
                                         : __WASI_LOOKUPFLAGS_SYMLINK_FOLLOW;
  return result(__waffle_path_filestat_set_mode_hook(dirfd, lookupflags, path,
                                                     mode & 07777));
}
