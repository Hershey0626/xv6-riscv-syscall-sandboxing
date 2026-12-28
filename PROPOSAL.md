# Lab 6: Syscall Sandboxing

## Partners

Xinrou Zhang, Zha15925

Harshita Srikanth, srika149

Practical section: PRA0101

## The Problem

A program may need fewer permissions after it finishes setting up. For example, a worker that reads input and prints results may have no reason to delete files or start another program. We will add a 'pledge()' system call to xv6 so a program can give up access to selected system calls. The kernel will enforce those restrictions even if the program later tries to perform a blocked operation. This project connects system call dispatch with process creation and inheritance.

## Done Means

For the demo, we are going to build and run our test/programs in xv6 from: 
1. A worker program calls 'pledge()' to restrict dangerous system calls (such as 'unlink' and 'exec'), then should read a file and write output normally, and finally exit with status 0.
2. A tester program calls 'pledge()' and then attempts a blocked system call, and the kernel denies it ('pledge' returns '-1' and prints a clear denial message). The child inherits the same restriction and block the system call, once called. 
3. Running 'lab6test' prints 'All Lab 6 Tests Passed' and our baseline tests still pass.


## Design

- New System Call: 'int pledge(uint64 allowed_mask)' (using argaddr / argument extraction in 'sysproc.c' and wired through 'syscall.h', 'syscall.c', and 'user/usys.pl'/ 'user/user.h'). 
- Proces state ('proc.h'): Add 'uint64 pledge_mask' and 'int pledged' to struct proc (with 'pledged == 1' meaning restrictons are active). 
- Once 'pledged' is set, calling 'pledge()' again can only further restrict permissions ('new_mask = p->pledge_mask & allowed_mask'), never add a previously dropped system call. 

Files and functions changes:
- 'kernel/proc.h': Add 'pledge_mask' and 'pledged' fields to 'struct proc'
- 'kernel/proc.c': Initialize fields in 'allocproc()', copy 'pledge_mask' and 'pledged' to child processes in 'fork()' holding p-> lock to enforce restrictions safely. 
- 'kernel/syscall.c': Check 'p->pledge_mask' and 'syscall()' before invoking 'syscalls[num]()'; if disallowed, set 'p->trapframe->a0 = -1' and log/print blocked call without running the handler. 
- 'kernel/sysproc.c': Implement 'sys_pledge()' 
- 'user/lab6test.c': Test allowed work, blocked syscalls, montonic tightening, 'fork() inheritance', and 'usertests' compatability. 

## What Can Go Wrong

- A worker could leave out a syscall it needs and block its own normal work. The worker's allowlist will include the calls it needs.
- On a multicore system, a child could start running before its restrictions are copied. We will copy both policy fields before child is marked as runnable. 
- Mask could contain bits that don't correspond to valid syscalls. 'pledge()' should reject those masks with -1.

## An Alternative

An alternative is to create a denylist where caller states the syscalls it wants to block instead of allow. This alternative would simplify the configuration for a program that has more syscall access.
Our choice of an allowlist lets the worker list what it needs. This is equivalent to denying every syscall outside that list.

## Testing

The 'user/lab6test.c' test:
- Normal execution of a pledged process using allowed system calls
- Refusal/failure when a pledged process calls a disallowed system calls and returns -1 and that the verified action did not happen.
- Verifying that a second 'pledge()' cannot re-enable a dropped permission
- Verifying that 'fork()' children inherits the parent's 'pledge' restrictions
- Running 'user/lab6test' with one command and prints "ALL LAB 6 TESTS PASSED".

Measurement: Count how many syscall attempts were blocked ('blocked_count') and compare 'usertests -q' pass/fail status before and after our changes. 

Baseline: usertests -q passes today; cowtest and fattest do not pass on the starter code. 

## Fallback

<n/a>
