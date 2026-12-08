#include <wasi/api.h>
#if defined(__wasip1__)
// Weak no-op default so stock WASI commands do not import runtime_proc.cwd.
__attribute__((__weak__)) void __waffle_init_command_cwd(void) {}
#endif
