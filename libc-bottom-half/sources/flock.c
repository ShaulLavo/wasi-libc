#include <sys/file.h>
#include <wasi/waffle_locks.h>

int flock(int fd, int operation) { return __waffle_flock(fd, operation); }
