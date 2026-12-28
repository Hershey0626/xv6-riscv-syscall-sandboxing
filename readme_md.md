# Lab 6: Syscall Sandboxing (`xv6-riscv`)

An implementation of allowlist-based system call sandboxing for `xv6-riscv` via a new `pledge()` system call. After setup, a process can permanently drop unneeded system calls, with restrictions enforced at dispatch time in the kernel and inherited safely across `fork()`.

- **Course / Section:** Practical section `PRA0101`
- **Partners:**
  - Xinrou Zhang (`Zha15925`)
  - Harshita Srikanth (`srika149`)
- **Additional Docs:** [`PROPOSAL.md`](PROPOSAL.md) · [`Notes.md`](Notes.md) · [`LICENSE`](LICENSE)

---

## Overview

A program may need fewer permissions after it finishes setting up. For example, a worker that only reads input and prints results has no reason to delete files or execute another program.

This project adds:

```c
int pledge(uint64 allowed_mask);
```

- **Allowlist bitmask:** Bit `N` set in `allowed_mask` means syscall `N` is permitted.
- **Separate `pledged` flag:** Stored alongside `pledge_mask` in `struct proc` so a mask of `0` is never confused with an unpledged process.
- **Monotonic tightening:** Once `pledged == 1`, subsequent `pledge()` calls intersect permissions (`p->pledge_mask &= allowed_mask`) and can never re-enable a previously dropped syscall.
- **Input validation:** `sys_pledge()` validates the mask before mutating process state and returns `-1` if out-of-range bits are set or if required syscalls (`exit`, `pledge`) are omitted.
- **Enforcement & denial:** `syscall()` checks the mask before invoking `syscalls[num]()`. Blocked calls return `-1`, log a denial message, and never execute the handler.
- **Multicore-safe inheritance:** `fork()` copies `pledged` and `pledge_mask` to the child while holding locks and before marking it `RUNNABLE`. `freeproc()`/`allocproc()` reset both fields so reused process slots start clean.

> **Known limitation:** The pledge mask survives `exec` and operates per syscall rather than per argument.

---

## Key Files Modified / Added

| File | Changes |
| --- | --- |
| `kernel/proc.h` | Added `int pledged` and `uint64 pledge_mask` to `struct proc`. |
| `kernel/proc.c` | Initialized/reset pledge fields in `allocproc()`/`freeproc()` and copied them to children in `fork()` before marking `RUNNABLE`. |
| `kernel/sysproc.c` | Implemented `sys_pledge()` with validation and monotonic `&=` narrowing. |
| `kernel/syscall.h` | Added syscall number `SYS_pledge`. |
| `kernel/syscall.c` | Registered `sys_pledge` in `syscalls[]` and enforced the allowlist in `syscall()` prior to dispatch. |
| `user/usys.pl` | Added `entry("pledge");` to generate the user-space stub. |
| `user/user.h` | Added `int pledge(uint64);` declaration. |
| `user/lab6test.c` | Added self-contained test suite covering allowed calls, blocked calls, invalid masks, monotonic tightening, and `fork()` inheritance. |
| `Makefile` | Added `_lab6test` to `UPROGS`. |

---

## Building and Running

You will need a RISC-V `newlib` toolchain from [riscv/riscv-gnu-toolchain](https://github.com/riscv/riscv-gnu-toolchain) and `qemu` compiled for `riscv64-softmmu` in your `PATH`.

```sh
# Build and boot xv6
make qemu

# Build and boot with 8 CPUs (multicore inheritance verification)
make CPUS=8 qemu
```

Inside the xv6 shell:

```sh
lab6test
usertests -q
```

---

## Testing & Results

- **`lab6test`:** Prints `ALL LAB 6 TESTS PASSED` (with 12 denial lines printed in one run for intentionally blocked syscalls).
- **`make CPUS=8 qemu`:** `lab6test` passed on all 5 consecutive runs.
- **`usertests -q`:** `ALL TESTS PASSED` (`usertrap` lines are expected output from tests that fault intentionally).
- **`cowtest` and `fattest`:** Fail identically to the starter code (COW and FAT are not implemented), confirming no regressions.
- **Demo programs:**
  - `pledgeworker` — reads input, prints output, exits `0` with no denials.
  - `pledgebad` — attempts blocked `unlink` and `exec` calls, verifies child inheritance, and confirms widening `pledge()` is ignored.

---

## Who Did What

- **Both:** Authored `PROPOSAL.md`, ran baseline checks, and compiled `Notes.md`.
- **Xinrou Zhang:** Added `pledged` and `pledge_mask` to `struct proc` (`kernel/proc.h`) and initialization in `allocproc()` (`kernel/proc.c`); implemented `sys_pledge()` (`kernel/sysproc.c`); wired up `SYS_pledge` declarations (`kernel/syscall.h`, `user/usys.pl`, `user/user.h`).
- **Harshita Srikanth:** Enforced the sandbox in `syscall()` (`kernel/syscall.c`); copied `pledged` and `pledge_mask` in `fork()` before `RUNNABLE` (`kernel/proc.c`); built `user/lab6test.c` and wired it into `Makefile`.

---

## Upstream `xv6-riscv`

xv6 is a re-implementation of Dennis Ritchie's and Ken Thompson's Unix Version 6 (v6). xv6 loosely follows the structure and style of v6, but is implemented for a modern RISC-V multiprocessor using ANSI C.

### Acknowledgments

xv6 is inspired by John Lions's *Commentary on UNIX 6th Edition* (Peer to Peer Communications; ISBN: 1-57398-013-7; 1st edition, June 14, 2000). See also <https://pdos.csail.mit.edu/6.1810/>, which provides pointers to online resources for v6.

The following people have made contributions: Russ Cox (context switching, locking), Cliff Frey (MP), Xiao Yu (MP), Nickolai Zeldovich, and Austin Clements.

Additional bug reports and patches contributed by: Abhinavpatel00, Takahiro Aoyagi, Marcelo Arroyo, Hirbod Behnam, Silas Boyd-Wickizer, Anton Burtsev, carlclone, Ian Chen, clivezeng, Dan Cross, Cody Cutler, Mike CAT, Tej Chajed, Asami Doi, Wenyang Duan, echtwerner, eyalz800, Nelson Elhage, Saar Ettinger, Alice Ferrazzi, Nathaniel Filardo, flespark, Peter Froehlich, Yakir Goaron, Shivam Handa, Matt Harvey, Bryan Henry, jaichenhengjie, Jim Huang, Matúš Jókay, John Jolly, Alexander Kapshuk, Anders Kaseorg, kehao95, Wolfgang Keller, Jungwoo Kim, Jonathan Kimmitt, Eddie Kohler, Vadim Kolontsov, Austin Liew, Bruce Lowekamp, l0stman, Pavan Maddamsetti, Imbar Marinescu, Yandong Mao, Matan Shabtay, Hitoshi Mitake, Carmi Merimovich, mes900903, Mark Morrissey, mtasm, Joel Nider, Hayato Ohhashi, OptimisticSide, papparapa, phosphagos, Harry Porter, Greg Price, Zheng qhuo, Quancheng, RayAndrew, Jude Rich, segfault, Ayan Shafqat, Eldar Sehayek, Yongming Shen, Fumiya Shigemitsu, snoire, Taojie, Cam Tenny, tyfkda, Warren Toomey, Stephen Tu, Alissa Tung, Rafael Ubal, unicornx, Amane Uehara, Pablo Ventura, Luc Videau, Xi Wang, WaheedHafez, Keiichi Watanabe, Lucas Wolf, Nicolas Wolovick, wxdao, Grant Wu, x653, Andy Zhang, Jindong Zhang, Icenowy Zheng, ZhUyU1997, and Zou Chang Wei.

### Error Reports

Please send errors and suggestions regarding upstream xv6 to Frans Kaashoek and Robert Morris (`kaashoek,rtm@mit.edu`). The main purpose of xv6 is as a teaching operating system for MIT's 6.1810, so upstream is more interested in simplifications and clarifications than new features.

### License

`xv6-riscv` is distributed under the MIT License—see [`LICENSE`](LICENSE).