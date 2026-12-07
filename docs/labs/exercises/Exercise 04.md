# Exercise 4 · Same virtual address, private bytes

Complete [Lab 4](<../Lab 04.md>) before starting.

A parent and child access the same virtual address after a fork. A report claims that if the child can read the parent's original value, its later write must affect the parent. Test that claim while comparing the frames the two allocation policies actually use.

## Collect the evidence

Boot `build/vm-eager` and `build/vm-demand-zero` from Lab 4 with `lab-run`. Run `vm-demo inherit` once in each and save both consoles and each build's `lab-trace.log`. If you reuse an earlier interactive disk, stop QEMU and run `lab-reset` first. The workload reserves four pages, writes to pages 0 and 2, then forks. The child reads page 1 and writes `99` to page 0. The parent checks its own page 0 after `waitpid`.

## Investigate

1. Predict the child’s resident frames immediately after fork and after reading page 1 in each policy. Predict the parent’s count and value after reaping.
2. Link the child PID from Lab 2’s fork trace to any `anon-fault` row. Why can a load from the same virtual page cause a fault in one build and complete directly in the other?
3. Compare `anon-release` for the parent with the physical allocator’s reported number of freed frames. Which evidence supports isolation, and which supports reclamation?

**Submit** the predicted and observed counts, both values for page 0, and the child’s relevant trace rows. Use the page-table model from Lab 3 when explaining why the parent still reads `11`.

[Back to Lab 4](<../Lab 04.md>) · [Exercise index](README.md) · [Lab index](../README.md)
