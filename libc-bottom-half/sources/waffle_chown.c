// Waffle: ownership changes.
//
// stat does not report a file's owner yet, so there is no owner to compare a
// requested change with. Until it does, every ownership change fails with
// ENOSYS. fchownat first rejects flag bits other than AT_SYMLINK_NOFOLLOW with
// EINVAL, as Linux does.

#include <errno.h>
#include <fcntl.h>
#include <unistd.h>

static int unsupported(void) {
  errno = ENOSYS;
  return -1;
}

int fchownat(int dirfd, const char *path, uid_t uid, gid_t gid, int flag) {
  (void)dirfd;
  (void)path;
  (void)uid;
  (void)gid;
  if ((flag & ~AT_SYMLINK_NOFOLLOW) != 0) {
    errno = EINVAL;
    return -1;
  }
  return unsupported();
}

int chown(const char *path, uid_t uid, gid_t gid) {
  return fchownat(AT_FDCWD, path, uid, gid, 0);
}

int lchown(const char *path, uid_t uid, gid_t gid) {
  return fchownat(AT_FDCWD, path, uid, gid, AT_SYMLINK_NOFOLLOW);
}

int fchown(int fd, uid_t uid, gid_t gid) {
  (void)fd;
  (void)uid;
  (void)gid;
  return unsupported();
}
