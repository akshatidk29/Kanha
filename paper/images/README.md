# Paper figures and terminal captures

The [editable Draw.io document](paper-figures.drawio) contains all four final diagram pages.

| Draw.io page | Subject | Exports |
| --- | --- | --- |
| 1 | System architecture | [PDF](01-architecture.pdf) · [PNG](01-architecture.png) |
| 2 | Boot sequence and observation points | [PDF](07-boot-and-observation.pdf) · [PNG](07-boot-and-observation.png) |
| 3 | Ten-lab progression | [PDF](02-lab-progression.pdf) · [PNG](02-lab-progression.png) |
| 4 | The Disappearing File | [PDF](03-disappearing-file.pdf) · [PNG](03-disappearing-file.png) |

The PDFs are vector images. The PNGs are previews.

| Other asset | Files |
| --- | --- |
| Round robin and FCFS guest ticks | [PDF](04-scheduling-guest-ticks.pdf) · [PNG](04-scheduling-guest-ticks.png) |
| Eager and demand-zero resident frames | [PDF](05-memory-resident-frames.pdf) · [PNG](05-memory-resident-frames.png) |
| LRU and FIFO under two workloads | [PDF](06-cache-policy-comparison.pdf) · [PNG](06-cache-policy-comparison.png) |
| Representative student tasks and submissions | [LaTeX](student-evidence-table.tex) |

The [figure data](figure-data.csv) contains the measured values used for the plots. The scheduling plot shows one recorded run per policy with the same workload and QEMU instruction-counted clock. The memory counts cover only frames in the reserved region. The cache comparison uses 35 requests per run. The last request changes from block 64 to 65 in the second workload.

## Terminal captures

These are the selected screenshots from the manual lab runs. The guest prompt is `Teaching OS`. Some host-terminal screenshots show the username, hostname, or working directory. Crop those identifiers out before using the images in the anonymous submission.

| Lab | Captures |
| --- | --- |
| 1 · Boot and paging | [GDB checkpoints](terminal/01-boot.png) |
| 2 · Processes and syscalls | [Failed and successful reads](terminal/02-processes.png) |
| 3 · User page fault | [Fault and working shell](terminal/03-page-fault.png) |
| 4 · Anonymous memory allocation | [Eager](terminal/04-virtual-memory.png) · [Demand-zero](terminal/04-virtual-memory-demand-zero.png) |
| 5 · Guest timer | [50 and 150 ms requests](terminal/05-timer.png) |
| 6 · Scheduling policies | [Round robin](terminal/06-scheduling.png) · [FCFS](terminal/06-scheduling-fcfs.png) |
| 7 · Pipes and EOF | [One byte followed by EOF](terminal/07-pipes.png) |
| 8 · The Disappearing File | [Control, two cases, and disk evidence](terminal/08-persistence.png) |
| 9 · ext2 and RAMFS | [ext2 after reboot](terminal/09-filesystems.png) · [RAMFS after reboot](terminal/09-filesystems-ramfs.png) |
| 10 · Cache policies | [LRU](terminal/10-cache.png) · [FIFO](terminal/10-cache-fifo.png) |

The [automated-run excerpts](terminal/transcripts.txt) include additional traces, including the cache workload with one request changed. They were recorded separately from the manual screenshots.
