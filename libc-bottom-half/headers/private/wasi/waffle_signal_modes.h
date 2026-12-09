#ifndef __wasi_waffle_signal_modes_h
#define __wasi_waffle_signal_modes_h

// runtime_proc.signal(signal, mode) modes. Waffle's docs/host-abi.md is the
// contract.
#define RP_SIGNAL_DEFAULT 0
#define RP_SIGNAL_IGNORE 1
#define RP_SIGNAL_HANDLE 2
#define RP_SIGNAL_RAISE 3
#define RP_SIGNAL_CHECK_FATAL 4
#define RP_SIGNAL_QUERY 5
#define RP_SIGNAL_CRITICAL_ENTER 6
#define RP_SIGNAL_CRITICAL_EXIT 7
#define RP_SIGNAL_CRITICAL_EXIT_DISPATCH 8
// Terminates the process by SIGABRT without reading the handler, disposition
// or mask. Returns only as a Phase 1 fork child's pending landing (+1).
#define RP_SIGNAL_ABORT 9

// SIGCHLD flag bits ORed into the disposition modes (bits 8..9).
#define RP_SIGNAL_FLAG_NOCLDSTOP 0x100
#define RP_SIGNAL_FLAG_NOCLDWAIT 0x200

#endif
