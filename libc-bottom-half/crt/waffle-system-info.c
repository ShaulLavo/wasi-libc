// Only Waffle commands link these definitions. The weak references from
// sysconf and uname stay unresolved in a plain Preview 1 link.
__attribute__((import_module("runtime_fs"), import_name("nprocessors")))
extern int __waffle_runtime_fs_nprocessors(unsigned *count);

__attribute__((import_module("runtime_fs"), import_name("uname_release")))
extern int __waffle_runtime_fs_uname_release(char *buf, unsigned capacity);

int __waffle_nprocessors_hook(unsigned *count) {
  return __waffle_runtime_fs_nprocessors(count);
}

int __waffle_uname_release_hook(char *buf, unsigned capacity) {
  return __waffle_runtime_fs_uname_release(buf, capacity);
}
