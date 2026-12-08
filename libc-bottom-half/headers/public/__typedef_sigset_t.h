#ifndef __wasilibc___typedef_sigset_t_h
#define __wasilibc___typedef_sigset_t_h

/* musl's layout: bit `signal - 1` of a 1024-bit set. */
typedef struct __sigset_t { unsigned long __bits[128/sizeof(long)]; } sigset_t;

#endif
