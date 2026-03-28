# Multi-Process OS Virtual Memory Model

This project is a **fixed-parameter simulation** of how a small operating system translates **virtual addresses** to **physical RAM addresses** when several processes share limited physical memory. The configuration is deliberate: each process can address a **virtual span far larger** than what RAM can hold at once, so **demand paging** is ordinary operation, **swap-backed eviction** is required when dirty data must leave memory, and **replacement** runs **often**—not only in corner cases. The implementation walks the full path a real subsystem would care about—**MMU** translation with a **PID-tagged TLB** (associative + LRU), **page faults** handled by a **pager**, **Clock** over frames, **simulated disk** for dirty victims, and **deterministic round-robin** workloads—so you can observe **faults, evictions, TLB behavior, and I/O counters** in one place. It is **not** a full OS or hardware emulator; scope matches **Version 1** in [`specs.txt`](specs.txt) (no multilevel page tables, protection enforcement, or real threads).

## Conceptual understanding of the system

Each **process** only sees **virtual addresses**. The **MMU** on the CPU translates them to **physical** frame numbers and byte offsets. It consults the **TLB** first (a small, fast cache of recent `(process, virtual page → physical frame)` mappings). On a **TLB miss**, the MMU walks that process’s **page table** in memory. If the virtual page is **not resident**, a **page fault** is delivered to the **pager** (OS logic): it may place the page into a **free frame**, or **evict** another process’s page—writing it to **disk (swap)** if dirty—and then satisfy the fault. **RAM** holds only a fixed set of **frames** shared by all processes; most virtual pages live on disk or are unmapped until first touch.

The diagram is **schematic**: **eight** processes, each with **256** virtual pages (per [`specs.txt`](specs.txt)), **sixteen** physical frames in RAM, plus MMU/TLB, pager, and disk.

```mermaid
flowchart TB
  subgraph VA["Virtual address spaces — 8 processes"]
    direction LR
    P0["P0\n256 pages"]
    P1["P1\n256 pages"]
    P2["P2\n256 pages"]
    Pdots["···"]
    P7["P7\n256 pages"]
  end

  subgraph CPU["CPU — address translation (MMU + TLB)"]
    direction LR
    MMU["MMU\n(VA → PA)"]
    TLB["TLB\n(PID + VPN → PFN)"]
  end

  subgraph Phys["Physical memory"]
    RAM["RAM — 16 frames\n(shared by all processes)"]
  end

  Pager["Pager\n(page faults, load, evict)"]
  Disk[("Disk / swap\n(page images)")]

  VA -->|"virtual accesses"| MMU
  TLB -->|"hit: physical addr"| RAM
  MMU -->|"miss resolved via page table"| RAM
  MMU -.->|"page not in RAM"| Pager
  Pager <-->|"install / steal pages"| RAM
  Pager <-->|"read / write victims"| Disk
```

