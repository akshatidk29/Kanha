# Exercise 8 · The disappearing file

Complete [Lab 8](<../Lab 08.md>) before starting.

A user wrote `/note` and read it twice in Kanha. After restarting the guest, the shell worked but `cat /note` returned an error. Two additional boots reproduce that symptom under different controlled conditions. Diagnose each case from the evidence.

## Get the recordings

Your facilitator can give you a recording directory, or you can generate one from the repository root after [configuring the teaching build](../README.md).

```sh
cmake --build build/labs --target lab-exercise
```

The command prints the path to a new directory named `lab-exercise-*`. It contains actual QEMU console transcripts, kernel traces, stopped ext2 images, boot checkpoints, and a manifest with image hashes and capture versions. The generator operates on build-side copies. The interactive `lab-root.img` stays available for the interactive labs.

| Evidence | Where to find it |
| --- | --- |
| Entry into the kernel | `boot.gdb.log` |
| Writing and reading the file before reboot | `original.console` and `original.trace` |
| A successful restart using the recorded disk | `control-reboot.console`, `control-reboot.trace`, and `baseline.img` |
| Two starts with the same user-visible error | `case-a.console`, `case-b.console`, and their matching `.trace` and `.img` files |
| Build provenance and disk fingerprints | `capture.txt` |

## Part A · Predict and trace

1. Before inspecting the case images, write down what you would expect if the user rebooted with a fresh root disk. Then predict what you would observe if the directory entry were missing but the original inode and file data were still present.
2. Use the GDB log and a case trace to show how far the system got. Cite a boot checkpoint and a later event that establishes the root filesystem was mounted.
3. Use the original trace to identify the file's inode, its data block, and the writer's PID. Match the data block to two ATA sector events. Compare the immediate reads with the successful reboot, and explain what a cache hit establishes about where the bytes came from.

## Part B · Diagnose the two disks

Run the following from the recording directory. Replace `N` with the original inode number from Part A.

```sh
sha256sum baseline.img case-a.img case-b.img
debugfs -R 'ls -l /' baseline.img
debugfs -R 'stat /note' baseline.img
debugfs -R 'ls -l /' case-a.img
debugfs -R 'ls -l /' case-b.img
debugfs -R 'cat <N>' case-a.img
debugfs -R 'cat <N>' case-b.img
```

Compare the hashes with the manifest and locate the original payload if it is still present. For each case, identify the earliest point at which your evidence distinguishes it from the successful reboot. Explain why the identical shell errors alone cannot tell the two cases apart. Finally, explain what extra evidence you would need to conclude that a real ATA write failed.

## Part C · Verify a shorter replacement after reboot

A successful restart shows that an unchanged file survives. Check whether replacing a file with a shorter one also preserves the new logical length.

With the interactive guest stopped, back up any work you need and run `cmake --build build/labs --target lab-reset`. Start `lab-run` and run these commands in the guest.

```text
writefile /replace abcdef
writefile /replace x
cat /replace
```

1. Predict the logical length after both writes, including the newline added by `writefile`. Find the second writer's PID and match the file-data block to its two ATA write completions.
2. Save `build/labs/lab-trace.log`, stop the guest, run `debugfs -R 'stat /replace' build/labs/lab-root.img`, then restart with the same disk and repeat `cat /replace`. Which observation checks truncation, and which checks persistence? What could the immediate read establish by itself?

**Submit** a short incident report with one conclusion per case. Cite a console or trace event, a disk observation, and the causal link between them. Explain what the successful restart controls for. Attach the two predicted lengths, the observed inode length, the block and sector IDs, and the restarted guest's output from Part C.

[Back to Lab 8](<../Lab 08.md>) · [Exercise index](README.md) · [Lab index](../README.md)
