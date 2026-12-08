#include <unistd.h>

#ifdef __wasilibc_unmodified_upstream
extern char **__environ;
#else
extern char **environ;
#endif

int execv(const char *path, char *const argv[])
{
#ifdef __wasilibc_unmodified_upstream
	return execve(path, argv, __environ);
#else
	return execve(path, argv, environ);
#endif
}
