#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fcntl.h"
#include "kernel/syscall.h"
#include "user/user.h"

#define BIT(n) (1ULL << (n))

// A worker that only reads input and prints results.
#define WORKER_MASK (BIT(SYS_exit) | BIT(SYS_write) | BIT(SYS_read) | \
                     BIT(SYS_open) | BIT(SYS_close) | BIT(SYS_pledge) | \
                     BIT(SYS_sbrk))

int main(void) {
  // Setup phase (unrestricted): create the input file.
  int fd = open("worker_in", O_CREATE | O_WRONLY);
  write(fd, "hello from the worker\n", 22);
  close(fd);

  printf("worker: dropping fork/exec/unlink...\n");
  if(pledge(WORKER_MASK) != 0){
    printf("worker: pledge failed\n");
    exit(1);
  }

  // Work phase: read a file and write output, using only allowed syscalls.
  char buf[64];
  fd = open("worker_in", O_RDONLY);
  int n = read(fd, buf, sizeof(buf));
  close(fd);
  printf("worker: read %d bytes: ", n);
  write(1, buf, n);

  printf("worker: done, exiting with status 0\n");
  exit(0);
}