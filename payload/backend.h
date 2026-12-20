#pragma once
static int backend_pid(void) {
  _Static_assert(offsetof(struct kinfo_proc, ki_pid) == 72, "process PID ABI");
  _Static_assert(offsetof(struct kinfo_proc, ki_comm) == 447,
                 "process name ABI");
  struct stat app;
  if (lstat("/mnt/sandbox/NPXS40201_000/app0/eboot2.bin", &app) ||
      !S_ISREG(app.st_mode))
    return 0;
  int mib[] = {CTL_KERN, KERN_PROC, KERN_PROC_PROC, 0};
  size_t size = 0;
  if (sysctl(mib, 4, NULL, &size, NULL, 0) || size > 4 * 1024 * 1024)
    return 0;
  size += 64 * sizeof(struct kinfo_proc);
  unsigned char *buffer = calloc(1, size);
  if (!buffer)
    return 0;
  if (sysctl(mib, 4, buffer, &size, NULL, 0)) {
    free(buffer);
    return 0;
  }
  int result = 0, matches = 0;
  for (size_t off = 0; off + 4 <= size;) {
    int bytes = 0;
    memcpy(&bytes, buffer + off, 4);
    if (bytes < 467 || (size_t)bytes > size - off)
      break;
    struct kinfo_proc *p = (void *)(buffer + off);
    off += (size_t)bytes;
    if (!strncmp(p->ki_comm, "CustomMusicCore", 19) && p->ki_stat != SSTOP) {
      result = p->ki_pid;
      matches++;
    }
  }
  free(buffer);
  return matches == 1 ? result : 0;
}
