# Signals live in libc (libc-bottom-half/sources/waffle-signal.c and musl's signal sets).
# libwasi-emulated-signal stays as an empty archive so the conventional wasi-sdk link flag
# keeps working without a second implementation.
add_object_library(bottom-half-emulated-signal empty.c)

add_internal_shared_library(wasi-emulated-signal
    $<TARGET_OBJECTS:bottom-half-emulated-signal-shared>)

add_library(wasi-emulated-signal-static STATIC
    $<TARGET_OBJECTS:bottom-half-emulated-signal-static>)

sysroot_lib(wasi-emulated-signal-static libwasi-emulated-signal.a)
sysroot_lib(wasi-emulated-signal libwasi-emulated-signal.so)
