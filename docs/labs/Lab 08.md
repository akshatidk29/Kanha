# Lab 8 · Persistent storage

Follow the data block of a new file from the write syscall to the ATA driver. Compare an immediate read, a read after restarting the guest with the same disk, and a read after replacing the writable disk with a fresh copy.

**Practice.** [Exercise 8 · The disappearing file](<exercises/Exercise 08.md>)

**Predict.** Which parts of this experiment depend on RAM, and which depend on the root disk image? Which disk contains the kernel? Which contains the new file?

## Part A · Track one data block

Start from a fresh lab image. Stop QEMU, run `lab-reset`, then launch `lab-run`. Then create the file and read it twice at the guest prompt.

```text
writefile /persist survives-reboot
cat /persist
cat /persist
```

In a host terminal, copy the trace before restarting QEMU.

```sh
cp build/labs/lab-trace.log build/labs/before-reboot.trace
```

Find the writer's `ext2-write` event. Record its PID, inode, and data block. For the same PID, find `ata-write-done` events with LBAs `2 × block` and `2 × block + 1`. This ext2 image uses 1,024-byte filesystem blocks, and ATA sectors are 512 bytes. The command also writes filesystem metadata. Use the `ext2-write` data block and PID to identify the sector events for the file's content.

Find that same block in each reader's `ext2-read` event. Look for `cache-hit` or `cache-miss` records for that PID and block. On a hit, the cache supplies that block without issuing an ATA read for it. There may be separate I/O for the program binary or filesystem metadata.

## Part B · Inspect the image and reboot

Quit QEMU with **Ctrl+A**, then **X**. On the host, run these read-only commands against the stopped guest's writable image.

```sh
debugfs -R 'stat /persist' build/labs/lab-root.img
debugfs -R 'blocks /persist' build/labs/lab-root.img
debugfs -R 'cat /persist' build/labs/lab-root.img
```

Match the inode and data block from `debugfs` to the writer's `ext2-write` row. Explain which on-disk metadata lets a fresh mount resolve the path to that inode.

Boot again with `lab-run` and use `cat /persist`. It should print `survives-reboot`. Save this trace if you want to compare it. Stop QEMU, run `lab-reset`, boot again, and repeat `cat /persist`. The shell still boots and the file is absent. This demonstrates persistence across a normal QEMU restart with the same disk image.

Read [the VFS dispatch](../../kernel/fs/vfs.c), [ext2 file I/O](../../kernel/fs/ext2.c), [the block cache](../../kernel/fs/bcache.c), and [the ATA driver](../../kernel/drivers/ata.c) alongside your trace.

## Part C · Measure cache hits

Add a cumulative cache-hit counter to `bcache.c`. Initialize it in `bcacheInitialize` and increment it in the hit path while the existing cache lock is held. Emit a new `cache-hit-total` trace event containing the block and the counter value. Rebuild, reset the disk, and repeat the write and two immediate reads. Use the PID and data block to identify hits attributable to each `cat`. Explain why the difference between two global counter values can include hits for other blocks.

**Stretch.** Suppose the ATA trace shows writes for the file's data block, but a fresh mount cannot find its name. Explain how you would inspect the directory and inode in the stopped image to distinguish missing metadata from a failed data write.

**Submit** the path-to-inode-to-sector mapping, the observations before and after reboot and reset, and two trace rows supporting your explanation of the cache counter.

[Previous lab](<Lab 07.md>) · [Lab index](README.md) · [Next lab](<Lab 09.md>)
