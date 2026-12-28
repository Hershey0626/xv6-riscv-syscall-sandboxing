#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fcntl.h"
#include "kernel/syscall.h"
#include "user/user.h"

#define BIT(n) (1ULL << (n))

// Allows fork so we can show inheritance, but not unlink or exec.
#define BAD_MASK (BIT(SYS_exit) | BIT(SYS_write) | BIT(SYS_read) | \
                  BIT(SYS_open) | BIT(SYS_close) | BIT(SYS_wait) | \
                  BIT(SYS_fork) | BIT(SYS_pledge) | BIT(SYS_sbrk))

int main(void) {
  int fd = open("victim.txt", O_CREATE | O_WRONLY);
  write(fd, "important data\n", 15);
  close(fd);

  printf("bad: pledging (no unlink, no exec)\n");
  if(pledge(BAD_MASK) != 0){
    printf("bad: pledge failed\n");
    exit(1);
  }

  // "Attack" 1: delete a file.
  int r = unlink("victim.txt");
  printf("bad: unlink(victim.txt) returned %d\n", r);
  fd = open("victim.txt", O_RDONLY);
  printf("bad: victim.txt %s\n", fd >= 0 ? "still exists" : "was deleted!");
  if(fd >= 0) close(fd);

  // "Attack" 2: spawn a shell.
  char *argv[] = { "sh", 0 };
  r = exec("sh", argv);
  printf("bad: exec(sh) returned %d\n", r);

  // Inheritance: a child can't escape the sandbox either.
  int pid = fork();
  if(pid == 0){
    r = unlink("victim.txt");
    printf("bad: child unlink returned %d (inherited)\n", r);
    exit(0);
  }
  wait(0);

  // Widening attempt: try to get unlink back.
  r = pledge(BAD_MASK | BIT(SYS_unlink) | BIT(SYS_exec));
  printf("bad: widen pledge returned %d, ", r);
  printf("unlink now returns %d\n", unlink("victim.txt"));

  exit(0);
}