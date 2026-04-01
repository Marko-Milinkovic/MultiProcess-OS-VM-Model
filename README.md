# Multi-Process OS Virtual Memory Model

This project is a **fixed-parameter simulation** of how a small operating system translates **virtual addresses** to **physical RAM addresses** when several processes share limited physical memory. The configuration is deliberate: each process can address a **virtual span far larger** than what RAM can hold at once, so **demand paging** is ordinary operation, **swap-backed eviction** is required when dirty data must leave memory, and **replacement** runs **often**, not only in corner cases. The implementation walks the full path a real subsystem would care about: **MMU** translation with a **PID-tagged TLB** (associative + LRU), **page faults** handled by a **pager**, **Clock** over frames, **simulated disk** for dirty victims, and **deterministic round-robin** workloads, so you can observe **faults, evictions, TLB behavior, and I/O counters** in one place. It is **not** a full OS or hardware emulator; scope matches **Version 1** in [`specs.txt`](specs.txt) (no multilevel page tables, protection enforcement, or real threads).

## Conceptual understanding of the system

Each **process** only sees **virtual addresses**. The **MMU** on the CPU translates them to **physical** frame numbers and byte offsets. It consults the **TLB** first (a small, fast cache of recent `(process, virtual page → physical frame)` mappings). On a **TLB miss**, the MMU walks that process’s **page table** in memory. If the virtual page is **not resident**, a **page fault** is delivered to the **pager** (OS logic): it may place the page into a **free frame**, or **evict** another process’s page, writing it to **disk (swap)** if dirty and then satisfy the fault. **RAM** holds only a fixed set of **frames** shared by all processes; most virtual pages live on disk or are unmapped until first touch.

The diagram below depicts the **full implemented model** as a single flowchart: **every scenario** that can arise while handling a virtual access is represented by a path through the graph, and **each node names the component** that does work in that situation. **Numbered arrows** show the **chronological order** of VA→PA translation from the initial access through completion. The three main scenarios are:

- **TLB hit** (fast path): steps 1–3 jump straight to 12.
- **TLB miss, page present**: steps 1–5 walk the page table, fill the TLB, then 12.
- **TLB miss, page fault**: steps 1–5 discover the page is not in RAM; the **pager** runs 6–11 (evicting a victim via **Clock** if RAM is full, swapping dirty pages to disk, loading the demanded page), then 12.

```mermaid
flowchart TB
  subgraph Procs["Processes P0–P7 — 256 virtual pages each"]
    direction LR
    P0["P0"] --- P1["P1"] --- P2["P2"] --- Pd["···"] --- P7["P7"]
  end

  MMU["1. MMU\nreceive (pid, VA)\nextract VPN + offset"]
  TLB["2. TLB lookup (pid, VPN)\n8 entries · PID-tagged · LRU"]
  TLBHit{"hit?"}

  PT["4. Page table walk\n(current process, 256 PTEs)"]
  PTPresent{"present?"}

  Fault["6. Pager\nhandle page fault"]
  FreeFrame{"free\nframe?"}

  Clock["7. Clock replacer\nscan ref bits → pick victim"]
  Evict["8. Evict victim\nmark PTE not-present\ninvalidate victim TLB entry"]
  Dirty{"dirty?"}
  WriteSwap["9. Write dirty page → swap"]

  SwapCheck{"page in\nswap?"}
  ReadSwap["10.a Read page from swap"]
  ZeroFill["10.b Zero-fill frame (first touch)"]

  Install["11. Place page in frame\nupdate PTE + frame metadata"]
  FillTLB["Insert TLB entry\n(pid, VPN → PFN)"]

  Access["12. Form PA = PFN | offset\nread / write byte in frame"]

  Disk[("Swap / Disk")]

  Procs -->|"read / write VA"| MMU
  MMU --> TLB
  TLB --> TLBHit

  TLBHit -->|"3. HIT — PFN cached"| Access
  TLBHit -->|"3. MISS"| PT
  PT --> PTPresent
  PTPresent -->|"5. present — have PFN"| FillTLB
  PTPresent -->|"5. PAGE FAULT"| Fault

  Fault --> FreeFrame
  FreeFrame -->|"yes"| SwapCheck
  FreeFrame -->|"no — RAM full"| Clock
  Clock --> Evict
  Evict --> Dirty
  Dirty -->|"yes"| WriteSwap
  Dirty -->|"no"| SwapCheck
  WriteSwap -.->|"disk write"| Disk
  WriteSwap --> SwapCheck

  SwapCheck -->|"yes"| ReadSwap
  SwapCheck -->|"no"| ZeroFill
  ReadSwap -.->|"disk read"| Disk
  ReadSwap --> Install
  ZeroFill --> Install

  Install --> FillTLB
  FillTLB --> Access
  Access -->|"return result"| Procs
```

## Formal specifications of the model

Dense numeric reference for Version 1 (matches [`specs.txt`](specs.txt) and `include/types.hpp`).

### Processes & simulator

| Quantity | Value |
|----------|------:|
| Processes | **8** (PID **0 … 7**) |
| Scheduling | **Round-robin**: **1** memory operation per process per turn, repeat until every queue is empty |
| Workload ops | **ALLOC** (region), **READ** / **WRITE** (**1 byte** each) |

### Virtual address space & page tables

| Quantity | Value |
|----------|------:|
| Virtual address width | **16** bits → `uint16_t` |
| Layout | **VPN 8** \| **offset 8** → `vpn = va >> 8`, `offset = va & 0xFF` |
| Page / frame size | **256** bytes (**2⁸**) |
| Virtual pages per process | **256** (**2⁸** VPNs) |
| VA per process | **64 KiB** |
| Linear page table | **256** PTEs per process (one row per VPN) |
| Aggregate VA (all processes) | **8 × 64 KiB = 512 KiB** mapped conceptually vs **4 KiB** RAM → heavy over-subscription |

### Physical memory (RAM)

| Quantity | Value |
|----------|------:|
| Frames | **16** (**2⁴**), PFN **0 … 15** |
| Total RAM | **16 × 256 B = 4096 B = 4 KiB** |
| Physical address width | **12** bits (low **12** bits used) |
| Layout | **PFN 4** \| **offset 8** → `pa = (pfn << 8) \| offset` |

### TLB

| Quantity | Value |
|----------|------:|
| Entries | **8** |
| Organization | **Fully associative** |
| Tag | **(PID, VPN)** — no flush on context switch |
| Replacement | **LRU** (per-entry **invalidation** on evict) |

### MMU

| Quantity | Value |
|----------|------:|
| Granularity | **Byte** read / write after successful **VA → PA** |
| Validity | Access only if VPN lies in an **allocated** region; otherwise invalid (no silent load) |

### Pager & replacement

| Quantity | Value |
|----------|------:|
| Page replacement | **Clock** over **16** physical frames |
| Bits | **Referenced** + **dirty** on frames / PTEs (Clock clears **ref** while scanning) |
| Fault resolution | Free frame if any; else **evict** one resident page (dirty → **swap write**), then **swap read** or **zero-fill** |

### Swap (simulated disk)

| Quantity | Value |
|----------|------:|
| Slot size | **256** bytes (= page size) |
| Capacity | **Unbounded** slots (allocated on demand; in-memory vector of page buffers) |
| Accounting | **1** disk **read** per page loaded from swap; **1** disk **write** per dirty eviction written out |

**Techniques and policies** reflected in code: **demand paging** (no preload on ALLOC), **write-back** style dirty handling via swap on eviction, **TLB coherency** with evictions (invalidate victim mappings), **byte-granular** accesses, and **deterministic** multi-process interleaving.

## Statistics (what the run reports)

Counters include at least: **total** accesses / **reads** / **writes**; **TLB** lookups / hits / misses / hit rate; **page faults**; pages from **zero-fill** vs **swap**; **evictions** (dirty vs clean); **disk** reads / writes; optional **per-PID** fault counts.

## Simulation run

At startup the **simulator** builds the fixed hardware model (**physical memory**, **swap**, **Clock** replacer, **TLB**, **pager**, **MMU**) and attaches **eight** `Process` objects, each with its own page table and an **ordered list of operations** (the default build uses a small **built-in demo workload** per PID).

The **main loop** is a strict **round-robin** over PID **0 → 7**: for each process that still has work, the simulator executes **exactly one** front operation, then moves to the next PID. One **cycle** is one full pass over all eight processes. This repeats until a full pass makes **no progress** ( every queue is empty and the run ends ). That interleaving is meant to **mimic time-sliced context switching** on a real CPU—each process runs a little, then another PID takes over—except here the “quantum” is fixed at **one** memory operation and there is no hardware timer or real preemption.

- **ALLOC** only updates that process’s **allocation metadata** and page-table **allocated** bits; it does **not** touch RAM, the TLB, or swap.
- **READ** / **WRITE** call the **MMU** for that PID and virtual address. Everything that happens next—TLB lookup, page-table walk, page fault, Clock eviction, swap I/O, TLB fill, and the final byte access in a frame—is already drawn step-by-step in the **flowchart** under [Conceptual understanding of the system](#conceptual-understanding-of-the-system); the run loop simply **invokes** that pipeline whenever a memory operation runs.

Optional **verbose** logging prints each operation as it is taken; when wired up, a **final statistics** block summarizes the counters listed in [Formal specifications of the model](#formal-specifications-of-the-model) (Statistics).

## Sample output

The following transcripts were produced by **running the actual `vm_sim` binary** built from this repository (same source as you have here). Only the executable path may differ on your machine.

**Workload:** the built-in demo in `Simulator::demo_workload_for` (`src/simulator.cpp`): for each PID, **ALLOC** 700 bytes at virtual address `0x1000`, then **READ** `0x1000`, `0x1100`, `0x1200`, **WRITE** `0x1005` (value depends on PID), **READ** `0x1005`. The main loop runs those operations in **round-robin** order, so you get **8** ALLOCs (no MMU traffic), then **40** memory operations (**32** reads + **8** writes).

**Commands** (after a CMake build that produces the `vm_sim` target; adjust `build/` if yours differs):

```bash
./build/vm_sim
./build/vm_sim -v
```

On Windows, the binary is often `build\vm_sim.exe` or under `build\Release\`.

### Default run (no flags)

Each process carries an ordered queue of **`OperationType` values** (`Alloc`, `Read`, `Write` in `types.hpp`) that **stand in for simple CPU memory instructions**: one **ALLOC** (reserve virtual space) followed by **five** memory ops (**three READ**s, **one WRITE**, **one READ**), as set up in `demo_workload_for`. The simulator does not decode real machine code; it just executes those operations in order when that PID’s turn comes in the round-robin loop.

1. **READ** byte at **`0x1000`**
2. **READ** byte at **`0x1100`**
3. **READ** byte at **`0x1200`**
4. **WRITE** byte at **`0x1005`** (value `pid × 3 + 7`)
5. **READ** byte at **`0x1005`**

```text

========== Virtual Memory Simulator — report ==========

Memory (MMU)
  total accesses: 40
  reads:          32
  writes:         8

TLB
  lookups:  40
  hits:     8
  misses:   32
  hit rate: 20%

Paging (Pager)
  page faults:              32
  evictions:                16
  dirty evictions:          0
  clean evictions:          16
  pages loaded (zero-fill):32
  pages loaded (swap):      0

Swap (simulated disk)
  disk reads:  0
  disk writes: 0
  swap slots:  0

========================================================
```

### Reading the report (what the numbers mean)

#### 40 accesses and 40 TLB lookups

After the eight **ALLOC** operations, the demo runs **five** memory operations **per process**: three **READ**s on `0x1000`, `0x1100`, and `0x1200`, then **WRITE** / **READ** on `0x1005`. The last two use the **same VPN** as `0x1000` (byte offset only differs). **ALLOC** never touches the MMU.

| | |
|:---|:---|
| **MMU accesses** | **8 processes × 5 ops = 40** (**32** reads + **8** writes) |
| **Matches report** | **total accesses**, **reads**, **writes** |
| **TLB lookups** | **40** (one lookup at the start of every translation) |

---

#### TLB: why 8 hits, 32 misses, and “only” 20%

The simulator schedules memory ops in **round-robin** order. That produces **five waves** of **eight** accesses (P0, then P1, … then P7, then repeat):

| Wave | What every PID does | VPN used | TLB (this run) |
|:---:|:---|:---:|:---:|
| **1** | `READ 0x1000` | `0x10` | **8 misses** |
| **2** | `READ 0x1100` | `0x11` | **8 misses** |
| **3** | `READ 0x1200` | `0x12` | **8 misses** |
| **4** | `WRITE 0x1005` | `0x10` | **8 misses** |
| **5** | `READ 0x1005` | `0x10` | **8 hits** |

**All eight TLB hits happen in wave 5**, and **only** there. None of the first **32** accesses find a matching **(PID, VPN)** line still resident in the TLB.

**Why waves 1–3 miss.** Each wave touches a **new** VPN for each process. The first access to **(PID, 0x10)** is always cold. When a process later touches **0x11** / **0x12**, the TLB has only **8** slots and uses **LRU**: older **(PID, VPN)** lines (including that process’s **0x10** entry) get **replaced** by the newer translations.

**Why wave 4 still misses.** When the **WRITE** runs, that process’s **(PID, 0x10)** mapping was evicted from the TLB during waves **2** and **3** (replaced by **0x11** / **0x12** lines). So each **WRITE** is a **miss**, walks the page table / faults as needed, then **installs** a fresh **(PID, 0x10)** TLB entry with the newest LRU timestamp.

**Why wave 5 hits.** The very next scheduled op for each PID is a **READ** on **`0x1005`**, which is **still VPN `0x10`**. The TLB line for **(PID, 0x10)** was just loaded on that same process’s **WRITE** one wave earlier and has **not** been displaced yet (no other access happened in between for that PID). Every one of those eight **READ**s is therefore a **TLB hit** (no page fault on that step).

**Why the hit rate is 20%.** **8 ÷ 40 = 20%**. The percentage looks small because **only the last wave** reuses a cached translation; the workload was chosen to **churn** the TLB across three VPNs before returning to **0x10**. That is an artifact of this trace, not a bug.

---

#### Page faults (32) vs non-faulting accesses (8)

The model uses **demand paging**: RAM starts with **no** user pages for this workload until first touch. In this run, **every TLB miss** coincides with a path that ends in a **page fault** (**32** times), and **every TLB hit** finds the page already resident (**8** times, all in wave **5**). So **40 = 32 faults + 8 fault-free accesses**, and **misses = faults** here.

---

#### Evictions (16), all clean

Each process uses **three** VPNs; **8 × 3 = 24** pages compete for **16** frames. After RAM fills, **Clock** evicts victims when a fault needs a frame. **Evictions** counts **how many times** a resident page was replaced (**16** over the run), not “distinct pages evicted once.”

**Clean evictions** mean no **swap write** for the victim; **dirty evictions = 0** matches **disk writes = 0**.

---

#### Zero-fill (32), swap (0), disk I/O (0)

| Counter | Meaning in this simulator |
|:---|:---|
| **pages loaded (zero-fill)** | Frame filled with zeros in memory (first touch, no swap image) |
| **pages loaded (swap)** | Page read **from simulated swap** into a frame |
| **disk read / write** | Swap **read** / **write** only (not zero-fill) |

So **32** zero-fill loads do **not** mean **32** disk reads. **Disk reads = 0** and **disk writes = 0** are correct when nothing is read back from or written out to swap.

---

#### Quick consistency check

**40** accesses, **40** lookups, **8** hits / **32** misses, **32** faults, **32** zero-fill loads, **0** swap loads, **0** disk I/O, **16** clean evictions, **0** dirty evictions.


## Conclusion

This project is aimed mainly at **conceptual understanding**: how virtual addresses, translation, paging, replacement, and swap interact when many processes share a small RAM. Like most **engineering and teaching models**, much of the real system is **abstracted away** on purpose (fixed parameters, scripted “instructions” instead of executable code, deterministic round-robin instead of a real scheduler, in-memory swap instead of a disk controller, and so on). Those simplifications keep the behavior **traceable** and the statistics **interpretable**, at the cost of fidelity to any one concrete machine or OS.

