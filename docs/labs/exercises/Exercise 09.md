# Exercise 9 · Hide an ext2 file without removing it

Complete [Lab 9](<../Lab 09.md>) before starting.

A user reports that a file vanished after switching teaching profiles. You can start both profiles against the same disk image. Use that control and a stopped-disk inspection to locate the change that hid the file.

## Collect the evidence

Use the stopped `root.img` produced by the ext2 run in Part A. In a host terminal run these commands from the repository root. The temporary directory holds a disposable image.

```sh
work=$(mktemp -d)
cp build/rr-ext2/lab-filesystem/root.img "$work/root.img"
debugfs -R 'cat /work/lab9/note' "$work/root.img"
qemu-system-i386 -m 512M -display none -serial mon:stdio -no-reboot -snapshot \
    -drive file=build/rr-ramfs/kanha.img,format=raw,index=0 \
    -drive file="$work/root.img",format=raw,index=1
```

In the guest, run `cat /work/lab9/note`. Quit with **Ctrl+A**, then **X**. Repeat the QEMU command with `file=build/rr-ext2/kanha.img` for drive 0. Keep drive 1 and every other option identical. Run the same `cat` command and stop the guest before checking the file with `debugfs` again.

## Investigate

1. Predict all three observations before running either guest. Which filesystem handled each guest lookup?
2. Explain how you can tell that the contents remained on disk using the independent disk inspection from Lab 8.
3. Compare this case to the Disappearing File Exercise. What extra observation distinguishes a covered path from a missing directory entry?

**Submit** the two guest results, the stopped-disk results before and after the guest runs, and a one-paragraph diagnosis. The RAMFS boot should hide the ext2 path and the ext2 boot should expose it again.

[Back to Lab 9](<../Lab 09.md>) · [Exercise index](README.md) · [Lab index](../README.md)
