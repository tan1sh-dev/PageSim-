# PageSim: Page Replacement and Virtual Memory Simulator

PageSim shows how an operating system decides which page to remove from memory
when a new one is needed. It has nine page replacement algorithms, each built on
a data structure written by hand in C. A web interface shows every decision step
by step.

Experiential Learning project for **CS233AI Data Structures**, Department of
Computer Science and Engineering, RV College of Engineering, Bengaluru.

- **Team:** Tanish M and VarunSingh Jamadar
- **Guide:** Prof. Swetha S, Assistant Professor, Department of ISE, RVCE

![Step through page running LRU on the textbook string](docs/images/step-through.png)

## Quick start (Windows)

You need `gcc` and `mingw32-make`. The [setup guide](docs/SETUP.md) shows how to
install them.

```powershell
git clone https://github.com/tan1sh-dev/PageSim-.git
cd PageSim-
mingw32-make
.\pagesim_tests.exe
.\pagesim.exe serve
```

Open <http://127.0.0.1:8080>. Press Ctrl+C in the terminal to stop the server.

Run the server from the project folder, because it looks for `frontend` there.
For Linux, see the [setup guide](docs/SETUP.md#linux): the build needs one extra
option.

## Documents

| Document | Contents |
|---|---|
| [Setup guide](docs/SETUP.md) | Installing the tools, building, running and fixing common problems |
| [Project brief](docs/PROJECT_BRIEF.md) | Problem, design, data structures, algorithms, results and limitations |
| [Demo guide](docs/DEMO_GUIDE.md) | A timed demo script with expected results, and viva questions |
| [PBL report (PDF)](docs/PageSim_PBL_Report.pdf) | The full report in the college format ([Word version](docs/PageSim_PBL_Report.docx)) |
| [Report notes](docs/report.md) | Early design notes. Where they differ, follow the project brief |

## Features

| Page | What it shows |
|---|---|
| Step through | The frame table, one reference at a time, with a drawing of the data structure |
| Compare | All nine algorithms on the same input, with Optimal as the lower bound |
| Belady's anomaly | Page faults against the number of frames |
| Address translation | Address split, TLB hits, page table walks and effective access time |
| Working set | The pages used in the last Δ references |
| Thrashing | CPU and disk use as processes are added |
| Speed | Measured time per reference from 8 to 512 frames |

Each page keeps its inputs in the web address, so a run can be bookmarked.

## Algorithms and data structures

*f* is the number of frames. Costs that depend on hashing are expected costs.

| Algorithm | Data structure | Cost per reference |
|---|---|---|
| FIFO | Circular queue | O(1) |
| Optimal (OPT) | Indexed max-heap on next use | O(log f) |
| LRU (stack) | Stack | O(f) |
| LRU (hash map + list) | Hash map and doubly linked list | O(1) |
| Clock (second chance) | Circular linked list | O(1) amortised |
| Enhanced second chance | Circular linked list with (reference, modify) bits | O(f) worst case |
| LFU | Indexed min-heap on use count | O(log f) |
| MFU | Indexed max-heap on use count | O(log f) |
| Aging | Array of 8-bit counters | O(f) |

The project also uses a deque for the working-set window and an N-ary tree for
the multi-level page table.

## Console commands

```powershell
.\pagesim.exe                                                # menu
.\pagesim.exe help                                           # commands and algorithm keys
.\pagesim.exe run lru 3 "7,0,1,2,0,3,0,4,2,3"                # frame table
.\pagesim.exe compare 3 "7,0,1,2,0,3,0,4"                    # all algorithms
.\pagesim.exe belady "1,2,3,4,1,2,5,1,2,3,4,5"               # faults against frames
.\pagesim.exe serve 9000                                     # web interface on another port
```

The algorithm keys are `fifo`, `opt`, `lru_stack`, `lru`, `clock`, `eclock`,
`lfu`, `mfu` and `aging`. Add `w` to a page number for a write, such as `3w`.
More inputs are in [data/examples.txt](data/examples.txt).

## Results at a glance

| Test | Result |
|---|---|
| Textbook string, 3 frames | FIFO 15, LRU 12, Optimal 9 faults |
| Belady's string, FIFO | 9 faults with 3 frames, 10 with 4 |
| LRU at 512 frames | 220.7 ns per reference with a stack, 40.9 ns with a hash map and list |
| Thrashing, 48 frames | CPU use falls from 90.9% at 8 processes to 34.9% at 9 |
| Automated tests | 226 checks in 23 groups, all passing |

The speed values are medians of five runs on one laptop (AMD Ryzen 7 7840HS,
Windows 11, GCC 16.2). They will differ on other computers.

## Project layout

```
src/
  ds/       queue, deque, stack, linked lists, hash map, heap, LRU cache
  algo/     the replacement algorithms
  core/     policy interface, pager, simulator, Belady analysis and benchmark
  vm/       page tables, TLB and address translation
  os/       reference generator, working set and thrashing model
  net/      HTTP server and JSON interface
  util/     parsing, string buffer, random numbers and timer
  main.c    console menu and commands
frontend/   HTML, CSS and JavaScript, with no framework
tests/      automated tests
data/       example inputs
docs/       guides, report and images
```
