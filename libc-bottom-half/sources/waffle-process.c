// Waffle's POSIX process surface over the runtime_proc kernel imports.
// Linking waffle-process.o replaces libc.a's stock WASI pipe, dup and
// close-on-exec behaviour and adds getpid, getppid, kill and waitpid.
#include <wasi/api.h>
#if !defined(__wasip1__)
#error "waffle-process.c is only built for WASI preview 1"
#endif
#include <errno.h>
#include <fcntl.h>
#include <limits.h>
#include <signal.h>
#include <stdint.h>
#include <sys/wait.h>
#include <unistd.h>
#include <wasi/waffle_process.h>

#define RUNTIME_PROC(name)                                                     \
  __attribute__((import_module("runtime_proc"), import_name(name)))

RUNTIME_PROC("pipe2") extern int32_t __waffle_rp_pipe2(int32_t *fds,
                                                       uint32_t flags);
RUNTIME_PROC("fd_dup") extern int32_t
    __waffle_rp_fd_dup(uint32_t fd, uint32_t target, uint32_t flags);
RUNTIME_PROC("fd_cloexec") extern int32_t __waffle_rp_fd_cloexec(uint32_t fd,
                                                                 int32_t mode);
RUNTIME_PROC("process_id") extern int32_t __waffle_rp_process_id(void);
RUNTIME_PROC("parent_process_id") extern int32_t
    __waffle_rp_parent_process_id(void);
RUNTIME_PROC("kill") extern int32_t __waffle_rp_kill(int32_t pid,
                                                     int32_t signal);
RUNTIME_PROC("kill_group") extern int32_t __waffle_rp_kill_group(int32_t pgid,
                                                                 int32_t signal);
RUNTIME_PROC("setsid") extern int32_t __waffle_rp_setsid(void);
RUNTIME_PROC("setpgid") extern int32_t __waffle_rp_setpgid(int32_t pid,
                                                           int32_t pgid);
RUNTIME_PROC("getpgid") extern int32_t __waffle_rp_getpgid(int32_t pid);
RUNTIME_PROC("getsid") extern int32_t __waffle_rp_getsid(int32_t pid);
RUNTIME_PROC("probe_process") extern int32_t
    __waffle_rp_probe_process(int32_t pid);
RUNTIME_PROC("signal") extern int32_t __waffle_rp_signal(int32_t signal,
                                                         int32_t mode);
RUNTIME_PROC("wait_pid") extern int32_t
    __waffle_rp_wait_pid(int32_t pid, uint32_t flags, void *out);
RUNTIME_PROC("poll") extern int32_t __waffle_rp_poll(const void *subscriptions,
                                                     uint32_t count,
                                                     int32_t timeout,
                                                     void *events);

// Defined in waffle-signal.c (libc.a). Strong reference ensures kill() pulls
// in signal dispatch regardless of link order and runs deliverable handled
// signals after a self-kill, matching Linux.
__attribute__((__visibility__("hidden"))) extern void
__waffle_signal_dispatch(void);

// Pull libc's TTY hooks object when waffle-process.o is linked; --gc-sections
// drops this pointer and any unused runtime_proc.tty_* imports.
extern int32_t __waffle_tty_ioctl_hook(int32_t fd, uint32_t request,
                                       uint32_t arg);
__attribute__((__visibility__("hidden"))) int32_t (
    *const __waffle_proc_tty_hooks_link)(int32_t, uint32_t, uint32_t) =
    __waffle_tty_ioctl_hook;

// runtime_proc flag bits (docs/host-abi.md, "Descriptor flags").
#define RP_CLOEXEC 1u
#define RP_DUP_EXACT 2u
// runtime_proc.signal mode 4 checks for a selected fatal outcome.
#define RP_SIGNAL_CHECK_FATAL 4
// runtime_proc.poll subscription kinds for child exit, stop and continue.
#define RP_POLL_CHILD 2u
#define RP_POLL_CHILD_STOPPED 8u
#define RP_POLL_CHILD_CONTINUED 9u

// WaitResult kinds.
#define RP_WAIT_EXITED 0u
#define RP_WAIT_SIGNALED 1u
#define RP_WAIT_START_FAILED 2u
#define RP_WAIT_STOPPED 3u
#define RP_WAIT_CONTINUED 4u

static int fail(int32_t result) {
  errno = -result;
  return -1;
}

static int descriptor_result(int32_t result) {
  return result < 0 ? fail(result) : result;
}

// Only O_CLOEXEC is supported. O_NONBLOCK is refused before anything is allocated.
int pipe2(int fd[2], int flags) {
  if ((flags & ~O_CLOEXEC) != 0) {
    errno = EINVAL;
    return -1;
  }
  int32_t pair[2];
  int32_t result =
      __waffle_rp_pipe2(pair, (flags & O_CLOEXEC) != 0 ? RP_CLOEXEC : 0);
  if (result < 0)
    return fail(result);
  fd[0] = pair[0];
  fd[1] = pair[1];
  return 0;
}

int pipe(int fd[2]) { return pipe2(fd, 0); }

int dup(int fd) {
  if (fd < 0) {
    errno = EBADF;
    return -1;
  }
  return descriptor_result(__waffle_rp_fd_dup(fd, 0, 0));
}

int __dup3(int fd, int newfd, int flags) {
  if ((flags & ~O_CLOEXEC) != 0 || fd == newfd) {
    errno = EINVAL;
    return -1;
  }
  if (fd < 0 || newfd < 0) {
    errno = EBADF;
    return -1;
  }
  uint32_t mode = RP_DUP_EXACT | ((flags & O_CLOEXEC) != 0 ? RP_CLOEXEC : 0);
  return descriptor_result(__waffle_rp_fd_dup(fd, newfd, mode));
}

int dup3(int fd, int newfd, int flags) { return __dup3(fd, newfd, flags); }

int dup2(int fd, int newfd) {
  if (fd < 0 || newfd < 0) {
    errno = EBADF;
    return -1;
  }
  // dup2(fd, fd) checks fd and changes nothing, close-on-exec included.
  if (fd == newfd) {
    int32_t result = __waffle_rp_fd_cloexec(fd, WAFFLE_CLOEXEC_QUERY);
    return result < 0 ? fail(result) : newfd;
  }
  return descriptor_result(__waffle_rp_fd_dup(fd, newfd, RP_DUP_EXACT));
}

int __waffle_fd_cloexec(int fd, int mode) {
  if (fd < 0) {
    errno = EBADF;
    return -1;
  }
  return descriptor_result(__waffle_rp_fd_cloexec(fd, mode));
}

int __waffle_fd_dupfd(int fd, int minfd, int cloexec) {
  if (fd < 0) {
    errno = EBADF;
    return -1;
  }
  return descriptor_result(
      __waffle_rp_fd_dup(fd, minfd, cloexec ? RP_CLOEXEC : 0));
}

pid_t getpid(void) { return __waffle_rp_process_id(); }

pid_t getppid(void) { return __waffle_rp_parent_process_id(); }

static int kill_group_dispatch(int32_t pgid, int sig) {
  int32_t result = __waffle_rp_kill_group(pgid, sig);
  if (result < 0)
    return fail(result);
  // A fatal or handled group signal reaching the caller takes effect before
  // returning, matching Linux.
  if (sig != 0) {
    __waffle_rp_signal(0, RP_SIGNAL_CHECK_FATAL);
    __waffle_signal_dispatch();
  }
  return 0;
}

int kill(pid_t pid, int sig) {
  if (pid == 0)
    return kill_group_dispatch(0, sig);
  // Signalling every process the caller may signal has no Waffle route yet.
  if (pid == -1) {
    errno = ENOSYS;
    return -1;
  }
  if (pid == INT_MIN) {
    errno = ESRCH;
    return -1;
  }
  if (pid < -1)
    return kill_group_dispatch(-pid, sig);
  int32_t result =
      sig == 0 ? __waffle_rp_probe_process(pid) : __waffle_rp_kill(pid, sig);
  if (result < 0)
    return fail(result);
  // A fatal or handled signal to the caller takes effect before kill returns,
  // as on Linux.
  if (sig != 0 && pid == __waffle_rp_process_id()) {
    __waffle_rp_signal(0, RP_SIGNAL_CHECK_FATAL);
    __waffle_signal_dispatch();
  }
  return 0;
}

int killpg(pid_t pgrp, int sig) {
  if (pgrp < 0) {
    errno = EINVAL;
    return -1;
  }
  return kill_group_dispatch(pgrp, sig);
}

pid_t setsid(void) { return descriptor_result(__waffle_rp_setsid()); }

int setpgid(pid_t pid, pid_t pgid) {
  return descriptor_result(__waffle_rp_setpgid(pid, pgid));
}

pid_t getpgid(pid_t pid) { return descriptor_result(__waffle_rp_getpgid(pid)); }

pid_t getsid(pid_t pid) { return descriptor_result(__waffle_rp_getsid(pid)); }

pid_t getpgrp(void) { return descriptor_result(__waffle_rp_getpgid(0)); }

struct wait_result {
  uint32_t kind;
  int32_t value;
};

struct poll_subscription {
  uint32_t kind;
  uint32_t id;
  uint64_t userdata;
};

struct poll_event {
  uint64_t userdata;
  uint32_t kind;
  uint32_t flags;
};

static int wait_status(const struct wait_result *result, int *status) {
  switch (result->kind) {
  case RP_WAIT_EXITED:
    *status = (result->value & 0xff) << 8;
    return 0;
  case RP_WAIT_SIGNALED:
    *status = result->value & 0x7f;
    return 0;
  case RP_WAIT_START_FAILED:
    // A program that could not start reads like the shell's command errors.
    *status = (result->value == ENOENT ? 127 : 126) << 8;
    return 0;
  case RP_WAIT_STOPPED:
    *status = ((result->value & 0xff) << 8) | 0x7f;
    return 0;
  case RP_WAIT_CONTINUED:
    *status = 0xffff;
    return 0;
  default:
    errno = EIO;
    return -1;
  }
}

// Blocks until the child can be collected. A handled signal pending for the
// caller ends the wait with EINTR and stays pending; the child stays waitable.
pid_t waitpid(pid_t pid, int *status, int options) {
  if ((options & ~(WNOHANG | WUNTRACED | WCONTINUED)) != 0) {
    errno = EINVAL;
    return -1;
  }
  // The contract takes one positive pid. Waiting for any child (-1) or for a
  // process group (0 or below -1) is not provided yet.
  if (pid <= 0) {
    errno = ENOTSUP;
    return -1;
  }
  uint32_t wait_flags = (uint32_t)(options & (WUNTRACED | WCONTINUED));
  for (;;) {
    struct wait_result result;
    int32_t waited = __waffle_rp_wait_pid(pid, wait_flags, &result);
    if (waited == 0) {
      int decoded;
      if (wait_status(&result, &decoded) < 0)
        return -1;
      if (status)
        *status = decoded;
      return pid;
    }
    if (waited != -EAGAIN)
      return fail(waited);
    if ((options & WNOHANG) != 0)
      return 0;
    struct poll_subscription subscriptions[3];
    uint32_t count = 0;
    subscriptions[count++] =
        (struct poll_subscription){RP_POLL_CHILD, (uint32_t)pid, 0};
    if ((options & WUNTRACED) != 0)
      subscriptions[count++] =
          (struct poll_subscription){RP_POLL_CHILD_STOPPED, (uint32_t)pid, 0};
    if ((options & WCONTINUED) != 0)
      subscriptions[count++] =
          (struct poll_subscription){RP_POLL_CHILD_CONTINUED, (uint32_t)pid, 0};
    struct poll_event events[3];
    int32_t ready = __waffle_rp_poll(subscriptions, count, -1, events);
    if (ready < 0)
      return fail(ready);
    if (ready == 0) {
      errno = EINTR;
      return -1;
    }
  }
}
