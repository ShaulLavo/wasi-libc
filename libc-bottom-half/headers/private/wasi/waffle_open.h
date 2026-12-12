#ifndef __wasi_waffle_open_h
#define __wasi_waffle_open_h

// Only the two opt-in objects include this definition. waffle_posix.h
// declares it strong in waffle-command-cwd.o and weak in waffle-process.o,
// so either link order provides one open hook. Stock libc has only a weak
// reference and keeps using Preview 1.
#include <string.h>
#include <wasi/waffle_posix.h>

__attribute__((import_module("runtime_fs"), import_name("path_open_mode"))) extern uint32_t
__waffle_runtime_fs_path_open_mode(uint32_t fd, uint32_t dirflags, const char *path,
                                   uint32_t path_len, uint32_t oflags,
                                   uint64_t fs_rights_base,
                                   uint64_t fs_rights_inheriting, uint32_t fdflags,
                                   uint32_t mode, __wasi_fd_t *opened);

__wasi_errno_t __waffle_path_open_hook(__wasi_fd_t fd, __wasi_lookupflags_t dirflags,
                                       const char *path, __wasi_oflags_t oflags,
                                       __wasi_rights_t fs_rights_base,
                                       __wasi_rights_t fs_rights_inheriting,
                                       __wasi_fdflags_t fdflags, uint32_t mode,
                                       __wasi_fd_t *opened) {
  return (__wasi_errno_t)__waffle_runtime_fs_path_open_mode(
      fd, dirflags, path, (uint32_t)strlen(path), oflags, fs_rights_base,
      fs_rights_inheriting, fdflags, mode, opened);
}

#endif
