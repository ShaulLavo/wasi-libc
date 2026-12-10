#include <pthread.h>
#include <errno.h>
#include "libc.h"
#include "lock.h"

#define malloc __libc_malloc
#define calloc undef
#define realloc undef
#define free undef

/* funcs is the newest registration; next leads to older ones and prev back
 * to newer ones. Only pthread_atfork writes the list, and only by adding a
 * new head, so every entry's next pointer and every non-head entry's prev
 * pointer stay fixed once written.
 *
 * fork() runs the three passes with a cursor local to the call, so a
 * handler that leaves fork() through a nonlocal jump cannot change which
 * handlers a later fork() runs, or their order:
 * - __fork_prepare takes the lock, runs the prepare handlers newest first,
 *   and returns the newest entry it covered;
 * - __fork_unlock releases the lock without running a handler, so fork()
 *   can finish its own bookkeeping before any parent or child handler runs;
 * - __fork_complete runs the parent or child handlers oldest first, up to
 *   and including that entry. A registration made after the prepare pass
 *   is newer than it and is not visited, so a parent or child handler never
 *   runs without its prepare handler. */
struct __atfork_funcs {
	void (*prepare)(void);
	void (*parent)(void);
	void (*child)(void);
	struct __atfork_funcs *prev, *next;
};

static struct __atfork_funcs *funcs;

DECLARE_STRONG_LOCK(lock, static);

const struct __atfork_funcs *__fork_prepare(void)
{
	struct __atfork_funcs *p, *newest;
	STRONG_LOCK(lock);
	newest = funcs;
	for (p=newest; p; p=p->next)
		if (p->prepare) p->prepare();
	return newest;
}

void __fork_unlock(void)
{
	STRONG_UNLOCK(lock);
}

void __fork_complete(const struct __atfork_funcs *newest, int child)
{
	const struct __atfork_funcs *p = newest;
	if (!p) return;
	while (p->next) p = p->next;
	for (;;) {
		void (*f)(void) = child ? p->child : p->parent;
		if (f) f();
		if (p == newest) return;
		p = p->prev;
	}
}

int pthread_atfork(void (*prepare)(void), void (*parent)(void), void (*child)(void))
{
	struct __atfork_funcs *new = malloc(sizeof *new);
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
