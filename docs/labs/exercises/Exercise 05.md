# Exercise 5 · Separate sleep time from ready time

Complete [Lab 5](<../Lab 05.md>) before starting.

A student times a 50-tick sleep and gets a larger number. They suspect the timer woke the child late. Measure three intervals to distinguish the requested sleep, the wait for a CPU, and the rest of the command.

## Collect the evidence

Use the same round-robin build and run `time sleepdemo 50` three times in one boot. Save the console and `build/labs/lab-trace.log` before another launch. Match sleep, wake, and resume by TID and locate the corresponding dispatch record. In your table label the three columns sleep-to-wake, wake-to-resume, and other command ticks.

## Investigate

1. For each run, compute wake minus sleep, resume minus wake, and command duration minus the sleep-to-resume interval.
2. Which quantity should stay near the requested sleep, and which can change because a runnable task has to wait? Why can the command duration vary even when the wake interval is constant?
3. Use the fork and reap events from Lab 2 to identify one operation outside the sleep-to-resume interval. Decide whether the trace can establish that operation’s individual duration.

**Submit** a three-row measurements table and one annotated timeline. Accept zero ready-wait ticks when wake and dispatch fall in the same tick.

[Back to Lab 5](<../Lab 05.md>) · [Exercise index](README.md) · [Lab index](../README.md)
