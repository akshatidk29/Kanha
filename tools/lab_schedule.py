import argparse
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

from lab import ANSI, SEED, run_commands


POLICIES = {"rr": 0, "fcfs": 1}
QEMU_ARGS = ("-icount", "shift=3,align=off,sleep=off")
COMMAND = "sched-compare"


def find_event(events, name, start=0, **fields):
    for index in range(start, len(events)):
        event, values = events[index]
        if event == name and all(values.get(key) == value for key, value in fields.items()):
            return index, values
    raise RuntimeError(f"Missing {name} {fields} in the scheduling trace")


def measure(trace, console, policy):
    events = []
    for line in trace.read_text().splitlines():
        _, event, *fields = line.split()
        events.append((event, {key: int(value) for key, value in
                               (field.split("=") for field in fields)}))

    _, selected = find_event(events, "sched-policy")
    if policy in POLICIES and selected["id"] != POLICIES[policy]:
        raise RuntimeError(f"Unexpected scheduler ID {selected['id']} for {policy}")
    matches = dict(re.findall(r"^sched-compare: (sleeper|cpu-b) pid (\d+)$",
                              console, re.MULTILINE))
    if matches.keys() != {"sleeper", "cpu-b"}:
        raise RuntimeError("Could not identify both workload children in the console")
    sleeper, worker = int(matches["sleeper"]), int(matches["cpu-b"])

    worker_dispatch, dispatched = find_event(events, "sched-dispatch", pid=worker)
    worker_ready, ready = find_event(events, "sched-ready", tid=dispatched["tid"])
    _, sleeper_dispatch = find_event(events, "sched-dispatch", pid=sleeper)
    sleeper_tid = sleeper_dispatch["tid"]
    _, sleeper_ready = find_event(events, "sched-ready", tid=sleeper_tid)
    sleeping, sleep = find_event(events, "thread-sleep", tid=sleeper_tid)
    waking, wake = find_event(events, "thread-wake", sleeping + 1, tid=sleeper_tid)
    _, resume = find_event(events, "thread-resume", waking + 1, tid=sleeper_tid)

    cpu_a = ready["pid"]
    wait, _ = find_event(events, "syscall-enter", worker_ready + 1,
                         pid=cpu_a, number=10, arg=worker)
    if policy == "rr":
        quantum, _ = find_event(events, "sched-quantum", worker_ready + 1, pid=cpu_a)
        if not quantum < worker_dispatch < wait:
            raise RuntimeError("Round robin did not dispatch CPU-B before CPU-A waited")
    elif policy == "fcfs" and (worker_dispatch < wait or any(name == "sched-quantum" for name, _ in events)):
        raise RuntimeError("FCFS preempted a running worker")

    return [
        f"Policy: {policy} (ID {selected['id']})",
        f"Guest command: {COMMAND}",
        f"QEMU clock: {' '.join(QEMU_ARGS)}",
        f"CPU-B first response: {dispatched['tick'] - ready['tick']} ticks",
        f"Sleeper first response: {sleeper_dispatch['tick'] - sleeper_ready['tick']} ticks",
        f"Sleeper request to wake: {wake['tick'] - sleep['tick']} ticks",
        f"Sleeper wake to resume: {resume['tick'] - wake['tick']} ticks",
    ]


def main():
    parser = argparse.ArgumentParser(description="Record the Lab 6 scheduling workload")
    parser.add_argument("policy")
    policy = parser.parse_args().policy
    logs = Path("lab-schedule")
    logs.mkdir(exist_ok=True)
    summary = logs / "summary.txt"
    summary.unlink(missing_ok=True)
    try:
        with tempfile.TemporaryDirectory(prefix="kanha-schedule-") as temporary:
            root = Path(temporary) / "root.img"
            shutil.copyfile(SEED, root)
            trace = run_commands(root, logs, "scheduling", [(COMMAND, "sched-compare: complete")],
                                 qemu_args=QEMU_ARGS)
        console = ANSI.sub(b"", (logs / "scheduling.console").read_bytes()).decode()
        results = measure(trace, console.replace("\r", ""), policy)
    except (OSError, ValueError, RuntimeError, subprocess.SubprocessError) as error:
        parser.exit(1, f"lab-schedule: {error}\nSee {logs.resolve()}\n")

    report = "\n".join(results) + "\n"
    summary.write_text(report)
    print(report, end="")
    print(f"Recordings saved in {logs.resolve()}")


if __name__ == "__main__":
    main()
