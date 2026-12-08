// Copyright (c) 2015-2016 Nuxi, https://nuxi.nl/
//
// SPDX-License-Identifier: BSD-2-Clause

#include <sys/uio.h>

#include <assert.h>
#include <wasi/api.h>
#include <errno.h>
#include <stddef.h>
#include <unistd.h>

#ifdef __wasip1__
#include <stdint.h>
__attribute__((__weak__, __visibility__("hidden"))) extern void
__waffle_signal_dispatch(void);
#endif

#ifdef __wasip1__
static_assert(offsetof(struct iovec, iov_base) ==
                  offsetof(__wasi_iovec_t, buf),
              "Offset mismatch");
static_assert(sizeof(((struct iovec *)0)->iov_base) ==
                  sizeof(((__wasi_iovec_t *)0)->buf),
              "Size mismatch");
static_assert(offsetof(struct iovec, iov_len) ==
                  offsetof(__wasi_iovec_t, buf_len),
              "Offset mismatch");
static_assert(sizeof(((struct iovec *)0)->iov_len) ==
                  sizeof(((__wasi_iovec_t *)0)->buf_len),
              "Size mismatch");
static_assert(sizeof(struct iovec) == sizeof(__wasi_iovec_t),
              "Size mismatch");
#endif

ssize_t readv(int fildes, const struct iovec *iov, int iovcnt) {
  if (iovcnt < 0) {
    errno = EINVAL;
    return -1;
  }
#if defined(__wasip1__)
  size_t bytes_read;
  size_t requested = 0;
  int has_requested = 0;
  if (__waffle_signal_dispatch) {
    uint64_t mem_bytes = (uint64_t)__builtin_wasm_memory_size(0) * 65536ull;
    uint64_t iov_addr = (uint64_t)(uintptr_t)iov;
    uint64_t iov_bytes = (uint64_t)(unsigned)iovcnt * sizeof(struct iovec);
    if (iovcnt == 0 || (iov != NULL && iov_addr <= mem_bytes &&
                        iov_bytes <= mem_bytes - iov_addr)) {
      has_requested = 1;
      for (int i = 0; i < iovcnt; i++) {
        if (iov[i].iov_len > (size_t)-1 - requested) {
          requested = (size_t)-1;
          break;
        }
        requested += iov[i].iov_len;
      }
    }
  }
  __wasi_errno_t error = __wasi_fd_read(
      fildes, (const __wasi_iovec_t *)iov, iovcnt, &bytes_read);
  if (error != 0) {
    if (error == EINTR && __waffle_signal_dispatch)
      __waffle_signal_dispatch();
    errno = error;
    return -1;
  }
  if (has_requested && bytes_read < requested && __waffle_signal_dispatch) {
    int saved = errno;
    __waffle_signal_dispatch();
    errno = saved;
  }
  return bytes_read;
#elif defined(__wasip2__) || defined(__wasip3__)
  // Skip empty iovecs and then delegate to `read` with the first non-empty
  // iovec.
  while (iovcnt) {
    if (iov->iov_len != 0) {
      return read(fildes, iov->iov_base, iov->iov_len);
    }
    iovcnt--;
    iov++;
  }
  return read(fildes, NULL, 0);
#else
# error "Unsupported WASI version"
#endif
}
