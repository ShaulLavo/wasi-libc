/* Signals live in libc. This archive is intentionally empty: builds that pass the
 * conventional wasi-sdk flags -D_WASI_EMULATED_SIGNAL and -lwasi-emulated-signal (CPython's
 * configure among them) link libc's one implementation unchanged. */
