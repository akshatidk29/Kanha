# Lab 9 · Compare ext2 and RAMFS

Create, list, and reopen the same file under two filesystems. Compare what happens after reboot and explain how VFS routes the requests.

**Practice.** [Exercise 9 · Hide an ext2 file without removing it](<exercises/Exercise 09.md>)

## Part A · Predict and run

Both builds boot from ext2. With `KANHA_WORK_FS=ext2`, `/work` is an ordinary directory on that image. With `KANHA_WORK_FS=ramfs`, VFS resolves the mount point to a new RAMFS directory tree.

RAMFS allocates file data from the kernel heap. It has a 12 KiB limit per file and a 128 KiB data budget per mount. This workload uses a single short file.

**Predict.** If you close and reopen the file before reboot, what will `cat` print in each build? What should the same command print after QEMU restarts with the same disk image?

Run both profiles from the repository root. Keep the scheduler on round robin.

```sh
cmake -S . -B build/rr-ext2 -DKANHA_TEACHING=ON -DKANHA_SCHEDULER=rr -DKANHA_WORK_FS=ext2
cmake --build build/rr-ext2 --parallel --target lab-filesystem
cmake -S . -B build/rr-ramfs -DKANHA_TEACHING=ON -DKANHA_SCHEDULER=rr -DKANHA_WORK_FS=ramfs
cmake --build build/rr-ramfs --parallel --target lab-filesystem
```

Each run makes its own copy of the teaching disk. It runs the following workload, then reboots from that same copy and repeats the absolute `cat` command.

```text
mkdir /work/lab9
writefile /work/lab9/note route-through-vfs
cat /work/lab9/note
ls /work/lab9
cd /work/lab9
cat ./note
```

The recordings are under `lab-filesystem/` in each build directory. Keep `summary.txt`, the before and after console and trace files, and the stopped `root.img`.

## Part B · Follow the write through each backend

Compare `before-reboot.trace` in each run. The `work-mounted` backend IDs are 0 for ext2 and 1 for RAMFS. Find the writer's `vfs-write` record with `offset=0` and `requested=17`, then match events using the writer's PID.

- **ext2.** Match the `ext2-write` block number to both `ata-write-done` sectors for that 1 KiB block. Read the path from the stopped image with `debugfs`.
- **RAMFS.** Match the VFS request to a `ramfs-write` event, then find the `ramfs-read` for the reopen. The kernel still reads executables from ext2, so ATA reads elsewhere in this trace are expected. Compare the stopped image with its seed.

```sh
debugfs -R 'cat /work/lab9/note' build/rr-ext2/lab-filesystem/root.img
cmp build/rr-ramfs/lab-seed.img build/rr-ramfs/lab-filesystem/root.img
```

Read [the VFS interface](../../kernel/fs/vfs.h), [mount lookup](../../kernel/fs/vfs.c), [ext2](../../kernel/fs/ext2.c), and [RAMFS](../../kernel/fs/ramfs.c). Draw the path from lookup at `/work` to the selected adapter for create, write, and read.

## Part C · Explain what the mount hides

Suppose the ext2 directory at `/work` already contains a file when the RAMFS build boots. Predict what the guest sees under `/work`, what `debugfs` sees in the stopped disk, and what happens when you boot the ext2 build again with that disk. VFS installs the mount during boot. The disk directory remains underneath it.

**Stretch.** Sketch a read-only backend exposing a single built-in file. Identify which callbacks it needs and which can be left unset. Explain how to test that the file can be read and that writes and new file creation fail.

**Submit** both summaries, the pre-reboot reads, and one trace excerpt per backend. Explain which data survived, where it was stored, and what a mount does to path lookup.

[Previous lab](<Lab 08.md>) · [Lab index](README.md) · [Next lab](<Lab 10.md>)
