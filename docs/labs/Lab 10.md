# Lab 10 · Block devices and cache policies

Keep ext2 and the ATA disk fixed. Change only the cache replacement policy. Predict its effect on a known request sequence, then follow a real file read from ext2 to the disk.

**Practice.** [Exercise 10 · Find a workload where FIFO wins](<exercises/Exercise 10.md>)

## Part A · Predict the evictions

The cache has 32 buffers. It uses an empty buffer first and skips buffers with active references. LRU chooses the eligible block used least recently. FIFO chooses the eligible block loaded earliest. The workload releases each buffer before requesting the next one.

**Predict.** Start with an empty cache. Read blocks 64 through 95 in order, then read **64, 96, 64**. For each of the final three requests, write down hit or miss, any evicted block, and whether an ATA read is needed. Explain what happens to each policy's record of block 64 after the first hit.

From the repository root, build both profiles using the same scheduler and filesystem settings.

```sh
cmake -S . -B build/cache-lru -DKANHA_TEACHING=ON -DKANHA_CACHE_DEMO=ON -DKANHA_CACHE_POLICY=lru -DKANHA_SCHEDULER=rr -DKANHA_WORK_FS=ext2
cmake --build build/cache-lru --parallel --target lab-cache
cmake -S . -B build/cache-fifo -DKANHA_TEACHING=ON -DKANHA_CACHE_DEMO=ON -DKANHA_CACHE_POLICY=fifo -DKANHA_SCHEDULER=rr -DKANHA_WORK_FS=ext2
cmake --build build/cache-fifo --parallel --target lab-cache
```

The read-only sequence runs before the ext2 mount. The kernel then resets the cache and boots normally. Each run saves `summary.txt`, `cache.trace`, and `cache.console` under `lab-cache/` in its build directory.

```sh
awk '$2 == "cache-demo-begin" {demo=1} demo {print} $2 == "cache-demo-end" {exit}' \
    build/cache-lru/lab-cache/cache.trace
```

Repeat for FIFO. Compare each `cache-demo-request` with its `cache-hit` or `cache-miss`, any `cache-evict`, and the ATA events before the next request. Calculate the number of ATA sector reads saved in this sequence.

## Part B · Follow an ext2 file read

The runner puts a small `/cache-note` file on a copy of the teaching disk before boot. After starting the shell, it runs `cat /cache-note` twice. Use the file block from `summary.txt` to find the two `ext2-read` events. Match each event's PID to the cache and ATA records for that read. A 1 KiB logical block numbered `n` maps to ATA sectors `2*n` and `2*n+1`. Find those two sectors on the first read and explain why the second read can return the same bytes from cache.

Read [the block-device interface](../../kernel/drivers/blockDevice.h), [the ATA adapter](../../kernel/drivers/ataBlock.c), [the block cache](../../kernel/fs/bcache.c), and [both replacement policies](../../kernel/fs/cachePolicy.c). Identify the layer that maps file offsets to blocks, the layer that decides whether to fetch a block, and the layer that maps a block to sectors.

**Stretch.** Suppose the oldest loaded block still had a caller holding a reference when the FIFO miss arrived. Predict which block would be selected next. Explain why the cache protects a buffer with an active reference regardless of policy.

**Submit** your predicted final three requests, the two measured summaries, and an annotated cold read and warm read for the same ext2 block.

[Previous lab](<Lab 09.md>) · [Lab index](README.md)
