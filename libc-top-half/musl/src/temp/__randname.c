#include <time.h>
#include <stdint.h>
#ifdef __wasilibc_unmodified_upstream /* WASI has no thread ids; use random_get */
#include "pthread_impl.h"
#else
#include <errno.h>
#include <wasi/api.h>
#endif

/* This assumes that a check for the
   template size has already been made */
char *__randname(char *template)
{
	int i;
#ifdef __wasilibc_unmodified_upstream /* WASI has no thread ids; use random_get */
	struct timespec ts;
	unsigned long r;

	__clock_gettime(CLOCK_REALTIME, &ts);
	r = ts.tv_sec + ts.tv_nsec + __pthread_self()->tid * 65537UL;
	for (i=0; i<6; i++, r>>=5)
		template[i] = 'A'+(r&15)+(r&16)*2;
#else
	/* Processes share one filesystem and often start in the same tick, so a
	   clock-derived name would collide; draw each character from random_get.
	   A failed draw sets errno and returns 0, and callers fail with it. */
	unsigned char r[6];
	__wasi_errno_t error = __wasi_random_get(r, sizeof r);
	if (error != 0) {
		errno = error;
		return 0;
	}
	for (i=0; i<6; i++)
		template[i] = 'A'+(r[i]&15)+(r[i]&16)*2;
#endif
	return template;
}
