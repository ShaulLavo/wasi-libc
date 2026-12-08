#include <signal.h>
#include <errno.h>

int sigdelset(sigset_t *set, int sig)
{
	unsigned s = sig-1;
#ifdef __wasilibc_unmodified_upstream /* Waffle reserves only 32 and 33; 34 is SIGRTMIN */
	if (s >= _NSIG-1 || sig-32U < 3) {
#else
	if (s >= _NSIG-1 || sig-32U < 2) {
#endif
		errno = EINVAL;
		return -1;
	}
	set->__bits[s/8/sizeof *set->__bits] &=~(1UL<<(s&8*sizeof *set->__bits-1));
	return 0;
}
