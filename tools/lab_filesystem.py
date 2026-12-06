import argparse
import filecmp
from pathlib import Path
import shutil
import subprocess

from lab import SEED, run_commands
from lab_exercise import debugfs


DIR = "/work/lab7"
NOTE = f"{DIR}/note"
PAYLOAD = "route-through-vfs"
BACKENDS = {"ext2": "0", "ramfs": "1"}


def require_event(events, name, **fields):
    for event, values in events:
        if event == name and all(values.get(key) == str(value) for key, value in fields.items()):
            return values
    raise RuntimeError(f"Missing {name} {fields} in the filesystem trace")


def read_trace(path):
    events = []
    for line in path.read_text().splitlines():
        _, event, *fields = line.split()
        events.append((event, dict(field.split("=") for field in fields)))
    return events


def check_trace(path, backend):
    events = read_trace(path)
    require_event(events, "work-mounted", backend=BACKENDS[backend], persistent=int(backend == "ext2"))
    write = require_event(events, "vfs-write", offset=0, requested=len(PAYLOAD))
    writer = write["pid"]
    if backend == "ext2":
        record = require_event(events, "ext2-write", pid=writer)
        block = int(record["block"])
        require_event(events, "ata-write-done", pid=writer, drive=1, lba=block * 2)
        require_event(events, "ata-write-done", pid=writer, drive=1, lba=block * 2 + 1)
        require_event(events, "ext2-read", inode=record["inode"], block=block)
        return f"ext2 data block {block} reached ATA sectors {block * 2} and {block * 2 + 1}."

    require_event(events, "ramfs-write", pid=writer, offset=0, bytes=len(PAYLOAD))
    require_event(events, "ramfs-read", offset=0, bytes=len(PAYLOAD) + 1)
    return "RAMFS handled the write and reopen in memory."


def main():
    parser = argparse.ArgumentParser(description="Record the Lab 7 filesystem workload")
    parser.add_argument("backend", choices=BACKENDS)
    parser.add_argument("scheduler")
    args = parser.parse_args()

    logs = Path("lab-filesystem")
    logs.mkdir(exist_ok=True)
    summary = logs / "summary.txt"
    summary.unlink(missing_ok=True)
    image = logs / "root.img"
    read = f"cat {NOTE}"
    persisted = args.backend == "ext2"

    try:
        shutil.copyfile(SEED, image)
        first = run_commands(image, logs, "before-reboot", [
            (f"mkdir {DIR}", None),
            (f"writefile {NOTE} {PAYLOAD}", None),
            (read, PAYLOAD),
            (f"ls {DIR}", "note\t"),
            (f"cd {DIR}", None),
            ("cat ./note", PAYLOAD),
            ("cd ../..", None),
            ("pwd", "/"),
        ])
        evidence = check_trace(first, args.backend)
        expected = PAYLOAD if persisted else f"cat: cannot open {NOTE}"
        reboot = run_commands(image, logs, "after-reboot", [(read, expected)])
        require_event(read_trace(reboot), "work-mounted",
                      backend=BACKENDS[args.backend], persistent=int(persisted))

        contents = debugfs(image, read)
        if persisted and contents != f"{PAYLOAD}\n":
            raise RuntimeError("The stopped ext2 image did not contain the expected payload")
        if not persisted and (contents or not filecmp.cmp(SEED, image, shallow=False)):
            raise RuntimeError("The RAMFS workload changed the ext2 image")
    except (OSError, ValueError, RuntimeError, subprocess.SubprocessError) as error:
        parser.exit(1, f"lab-filesystem: {error}\nSee {logs.resolve()}\n")

    report = "\n".join([
        f"Scheduler: {args.scheduler}",
        f"Filesystem at /work: {args.backend}",
        f"Before reboot: {PAYLOAD}",
        f"After reboot: {expected}",
        f"Disk image: {'payload present' if persisted else 'identical to the seed'}",
        evidence,
    ]) + "\n"
    summary.write_text(report)
    print(report, end="")
    print(f"Recordings saved in {logs.resolve()}")


if __name__ == "__main__":
    main()
