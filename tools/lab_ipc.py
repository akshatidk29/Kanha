import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile

from lab import SEED, read_trace, run_commands


NOTE = "piped file from ext2"
CASES = [
    ("cat /ipc-note|cat", NOTE),
    ("pipe-demo send | pipe-demo receive", "pipe-demo: received 768 ordered bytes and EOF"),
    ("pipe-demo expect-close | pipe-demo early", "pipe-demo: writer saw closed reader"),
    ("pipe-demo empty | pipe-demo eof", "pipe-demo: EOF without data"),
    ("missing-ipc-command | pipe-demo eof", "pipe-demo: EOF without data"),
    ("pipe-demo hold | pipe-demo one", "pipe-demo: one byte followed by EOF"),
]


def require_event(events, name, start=0, **fields):
    for index in range(start, len(events)):
        event, values = events[index]
        if event == name and all(values.get(key) == str(value) for key, value in fields.items()):
            return index + 1
    raise RuntimeError(f"Missing {name} {fields} after event {start}")


def check_cases(trace):
    events = read_trace(trace)
    boundaries = [i for i, (name, _) in enumerate(events) if name == "pipe-create"]
    if len(boundaries) != len(CASES):
        raise RuntimeError("Expected one pipe per pipeline")

    cases = []
    for first, end in zip(boundaries, boundaries[1:] + [len(events)]):
        group = events[first:end]
        status = sorted(int(fields["status"]) for name, fields in group if name == "process-reaped")
        expected = [0, 1] if len(cases) == 4 else [0, 0]
        if status != expected:
            raise RuntimeError(f"Unexpected exit statuses for {CASES[len(cases)][0]}: {status}")
        pipe_id = group[0][1]["id"]
        cases.append([(name, fields) for name, fields in group if fields.get("id") == pipe_id])

    file_pipe, transfer, early, empty, failed, duplicate = cases
    written = sum(int(fields["bytes"]) for name, fields in file_pipe if name == "pipe-write")
    read = sum(int(fields["bytes"]) for name, fields in file_pipe if name == "pipe-read")
    if written != len(NOTE) + 1 or read != written:
        raise RuntimeError("The ext2 pipeline did not transfer the complete file")
    require_event(file_pipe, "pipe-eof", require_event(file_pipe, "pipe-close-write", remaining=0), used=0)

    read_blocked = require_event(transfer, "pipe-read-block", used=0)
    require_event(transfer, "pipe-read", require_event(transfer, "pipe-read-wake", read_blocked))
    capacity = transfer[0][1]["capacity"]
    write_blocked = require_event(transfer, "pipe-write-block", used=capacity)
    require_event(transfer, "pipe-write", require_event(transfer, "pipe-write-wake", write_blocked))
    for operation in ("pipe-write", "pipe-read"):
        if sum(int(fields["bytes"]) for name, fields in transfer if name == operation) != 768:
            raise RuntimeError(f"Expected 768 bytes in {operation} records")
    require_event(transfer, "pipe-eof", require_event(transfer, "pipe-close-write", remaining=0), used=0)

    closed = require_event(early, "pipe-close-read", remaining=0)
    broken = [int(fields["written"]) for name, fields in early[closed:] if name == "pipe-broken"]
    if len(broken) != 2 or not 0 < broken[0] < 768 or broken[1] != 0:
        raise RuntimeError("Expected a partial write followed by failure after the reader closed")

    waiting = require_event(empty, "pipe-read-block", used=0)
    closed = require_event(empty, "pipe-close-write", waiting, remaining=0)
    require_event(empty, "pipe-eof", require_event(empty, "pipe-read-wake", closed), used=0)
    require_event(failed, "pipe-eof", require_event(failed, "pipe-close-write", remaining=0), used=0)
    read = require_event(duplicate, "pipe-read", bytes=1)
    blocked = require_event(duplicate, "pipe-read-block", read, used=0)
    closed = require_event(duplicate, "pipe-close-write", blocked, remaining=0)
    require_event(duplicate, "pipe-eof", require_event(duplicate, "pipe-read-wake", closed), used=0)
    return [
        "Shell pipeline transferred the complete ext2 file.",
        f"A {capacity}-byte pipe transferred 768 ordered bytes. Both blocked tasks woke and made progress.",
        f"Closing the reader early returned a partial write of {broken[0]} bytes, then a failed write.",
        "Closing the last writer woke the empty reader, which received EOF.",
        "A failed pipeline stage released its descriptors and the other stage received EOF.",
        "EOF followed the final duplicated-writer close.",
    ]


def main():
    parser = argparse.ArgumentParser(description="Record the Lab 7 IPC workloads")
    parser.parse_args()
    logs = Path("lab-ipc")
    logs.mkdir(exist_ok=True)
    summary = logs / "summary.txt"
    summary.unlink(missing_ok=True)
    try:
        with tempfile.TemporaryDirectory(prefix="kanha-ipc-") as temporary:
            root = Path(temporary) / "root.img"
            shutil.copyfile(SEED, root)
            trace = run_commands(root, logs, "ipc", [
                (f"writefile /ipc-note {NOTE}", None),
                *CASES,
                ("cat | ", "Pipeline needs two commands"),
                ("cat | cat | cat", "Only one pipe is supported"),
                ("pwd", "/"),
            ])
        report = "\n".join(check_cases(trace)) + "\n"
    except (OSError, ValueError, RuntimeError, subprocess.SubprocessError) as error:
        parser.exit(1, f"lab-ipc: {error}\nSee {logs.resolve()}\n")
    summary.write_text(report)
    print(report, end="")
    print(f"Recordings saved in {logs.resolve()}")


if __name__ == "__main__":
    main()
