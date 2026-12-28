#include "kernel/types.h"
#include "kernel/stat.h"
#include "kernel/fcntl.h"
#include "kernel/syscall.h"
#include "user/user.h"

#define BIT(n) (1ULL << (n))

// Everything a simpler worker needs (does not include: unlink, exec, fork, open-for-write control)
// open stays allowed, so we can read file! 
#define BASE (BIT(SYS_exit) | BIT(SYS_write) | BIT(SYS_read) | BIT(SYS_open) | \
              BIT(SYS_close) | BIT(SYS_wait) | BIT(SYS_pledge) | BIT(SYS_getpid) | \
              BIT (SYS_sbrk) | BIT(SYS_fstat) | BIT(SYS_dup))

static int failures = 0; 

static void check(int ok, char *name) {
    if (ok) {
        printf(" ok: %s\n", name); 
    } else {
        printf(" FAIL: %s\n", name); 
        failures++; 
    }
}

static int exists(char *path) {
    int fd = open(path, O_RDONLY);
    if(fd < 0)
        return 0;
    close(fd);
    return 1;
}

static void makefile(char *path, char *contents) {
  int fd = open(path, O_CREATE | O_WRONLY);
  write(fd, contents, strlen(contents));
  close(fd);
}

// Run fn in a child so pledge (irreversible) doesn't affect the rest of the test. 
// Child exits 0 if all tests passed, or 1 otherwise 
static int run(void (*fn)(void), char *name) {
  printf("test: %s\n", name);
  int pid = fork();
  if(pid < 0){
    printf("  FAIL: fork\n");
    return 1;
  }
  if(pid == 0){
    failures = 0; 
    fn();
    exit(failures ? 1 : 0);
  }
  int st;
  wait(&st);
  if(st != 0)
    failures++;
  return st;
}

// Allowed work still works after pledge
static void t_allowed(void) {
  makefile("l6_in", "hello");
  check(pledge(BASE) == 0, "pledge(BASE) succeeds");
  int fd = open("l6_in", O_RDONLY);
  check(fd >= 0, "open allowed");
  char buf[16];
  int n = read(fd, buf, sizeof(buf));
  check(n == 5, "read allowed");
  close(fd);
  check(write(1, "", 0) == 0, "write allowed");
  check(getpid() > 0, "getpid allowed");
}

// Blocked syscalls return -1 and have no side effect.
static void t_blocked(void) {
  makefile("l6_victim", "x");
  check(pledge(BASE | BIT(SYS_fork)) == 0, "pledge(fork allowed for exec probe)");
  check(unlink("l6_victim") == -1, "unlink returns -1");
  check(exists("l6_victim"), "file still exists after blocked unlink");
  
  int pid = fork(); 
  if (pid == 0) {
    char *argv[] = { "echo", "SHOULD-NOT-RUN", 0 };
    exec("echo", argv); 
    exit(7); 
  }
  int st = 0; 
  wait(&st); 
  check(st == 7, "exec blocked (returned -1, process not replaced)");

  check(pledge(BASE) == 0, "narrow: drop fork");
  pid = fork();
  if(pid == 0) exit(0);
  if(pid > 0) wait(&st);
  check(pid == -1, "fork returns -1");
}

// Unpledged: rejected pledge must not switch the sandbox on
static void t_invalid(void) {
  check(pledge(~0ULL) == -1, "all bits rejected");
  check(pledge(BASE | BIT(SYS_pledge + 1)) == -1, "first bit past last syscall rejected");
  check(pledge(BASE | BIT(63)) == -1, "top bit rejected");
  makefile("l6_tmp", "x");
  check(unlink("l6_tmp") == 0, "still unpledged after rejected pledges");

  // Pledged: rejected pledge must not change the existing mask
  makefile("l6_tmp2", "x");
  check(pledge(BASE) == 0, "pledge(BASE)");
  check(pledge(BASE | BIT(SYS_pledge + 1)) == -1, "invalid rejected while pledged");
  check(pledge(~0ULL) == -1, "all bits rejected while pledged");
  check(getpid() > 0, "mask not zeroed by failed pledge");
  check(unlink("l6_tmp2") == -1, "mask not widened by failed pledge");
}

// A second pledge can only narrow
static void t_monotonic(void) {
  makefile("l6_mono", "x");
  check(pledge(BASE) == 0, "first pledge");
  // try to re-add unlink, exec
  pledge(BASE | BIT(SYS_unlink) | BIT(SYS_exec));
  check(unlink("l6_mono") == -1, "unlink still blocked after widening attempt");
  // narrow further: drop getpid, keep write so check() can still print
  pledge(BASE & ~BIT(SYS_getpid));
  check(getpid() == -1, "getpid blocked after narrowing");
}

// Children inherit the pledge
static void t_inherit(void) {
  makefile("l6_inh", "x");
  check(pledge(BASE | BIT(SYS_fork)) == 0, "pledge with fork allowed");
  int pid = fork();
  if(pid == 0){
    int bad = 0;
    if(unlink("l6_inh") != -1) bad = 1;
    exit(bad);
  }
  int st = 1;
  wait(&st);
  check(st == 0, "child's unlink blocked (inherited)");
  check(exists("l6_inh"), "file survived child's unlink attempt");
}

static void t_slot_reuse(void) {
  int bad = 0, st;
  for(int i = 0; i < 70; i++){          // more than NPROC, forces slot reuse
    int pid = fork();
    if(pid == 0){ pledge(BASE); exit(0); }
    wait(&st);
    pid = fork();
    if(pid == 0){
      makefile("l6_slot", "x");
      exit(unlink("l6_slot") == 0 ? 0 : 1);   // fails if the child came up pledged
    }
    wait(&st);
    if(st != 0) bad++;
  }
  check(bad == 0, "fresh processes are never pledged (no stale slot state)");
}

// Grandchildren inherit too
static void t_grandchild(void) {
  makefile("l6_gc", "x");
  check(pledge(BASE | BIT(SYS_fork)) == 0, "pledge with fork allowed");
  int pid = fork();
  if(pid == 0){
    int gpid = fork();
    if(gpid == 0){
      exit(unlink("l6_gc") == -1 ? 0 : 1);   // 0 only if unlink was blocked
    }
    int gst = 1;
    if(gpid > 0) wait(&gst);
    exit(gst);
  }
  int st = 1;
  if(pid > 0) wait(&st);
  check(st == 0, "grandchild's unlink blocked (inherited twice)");
  check(exists("l6_gc"), "file survived grandchild's unlink attempt");
}


// Masks must keep exit and pledge allowed
static void t_required(void) {
  check(pledge(BASE & ~BIT(SYS_exit)) == -1, "mask without exit rejected");
  check(pledge(BASE & ~BIT(SYS_pledge)) == -1, "mask without pledge rejected");
  makefile("l6_req", "x");
  check(unlink("l6_req") == 0, "still unpledged after rejections");
}


int main(void) {
  run(t_allowed, "allowed ops after pledge");
  run(t_blocked, "blocked syscalls");
  run(t_invalid, "invalid mask");
  run(t_monotonic, "monotonic tightening");
  run(t_inherit, "fork inheritance");
  run(t_slot_reuse, "proc slot reuse");
  run(t_grandchild, "grandchild inheritance");
  run(t_required, "required syscalls kept");

  unlink("l6_in"); unlink("l6_victim"); unlink("l6_mono"); unlink("l6_inh"); unlink("l6_tmp2"); unlink("l6_slot"); unlink("l6_gc"); unlink("l6_req");
  if(failures == 0)
    printf("ALL LAB 6 TESTS PASSED\n");
  else
    printf("LAB 6 TESTS FAILED\n");
  exit(failures ? 1 : 0);
}