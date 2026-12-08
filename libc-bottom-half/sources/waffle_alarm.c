// Waffle: POSIX alarm(3) stub.
//
// WASI Preview 1 has no interval timers, so no prior alarm is pending and
// alarm() returns 0 (matching POSIX, where alarm has no error return).

#include <unistd.h>

unsigned alarm(unsigned seconds) {
  (void)seconds;
  return 0;
}
