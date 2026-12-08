// Waffle: umask over the filesystem kernel's per-process mask.
//
// The kernel keeps each process's one live mask and applies it to every
// creation, so libc holds no copy. A plain link, or a host without a mask,
// reports 022 and changes nothing: creation keeps the host's default modes.

#include <stdint.h>
#include <sys/stat.h>
#include <wasi/waffle_posix.h>

mode_t umask(mode_t mask) {
  uint32_t previous;
  if (__waffle_umask_hook && __waffle_umask_hook(mask & 0777, &previous) == 0)
    return previous;
  return 022;
}
