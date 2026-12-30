# PageSim: project brief

| | |
|---|---|
| **Project** | PageSim: Page Replacement and Virtual Memory Simulator |
| **Course** | CS233AI Data Structures, Experiential Learning (Lab), 2026-27 |
| **Team** | Tanish M, VarunSingh Jamadar |
| **Guide** | Prof. Swetha S, Assistant Professor, Department of ISE, RVCE |
| **Backend** | C11, with no external data-structure libraries |
| **Frontend** | HTML, CSS and JavaScript, with no framework |

## 1. Summary

PageSim simulates page replacement, address translation and thrashing. It has nine
replacement algorithms, each built on a suitable data structure. The main result
is that the data structure matters as well as the algorithm: two versions of LRU
evict the same pages, but at 512 frames one is 5.4 times faster.

## 2. Problem

A process can use more pages than memory can hold. When it touches a page that is
not in memory, a **page fault** occurs and the page is loaded from disk. If
memory is full, another page (the **victim**) must be evicted.

A memory access takes nanoseconds and a page fault takes milliseconds, so a good
choice of victim has a large effect on speed. The choice also has to be cheap to
make. This gives two separate questions:

1. Which algorithm causes the fewest faults?
2. Which data structure lets that algorithm decide quickly?

## 3. How the lab requirements are met

| Requirement | In PageSim |
|---|---|
| Backend in C | The engine, data structures, JSON interface and web server |
| Frontend | A web interface with seven pages, and a console menu |
| 3 to 4 data structures | Nine: circular queue, deque, stack, doubly linked list, circular linked list, hash map, indexed heap, N-ary tree and arrays |
| 4 to 5 functional options | Seven: step through, compare, Belady's anomaly, address translation, working set, thrashing and speed |

## 4. Architecture

![System architecture](images/architecture.png)

- The **pager** (`src/core/pager.c`) owns the frames, the dirty bits and a hash
  map from page to frame.
- A **policy** (`src/core/policy.h`) is a set of function pointers: `on_hit`,
  `on_load`, `victim`, `on_evict`, `describe` and `destroy`. Each algorithm
  provides its own. The pager does not know which algorithm is in use.
- The **MMU** (`src/vm/mmu.c`) adds the TLB, page table and timing.
- The **frontend** sends a request to the C server, gets JSON back and draws it.
  The simulation runs only in C.

For each reference the pager does the following:

1. Look up the page in the hash map.
2. On a hit, tell the policy, and set the dirty bit for a write.
3. On a fault with a free frame, use that frame.
4. On a fault with full memory, ask the policy for a victim. If the victim is
   dirty, count a write-back.
5. Load the new page and tell the policy.

## 5. Data structures

| Structure | File | Used for | Why it fits |
|---|---|---|---|
| Circular queue | `ds/queue.c` | FIFO, CPU ready queue, disk queue | The oldest item is always at the front, with no shifting |
| Stack | `ds/stack.c` | First version of LRU | The bottom is the least recently used page, but searching takes O(f) |
| Hash map | `ds/hashmap.c` | Pager, LRU, Clock, heaps, working set | Finds a page in O(1) expected time |
| Doubly linked list | `ds/dlist.c` | LRU, TLB | A known node is removed in O(1) |
| Circular linked list | `ds/clist.c` | Clock, Enhanced second chance | The hand goes round without a special case at the end |
| Indexed heap | `ds/heap.c` | OPT, LFU, MFU | The victim is at the root, and any key changes in O(log f) |
| Deque | `ds/deque.c` | Working-set window | Pages enter at one end and leave at the other |
| N-ary tree | `vm/page_table.c` | Multi-level page table | Unused regions need no lower-level table |
| Arrays | several | Frames, Aging counters, flat and inverted tables | Direct access by index |

## 6. Algorithms

*f* is the number of frames. Hash costs are expected costs.

| Algorithm | Victim | On a hit | On a fault |
|---|---|---|---|
| FIFO | The page loaded first | O(1) | O(1) |
| Optimal | The page needed farthest in the future | O(log f) | O(log f) |
| LRU (stack) | The page unused for the longest time | O(f) | O(f) |
| LRU (hash map + list) | The same page as the stack version | O(1) | O(1) |
| Clock | The first page with reference bit 0 | O(1) | O(f) worst, O(1) amortised |
| Enhanced second chance | Prefers a page that is unused and clean | O(1) | O(f) worst |
| LFU | The page with the fewest uses | O(log f) | O(log f) |
| MFU | The page with the most uses | O(log f) | O(log f) |
| Aging | The page with the smallest 8-bit history | O(f) | O(f) |

Optimal needs the future, so it serves only as a lower bound. It finds every next
use in one pass from right to left before the run.

## 7. Virtual memory features

- **Address translation:** an address is split into a page number and an offset.
- **Page tables:** single-level, multi-level (2 or 3 levels), hashed and inverted.
- **TLB:** the same LRU cache that is used for LRU replacement.
- **Effective access time:** EAT = h(t + m) + (1 − h)(t + L·m + m), where h is the
  TLB hit ratio, t the TLB time, m the memory time and L the average number of
  page table references in a walk.
- **Working set:** the distinct pages used in the last Δ references.
- **Thrashing:** several processes share the frames, one CPU and one disk, with
  equal or proportional allocation and local or global replacement.

## 8. Results

### Page faults on the textbook string

`7,0,1,2,0,3,0,4,2,3,0,3,2,1,2,0,1,7,0,1`

| Algorithm | 3 frames | 4 frames |
|---|---:|---:|
| FIFO | 15 | 10 |
| Optimal | 9 | 8 |
| LRU (both versions) | 12 | 8 |
| Clock | 14 | 9 |
| Enhanced second chance | 14 | 9 |
| LFU | 13 | 9 |
| MFU | 15 | 12 |
| Aging | 12 | 8 |

### Belady's anomaly

On `1,2,3,4,1,2,5,1,2,3,4,5`, FIFO, Clock, Enhanced second chance and MFU rise from
9 to 10 faults when the frames increase from 3 to 4. LRU and Optimal can never do
this, because the pages they hold with *f* frames are always held with *f* + 1.

![Belady's anomaly page](images/belady.png)

### Speed

Median time per reference in nanoseconds, over five runs of 20,000 references:

| Algorithm | 8 frames | 512 frames |
|---|---:|---:|
| FIFO | 12.1 | 16.4 |
| LRU (hash map + list) | 23.1 | 40.9 |
| LRU (stack) | 23.8 | 220.7 |
| Aging | 27.9 | 773.1 |

These come from one laptop (AMD Ryzen 7 7840HS, Windows 11, GCC 16.2). The growth
matters more than the exact values.

### Thrashing

With 48 frames, LRU, local replacement and equal allocation:

| Processes | Frames needed by working sets | Fault rate | CPU use |
|---:|---:|---:|---:|
| 6 | 32.7 | 2.26% | 96.6% |
| 8 | 43.6 | 4.24% | 90.9% |
| 9 | 49.0 | 14.30% | 34.9% |
| 14 | 76.3 | 44.10% | 11.3% |

CPU use collapses when the working sets no longer fit in 48 frames. With global
replacement the fall is gradual, and CPU use is still 88.3% at 9 processes.

## 9. Testing

`tests/test_all.c` has 226 checks in 23 groups. They cover:

- the data structures, and the textbook answers for FIFO, LRU and Optimal
- equal victims from both LRU versions on a 2,000-reference string
- Optimal never being beaten, on random strings
- page tables and TLB agreeing with memory, checked at regular intervals
- working sets, frame allocation and the shape of the thrashing curve
- rejection of bad input and of unsafe file paths

## 10. JSON interface

All requests use GET. Bad input returns status 400 with a message.

| Address | Result | Example |
|---|---|---|
| `/api/algorithms` | Algorithms and page tables | |
| `/api/generate` | A generated reference string | `?gen=locality&n=30&pages=10&seed=42` |
| `/api/simulate` | Every step of one algorithm | `?alg=lru&frames=3&refs=7,0,1,2` |
| `/api/compare` | Totals for all algorithms | `?frames=3&refs=7,0,1,2` |
| `/api/belady` | Faults for each number of frames | `?max_frames=7&refs=1,2,3,4` |
| `/api/workingset` | Working-set sizes and members | `?delta=4&refs=7,0,1,2` |
| `/api/thrashing` | CPU use for each number of processes | `?frames=48&scope=local` |
| `/api/benchmark` | Time per reference | `?n=20000` |

## 11. Limitations

- **Aging drawing:** when several pages share the smallest counter, the Step
  through page can highlight a different page from the one evicted. The frame
  table and the fault count are correct, because they come from the C engine.
- **Linux:** the build needs an extra option, given in the [setup guide](SETUP.md#linux).
- **Input:** reference strings are typed or generated, not recorded from programs.
- **Thrashing model:** write-backs and context switches take no time.
- **Inverted page table:** it is searched linearly.
- **Server:** it handles one request at a time and is meant for local use only.

## 12. Future scope

- Read traces recorded from real programs
- Adjust each process's frames by its page-fault frequency
- Model shared pages and copy-on-write
- Put a hash table in front of the inverted page table
