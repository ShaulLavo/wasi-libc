#include <sys/utsname.h>
#ifdef __wasilibc_unmodified_upstream // Implement uname with placeholders
#include "syscall.h"
#else
#include <errno.h>
#include <string.h>

// Plain Preview 1 keeps the upstream release without importing runtime_fs.
extern int __waffle_uname_release_hook(char *buf, unsigned capacity) __attribute__((__weak__));
#endif

int uname(struct utsname *uts)
{
#ifdef __wasilibc_unmodified_upstream // Implement uname with placeholders
	return syscall(SYS_uname, uts);
#else
	int err = ENOSYS;
	if (__waffle_uname_release_hook)
		err = __waffle_uname_release_hook(uts->release, sizeof uts->release);
	if (err && err != ENOSYS) {
		errno = err;
		return -1;
	}
	if (err == ENOSYS) strcpy(uts->release, "0.0.0");
	strcpy(uts->sysname, "wasi");
	strcpy(uts->nodename, "(none)");
	strcpy(uts->version, "0.0.0");
#if defined(__wasm32__)
	strcpy(uts->machine, "wasm32");
#elif defined(__wasm64__)
	strcpy(uts->machine, "wasm64");
#else
	strcpy(uts->machine, "unknown");
#endif
#ifdef _GNU_SOURCE
	strcpy(uts->domainname, "(none)");
#else
	strcpy(uts->__domainname, "(none)");
#endif
	return 0;
#endif
}
