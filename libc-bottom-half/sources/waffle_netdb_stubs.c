// Waffle: POSIX host/service resolver stubs for WASI Preview 1.
//
// WASI Preview 1 has no DNS or service database. Resolver entry points are
// declared for portable callers and fail cleanly with EAI_SYSTEM / ENOSYS /
// NO_RECOVERY until a guest resolver ABI is wired.

#define _GNU_SOURCE
#include <errno.h>
#include <sys/socket.h>
#include <netdb.h>
#include <stddef.h>

_Thread_local int h_errno;

int getaddrinfo(const char *restrict host, const char *restrict serv,
                const struct addrinfo *restrict hint,
                struct addrinfo **restrict res) {
  (void)host;
  (void)serv;
  (void)hint;
  if (res)
    *res = NULL;
  errno = ENOSYS;
  return EAI_SYSTEM;
}

void freeaddrinfo(struct addrinfo *p) { (void)p; }

int getnameinfo(const struct sockaddr *restrict sa, socklen_t salen,
                char *restrict node, socklen_t nodelen, char *restrict serv,
                socklen_t servlen, int flags) {
  (void)sa;
  (void)salen;
  (void)node;
  (void)nodelen;
  (void)serv;
  (void)servlen;
  (void)flags;
  errno = ENOSYS;
  return EAI_SYSTEM;
}

struct hostent *gethostbyname(const char *name) {
  (void)name;
  h_errno = NO_RECOVERY;
  return NULL;
}

struct hostent *gethostbyaddr(const void *addr, socklen_t len, int type) {
  (void)addr;
  (void)len;
  (void)type;
  h_errno = NO_RECOVERY;
  return NULL;
}

struct servent *getservbyname(const char *name, const char *prots) {
  (void)name;
  (void)prots;
  return NULL;
}

struct servent *getservbyport(int port, const char *prots) {
  (void)port;
  (void)prots;
  return NULL;
}

struct hostent *gethostbyname2(const char *name, int af) {
  (void)name;
  (void)af;
  h_errno = NO_RECOVERY;
  return NULL;
}

int gethostbyname_r(const char *name, struct hostent *h, char *buf,
                    size_t buflen, struct hostent **res, int *err) {
  return gethostbyname2_r(name, AF_INET, h, buf, buflen, res, err);
}

int gethostbyname2_r(const char *name, int af, struct hostent *h, char *buf,
                     size_t buflen, struct hostent **res, int *err) {
  (void)name;
  (void)af;
  (void)h;
  (void)buf;
  (void)buflen;
  *res = NULL;
  *err = NO_RECOVERY;
  return ENOSYS;
}

int gethostbyaddr_r(const void *addr, socklen_t len, int type,
                    struct hostent *h, char *buf, size_t buflen,
                    struct hostent **res, int *err) {
  (void)addr;
  (void)len;
  (void)type;
  (void)h;
  (void)buf;
  (void)buflen;
  *res = NULL;
  *err = NO_RECOVERY;
  return ENOSYS;
}

int getservbyname_r(const char *name, const char *prots, struct servent *se,
                    char *buf, size_t buflen, struct servent **res) {
  (void)name;
  (void)prots;
  (void)se;
  (void)buf;
  (void)buflen;
  *res = NULL;
  return ENOENT;
}

int getservbyport_r(int port, const char *prots, struct servent *se,
                    char *buf, size_t buflen, struct servent **res) {
  (void)port;
  (void)prots;
  (void)se;
  (void)buf;
  (void)buflen;
  *res = NULL;
  return ENOENT;
}
