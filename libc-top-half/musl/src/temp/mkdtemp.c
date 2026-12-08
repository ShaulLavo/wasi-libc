#include <string.h>
#include <stdlib.h>
#include <errno.h>
#include <sys/stat.h>

char *mkdtemp(char *template)
{
	size_t l = strlen(template);
	int retries = 100;

	if (l<6 || memcmp(template+l-6, "XXXXXX", 6)) {
		errno = EINVAL;
		return 0;
	}

	do {
#ifdef __wasilibc_unmodified_upstream /* WASI's __randname can fail */
		__randname(template+l-6);
#else
		if (!__randname(template+l-6)) break;
#endif
		if (!mkdir(template, 0700)) return template;
	} while (--retries && errno == EEXIST);

	memcpy(template+l-6, "XXXXXX", 6);
	return 0;
}
