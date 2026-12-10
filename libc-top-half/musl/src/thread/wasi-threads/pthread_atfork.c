#include <pthread.h>
#include <errno.h>
#include "libc.h"
#include "lock.h"

#define malloc __libc_malloc
#define calloc undef
#define realloc undef
#define free undef

/* funcs is the newest registration; next leads to older ones and prev back
 * to newer ones. Only pthread_atfork writes the list. __fork_handler walks it
 * with a cursor local to the call, so a handler that leaves fork() through a
 * nonlocal jump cannot change which handlers a later fork() runs, or their
 * order. */
static struct atfork_funcs {
	void (*prepare)(void);
	void (*parent)(void);
	void (*child)(void);
	struct atfork_funcs *prev, *next;
} *funcs;

DECLARE_STRONG_LOCK(lock, static);

void __fork_handler(int who)
{
	struct atfork_funcs *p;
	if (who < 0) {
		/* Held until the completion pass, so the list cannot change
		 * between prepare and parent or child. */
		STRONG_LOCK(lock);
		for (p=funcs; p; p=p->next)
			if (p->prepare) p->prepare();
		return;
	}
	for (p=funcs; p && p->next; p=p->next);
	for (; p; p=p->prev) {
		void (*f)(void) = who ? p->child : p->parent;
		if (f) f();
	}
	STRONG_UNLOCK(lock);
}

int pthread_atfork(void (*prepare)(void), void (*parent)(void), void (*child)(void))
{
	struct atfork_funcs *new = malloc(sizeof *new);
	if (!new) return ENOMEM;

	STRONG_LOCK(lock);
	new->next = funcs;
	new->prev = 0;
	new->prepare = prepare;
	new->parent = parent;
	new->child = child;
	if (funcs) funcs->prev = new;
	funcs = new;
	STRONG_UNLOCK(lock);
	return 0;
}
