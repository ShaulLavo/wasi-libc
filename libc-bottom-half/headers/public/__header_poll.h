#ifndef __wasilibc___header_poll_h
#define __wasilibc___header_poll_h

#include <__struct_pollfd.h>
#include <__typedef_nfds_t.h>

#define POLLRDNORM 0x1
#define POLLWRNORM 0x2

#define POLLIN POLLRDNORM
#define POLLOUT POLLWRNORM

// POLLPRI is defined for source compatibility. WASI has no out-of-band
// data, so POLLPRI is never reported in revents. When it is the only
// requested event, Waffle still watches for POLLERR, POLLHUP and POLLNVAL.
// A plain WASI link returns ENOSYS in that case.
#define POLLPRI 0x0200

#define POLLERR 0x1000
#define POLLHUP 0x2000
#define POLLNVAL 0x4000

#ifdef __cplusplus
extern "C" {
#endif

int poll(struct pollfd[], nfds_t, int);

#ifdef __cplusplus
}
#endif

#endif
