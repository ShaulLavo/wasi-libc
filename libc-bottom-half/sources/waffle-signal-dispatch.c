// Exported signal dispatch thunk pulled into a module only when sigaction() or
// signal() is linked. Keeping the export in its own object file preserves
// --gc-sections hygiene for stock WASI and abort()-only binaries.

#include <stdint.h>

__attribute__((__visibility__("hidden"))) extern int32_t
__waffle_signal_dispatch_impl(void);

__attribute__((__export_name__("__waffle_signal_dispatch"), __used__))
int32_t __waffle_signal_dispatch(void) {
  return __waffle_signal_dispatch_impl();
}
