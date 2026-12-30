# PageSim: project report notes

Course: CS233AI Data Structures and Applications.
Topic: page replacement in virtual memory.

## 1. Problem

A process uses more pages than there are physical frames. When it touches a
page that is not in memory (a **page fault**), the operating system must load
it from disk. If all frames are full, one resident page must be evicted. The
replacement algorithm chooses that page. A fault costs milliseconds while a
memory access costs nanoseconds, so a better choice directly makes programs
faster.

## 2. Design

The engine is split so that each algorithm only decides *which page to evict*:

```
reference --> MMU --> TLB (LRU cache) --miss--> page table --> pager
                                                                 |
                                         fault & memory full --> policy.victim()
```

- **Pager** (`core/pager.c`) owns the frames, a hash map from page to frame and
  each frame's dirty bit. On a fault it uses a free frame or asks the policy
  for a victim, and counts a write-back if the victim was dirty.
- **Policy** (`core/policy.h`) is an interface with five callbacks: `on_hit`,
  `on_load`, `victim`, `on_evict` and `describe`. Each algorithm in `src/algo/`
  implements it with its own data structure.
- **MMU** (`vm/mmu.c`) adds the TLB, a page table and timing, so the effective
  access time comes out of the simulation itself.

## 3. Data structures and complexity

f = number of frames, n = length of the reference string.

| Algorithm | Structure | Hit | Fault | Why this structure |
|---|---|---|---|---|
| FIFO | Circular queue | O(1) | O(1) | Victim is always the oldest load: the front |
| OPT | Max-heap keyed on next use; hash map for positions | O(log f) | O(log f) | Victim is the maximum next-use; next-use table precomputed right-to-left in O(n) with a hash map |
| LRU (stack) | Stack | O(f) | O(f) | Textbook version: find the page, pull it out, push on top |
| LRU (hash) | Hash map + doubly linked list | O(1) | O(1) | Hash map finds the node; DLL unlinks and relinks in O(1) |
| Clock | Circular linked list | O(1) | O(f) worst, O(1) amortised | The hand only moves forward; each bit is cleared at most once per set |
| Enhanced clock | Circular linked list | O(1) | O(f) | At most four passes round the circle |
| LFU / MFU | Indexed binary heap | O(log f) | O(log f) | Count changes need decrease/increase-key, so the heap tracks positions in a hash map |
| Aging | Array of 8-bit counters | O(f) | O(f) | Every tick shifts every counter |

The **Speed** page measures these costs. As frames grow, the stack LRU gets steadily
slower per reference while the hash map LRU stays flat, even though both evict
exactly the same pages (a test checks this).

### Page tables

| Kind | Structure | Memory | References per lookup |
|---|---|---|---|
| Single-level | Array over all virtual pages | Grows with the whole address space | 1 |
| Multi-level | N-ary tree (Unit IV) | Only tables in use are allocated | one per level |
| Hashed | Hash table with chaining | Grows with pages in use | 1 + chain length |
| Inverted | Array indexed by frame | Grows with physical memory | linear search here |

## 4. OS concepts demonstrated

- **Belady's anomaly:** FIFO, Clock and MFU can fault more with more frames.
  LRU and OPT are stack algorithms (the pages held with f frames are a subset
  of those held with f + 1), so their curves never rise.
- **Dirty bit:** evicting a modified page needs a disk write first. Enhanced
  second chance prefers clean victims to avoid it.
- **TLB and EAT:** EAT = h(t + m) + (1 − h)(t + L·m + m), where L is the
  number of page-table references per walk. The simulator reports the formula
  value and the measured value, with and without fault time.
- **Working set:** WS(t, Δ) is computed with a sliding-window deque and a hash
  map of counts, in O(1) per reference.
- **Thrashing:** d processes share F frames, with a round-robin CPU and a FIFO
  paging disk. CPU utilisation rises with d, then collapses once the sum of
  working-set sizes exceeds F. With the defaults (48 frames, about 6 pages of
  locality each), the collapse happens at 9 processes, where the working sets
  first exceed 48 frames.

## 5. Testing

`tests/test_all.c` contains 226 checks:

- each data structure on its own, including heap order under random deletes
- textbook fault counts for FIFO, LRU and OPT with 3 and 4 frames
- Belady's anomaly found for FIFO and absent for LRU and OPT
- both LRU implementations give the same victims on 20 frame counts
- OPT is never beaten by any algorithm, on random strings
- page table and TLB always agree with what is in memory, for all 4 table kinds
- address translation arithmetic
- working-set sizes, frame allocation, and the shape of the thrashing curve
- the API rejects malformed input with 400, and the server refuses `..` paths

## 6. Possible extensions

- Page-fault-frequency (PFF) frame allocation
- Read reference strings from real program traces (for example valgrind lackey output)
- Copy-on-write and shared pages between processes
