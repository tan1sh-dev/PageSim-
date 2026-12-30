# Demo guide

This script takes about 10 minutes. For a 5-minute demo, do parts 1, 2, 3 and 7.

## Before the demo

1. Build the project and run `.\pagesim_tests.exe`. It should end with
   `226 checks passed, 0 failed`.
2. Run `.\pagesim.exe serve` from the project folder and open
   <http://127.0.0.1:8080>.
3. Open the **Speed** page and run it once, to check the timing on your laptop.
4. Set the browser zoom so that the whole frame table is visible.
5. Keep a second terminal open in the project folder as a backup.

The links below work only while the server is running on port 8080.

## Script

### 1. Introduction (1 minute)

> "When memory is full, the operating system must evict a page to load a new one.
> We built nine algorithms that choose this page, each on a data structure we wrote
> in C. The browser only draws the results. All the simulation runs in C."

### 2. Step through (2 minutes)

[Open LRU with 3 frames](http://127.0.0.1:8080/#/simulate?alg=lru&frames=3&refs=7,0,1,2,0,3,0,4,2,3,0,3,2,1,2,0,1,7,0,1).
The page opens at the last reference, so drag the slider to the left end first.

- Press **Next** to reference 4. Page 2 causes a fault and page 7 is evicted.
- At reference 5, page 0 is a hit and moves to the front of the list.
- At reference 6, page 1 is evicted, because it is at the tail.
- Move the slider to the end: **12 faults, 8 hits**.
- Change the algorithm to **FIFO** (15 faults), **Clock** and **Optimal** (9 faults)
  to show the queue, the circular list and the heap.

> "The page at the marked end of the list is the next victim. The hash map finds
> any page's node directly, so no search is needed."

### 3. Compare (1 minute)

[Open Compare](http://127.0.0.1:8080/#/compare?frames=3&refs=7,0,1,2,0,3,0,4,2,3,0,3,2,1,2,0,1,7,0,1).

- FIFO 15, Clock 14, LFU 13, LRU 12, Optimal 9.
- The dashed line is Optimal. No algorithm can go below it.
- Press **With writes** and look at the write-backs: Enhanced second chance has 2,
  while Clock has 3, because it prefers to evict clean pages.

![Compare page](images/compare.png)

### 4. Belady's anomaly (1 minute)

[Open Belady's anomaly](http://127.0.0.1:8080/#/belady?refs=1,2,3,4,1,2,5,1,2,3,4,5&max_frames=7).

- FIFO rises from **9 faults with 3 frames to 10 with 4**.
- LRU and Optimal never rise.

> "More memory can make FIFO worse. LRU and Optimal are safe, because the pages
> they keep with fewer frames are always kept with more frames too."

### 5. Address translation (2 minutes)

[Open Address translation](http://127.0.0.1:8080/#/vm). The default input has ten
16-bit addresses with 256-byte pages.

- Take address `0x3A10`. The page number is `0x3A` = 58 and the offset is `0x10`.
- It is loaded in frame 2, so the physical address is 2 × 256 + 16 = `0x0210`.
- Effective access time is **240 ns** without faults and about **7.2 ms** with them.
- In the comparison, the two-level table uses 448 bytes and the flat table 1,024.

![Address translation page](images/address-translation.png)

### 6. Working set and thrashing (2 minutes)

[Open Working set](http://127.0.0.1:8080/#/workingset?refs=7,0,1,2,0,3,0,4,2,3,0,3,2,1,2,0,1,7,0,1&delta=4)
and select a bar to see the pages in the window. The average size is 3.2 and the
maximum is 4.

![Working set page](images/working-set.png)

[Open Thrashing](http://127.0.0.1:8080/#/thrashing).

- CPU use is **90.9% with 8 processes and 34.9% with 9**.
- At 9 processes the working sets need 49 frames, but there are only 48.
- Switch the replacement scope to **Global**. CPU use at 9 processes is now 88.3%.

![Thrashing page](images/thrashing.png)

### 7. Speed (1 minute)

Open the **Speed** page and press **Run benchmark**.

- Compare the two LRU lines. The stack version rises with the number of frames, and
  the hash map version stays much lower.
- On our laptop, at 512 frames: 220.7 ns against 40.9 ns, or 5.4 times faster.

> "Both versions evict exactly the same pages. Only the data structure is different."

The numbers change on every run, so describe the shape of the lines and not the
exact values.

![Speed page](images/speed.png)

### 8. Error handling (optional)

Type `1,a,3` as the reference string. The page reports that reference #2 is not a
valid page number.

## If something goes wrong

If the browser or server fails, show the same results in the terminal:

```powershell
.\pagesim.exe run lru 3 "7,0,1,2,0,3,0,4,2,3,0,3,2,1,2,0,1,7,0,1"
.\pagesim.exe compare 3 "7,0,1,2,0,3,0,4,2,3,0,3,2,1,2,0,1,7,0,1"
.\pagesim.exe belady "1,2,3,4,1,2,5,1,2,3,4,5"
```

For thrashing, run `.\pagesim.exe`, choose 5, and press Enter. If port 8080 is
busy, run `.\pagesim.exe serve 9000` and change the port in the links.

**Avoid during the demo:** the Aging drawing with a page repeated many times. When
counters are equal, it can highlight a different page from the one evicted. The
frame table is correct.

## Likely viva questions

**Why did you write LRU twice?**
To separate the algorithm from its data structure. The faults are the same, but the
stack takes O(f) per reference and the hash map with a list takes O(1).

**Why is the linked list doubly linked?**
To remove a node in O(1), we need its previous node. A singly linked list would have
to search for it.

**Why does the heap need a hash map?**
When a page is used again, its key changes. The hash map gives its position in the
heap. Without it, finding the page would take O(f).

**Why is Clock O(1) amortised if one search can visit every frame?**
Each step of the hand clears one reference bit, and each reference sets at most one.
Over the whole run, the number of steps cannot exceed the number of bits set by much.

**Can Optimal be used in a real system?**
No. It needs the future references. It is used here as a lower bound.

**Why do LRU and Optimal not show Belady's anomaly?**
They are stack algorithms. The pages held with f frames are a subset of those held
with f + 1 frames.

**What happens when a dirty page is evicted?**
It must be written to disk first. PageSim counts this as a write-back.

**How does the hash map handle collisions?**
By separate chaining. When it is more than 75% full it grows and all keys are placed
again.

**What causes thrashing?**
The working sets need more frames than are available. Processes keep faulting, wait
for the disk, and leave the CPU idle.

**How do you know the results are correct?**
The tests compare them with textbook answers, check that both LRU versions choose the
same victims, and check that no algorithm beats Optimal.

**How would you add a new algorithm?**
Write one file with the policy functions and register it in `policy.h` and
`policy.c`. The pager does not change.
