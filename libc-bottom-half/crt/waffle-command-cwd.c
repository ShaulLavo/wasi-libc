#include <wasi/api.h>
#if !defined(__wasip1__)
#error "waffle-command-cwd.c is only built for WASI preview 1"
#endif
#include <stdint.h>
#include <stdlib.h>
#include <sysexits.h>
#include <unistd.h>

__attribute__((import_module("runtime_proc"), import_name("cwd")))
extern int32_t __waffle_runtime_proc_cwd(char *buf, uint32_t capacity);

extern void __wasilibc_set_initial_cwd(char *new_cwd);

static uint32_t utf8_step(const unsigned char *buf, uint32_t i, uint32_t len) {
  unsigned char c = buf[i];
  if (c == 0) {
    return 0;
  }
  if (c < 0x80) {
    return 1;
  }
  if (c >= 0xC2 && c <= 0xDF) {
    if (i + 1 >= len || (buf[i + 1] & 0xC0) != 0x80) {
      return 0;
    }
    return 2;
  }
  if (c >= 0xE0 && c <= 0xEF) {
    if (i + 2 >= len) {
      return 0;
    }
    unsigned char c1 = buf[i + 1];
    unsigned char c2 = buf[i + 2];
    if ((c1 & 0xC0) != 0x80 || (c2 & 0xC0) != 0x80) {
      return 0;
    }
    if ((c == 0xE0 && c1 < 0xA0) || (c == 0xED && c1 >= 0xA0)) {
      return 0;
    }
    return 3;
  }
  if (c >= 0xF0 && c <= 0xF4) {
    if (i + 3 >= len) {
      return 0;
    }
    unsigned char c1 = buf[i + 1];
    unsigned char c2 = buf[i + 2];
    unsigned char c3 = buf[i + 3];
    if ((c1 & 0xC0) != 0x80 || (c2 & 0xC0) != 0x80 || (c3 & 0xC0) != 0x80) {
      return 0;
    }
    if ((c == 0xF0 && c1 < 0x90) || (c == 0xF4 && c1 >= 0x90)) {
      return 0;
    }
    return 4;
  }
  return 0;
}

static int is_valid_utf8_abs_path(const unsigned char *buf, uint32_t len) {
  if (len == 0 || buf[0] != '/') {
    return 0;
  }
  for (uint32_t i = 0; i < len;) {
    uint32_t step = utf8_step(buf, i, len);
    if (step == 0) {
      return 0;
    }
    i += step;
  }
  return 1;
}

__attribute__((noinline)) void __waffle_init_command_cwd(void) {
  int32_t len = __waffle_runtime_proc_cwd(NULL, 0);
  if (len <= 0 || (uint32_t)len == UINT32_MAX) {
    _Exit(EX_OSERR);
  }
  uint32_t ulen = (uint32_t)len;
  char *buf = malloc((size_t)ulen + 1);
  if (buf == NULL) {
    _Exit(EX_OSERR);
  }
  int32_t written = __waffle_runtime_proc_cwd(buf, ulen);
  if (written != len || !is_valid_utf8_abs_path((const unsigned char *)buf, ulen)) {
    free(buf);
    _Exit(EX_OSERR);
  }
  buf[ulen] = '\0';
  __wasilibc_set_initial_cwd(buf);
}

// A Waffle command ends abort() with SIGABRT. This reference pulls libc's signal object, whose
// __waffle_abort resolves abort's weak hook. Nothing reads it, so the linker drops it again, and
// the signal imports stay only when the program reaches abort() or a signal call.
extern void __waffle_abort(void);
__attribute__((__visibility__("hidden"))) void (*const __waffle_abort_link)(void) = __waffle_abort;
