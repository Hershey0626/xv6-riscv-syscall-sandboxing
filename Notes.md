## Syscall Sandboxing: xv6-riscv pledge

### Design decisions
- The mask and a seperate 'pledged' flag live in 'struct proc'. The flag is seperate because a mask of 0 would otherwise mean both "never pledged" and "block everything."
- Bit N set means syscall N is allowed.
- 'syscall()' checks the mask before dispatch, so a blocked call returns -1 and its handler never runs. 
- Permissions can only shrink as 'pledge()' only calls intersect ('&=').
- 'sys_pledge' validates first and returns -1 before changing anything (out-of-range bits, or a mask missing 'pledge' or 'exit').
- 'kfork()' copies both fields while the child is still 'USED', so it can't run unpledged. 'freeproc()' zeroes them, so reused slots start clean. 
- Limitation: the pledge survives `exec` and works per syscall, not per argument.
- Required exit and pledge to remain available so that a sandboxed process can terminate normally and further restrict its permissions.
- Used bitwise AND to enforce monotonic permission tightening, ensuring that previously removed permissions cannot be restored.
- Chose to return -1 when an unauthorized syscall is attempted rather than terminating the process, allowing the program to handle the error.

### Testing and results 
- 'lab6test': ALL LAB 6 TEST PASSED 
- 'make CPUS=8 qemu': 'lab6test' passed on all 5 consecutive runs 
- `usertests -q`: ALL TESTS PASSED (the 'usertrap' lines are expected output from tests that fault on purpose).
- 'cowtest' and 'fattest': fail exactly as on the starter code (COW and FAT not implemented), so no regression.
- Demo: 'pledgeworker' (reads and prints, exits 0, no denials) and 'pledgebad' (unlink and exec blocked, child inherits, widening pledging ignored). 'lab6test' printed 12 denials lines in one run. 

### Bugs we hit
- Some tests false-passed before 'pledge()' existed in the kernel, returning -1, even though nothing was working. We confirmed it still passed once 'sys_pledge()' worked. 
- Had to narrow 'getpid' as in one test, when we narrowed the mask, 'write' was blocked entirely, so could not print its own results. 
- The 'exec' test could pass by accident: if 'exec' was not blocked, child turns into 'echo' and exited normally. If 'exec' blocked, exits with 7.  
- Encountered patch conflicts when transferring the implementations from branch into main because different code serving the same purpose was commited by both of us.

### AI use
- Asked for a draft for 'lab6test' and any other edge cases our own tests missed. It added tests for invalid masks on an already-pledged process, grandchild inheritance, and stale state in reused proc slots. 
- Verified if rejecting a mask that lacks 'pledge' or 'exit' was the right move, and what is the difference in rejecting and asking kernel to add it by itself.
- Helped draft the demo programs to showcase the varying edge cases to show TA. 

- Used AI to brainstorm potential project ideas and evaluate their feasibility within the project scope.
- Used AI to assist with debugging compilation issues, Git commands, repository management, and merge conflicts.
- Asked AI to analyse trade-offs between the different ways to handle exit() and pledge() syscalls.

### Who did what
- Both - Construct PROPOSAL.md
- Xinrou - Add pledge_mask and pledged to struct proc in kernel/proc.h, and initialize them in allocproc() (kernel/proc.c)
- Xinrou - Implement sys_pledge() in kernel/sysproc.c.
- Xinrou - Wire up the system call numbers/declarations (syscall.h, user/usys.pl, user/user.h)
- Harshita - Enforce the sandbox in syscall() (kernel/syscall.c) before dispatching syscalls[num]()
- Harshita - Copy pledge_mask and pledged in fork() (kernel/proc.c) before the child becomes RUNNABLE so multi-core (CPUS=8) children can't race with state initialization or escape the sandbox.
- Harshita - Build user/lab6test.c (and wire it into Makefile) 
- Both - Run/make Baseline checks and see if passes
- Both - Construct Notes.md
