// Waffle: resolver stubs for stock WASI Preview 1 links.
//
// musl's resolver lives in waffle-sockets.o, which defines every function
// here. These are weak, so its definitions win whichever order the object and
// -lc come in, including --whole-archive links. A stock program that only
// mentions a resolver function still links and gets the failure Preview 1 can
// give without sockets: EAI_SYSTEM / ENOSYS / NO_RECOVERY. h_errno is defined
// in waffle_h_errno.c.

#define _GNU_SOURCE
#include <errno.h>
#include <netdb.h>
#include <stddef.h>
#include <sys/socket.h>

__attribute__((__weak__)) int getaddrinfo(const char *restrict host,
                                          const char *restrict serv,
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

__attribute__((__weak__)) void freeaddrinfo(struct addrinfo *p) { (void)p; }

__attribute__((__weak__)) int getnameinfo(const struct sockaddr *restrict sa,
                                          socklen_t salen, char *restrict node,
                                          socklen_t nodelen,
                                          char *restrict serv,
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

__attribute__((__weak__)) struct hostent *gethostbyname(const char *name) {
  (void)name;
  h_errno = NO_RECOVERY;
  return NULL;
}

__attribute__((__weak__)) struct hostent *
gethostbyaddr(const void *addr, socklen_t len, int type) {
  (void)addr;
  (void)len;
  (void)type;
  h_errno = NO_RECOVERY;
  return NULL;
}

__attribute__((__weak__)) struct servent *getservbyname(const char *name,
                                                        const char *prots) {
  (void)name;
  (void)prots;
  return NULL;
}

__attribute__((__weak__)) struct servent *getservbyport(int port,
                                                        const char *prots) {
  (void)port;
  (void)prots;
  return NULL;
}

__attribute__((__weak__)) struct hostent *gethostbyname2(const char *name,
                                                         int af) {
  (void)name;
  (void)af;
  h_errno = NO_RECOVERY;
  return NULL;
}

__attribute__((__weak__)) int gethostbyname_r(const char *name,
                                              struct hostent *h, char *buf,
                                              size_t buflen,
                                              struct hostent **res, int *err) {
  return gethostbyname2_r(name, AF_INET, h, buf, buflen, res, err);
}

__attribute__((__weak__)) int gethostbyname2_r(const char *name, int af,
                                               struct hostent *h, char *buf,
                                               size_t buflen,
                                               struct hostent **res, int *err) {
  (void)name;
  (void)af;
  (void)h;
  (void)buf;
  (void)buflen;
  *res = NULL;
  *err = NO_RECOVERY;
  return ENOSYS;
}

__attribute__((__weak__)) int gethostbyaddr_r(const void *addr, socklen_t len,
                                              int type, struct hostent *h,
                                              char *buf, size_t buflen,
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

__attribute__((__weak__)) int
getservbyname_r(const char *name, const char *prots, struct servent *se,
                char *buf, size_t buflen, struct servent **res) {
  (void)name;
  (void)prots;
  (void)se;
  (void)buf;
  (void)buflen;
  *res = NULL;
  return ENOENT;
}

__attribute__((__weak__)) int getservbyport_r(int port, const char *prots,
                                              struct servent *se, char *buf,
                                              size_t buflen,
                                              struct servent **res) {
  (void)port;
  (void)prots;
  (void)se;
  (void)buf;
  (void)buflen;
  *res = NULL;
  return ENOENT;
}
