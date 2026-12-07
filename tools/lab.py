import argparse
from contextlib import contextmanager
import fcntl
import os
from pathlib import Path
import re
import selectors
import shutil
import subprocess
import sys
import tempfile
import time


SEED = Path("lab-seed.img")
ROOT = Path("lab-root.img")
TRACE = Path("lab-trace.log")
GDB_SOCKET = Path("lab-gdb.sock")
BOOT_SCRIPT = Path(__file__).with_name("lab-boot.gdb").resolve()
ANSI = re.compile(rb"\x1b\[[0-9;]*m")
PROMPT = re.compile(rb"Kanha OS:[^\r\n]+\$ \x1b\[0m")


@contextmanager
def lab_lock():
    # Keep reset from replacing the image while an interactive QEMU owns it.
    with Path("lab.lock").open("a") as lock:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError as error:
            raise RuntimeError("Stop the running teaching guest before resetting or launching it") from error
        yield


def copy_root():
    staging = ROOT.with_suffix(".img.tmp")
    shutil.copyfile(SEED, staging)
    staging.replace(ROOT)


def qemu_command(root, trace, serial, socket=None):
    command = [
        "qemu-system-i386", "-m", "512M", "-display", "none",
        "-monitor", "none", "-serial", serial, "-no-reboot",
        "-drive", "file=kanha.img,format=raw,index=0,media=disk",
        "-drive", f"file={root},format=raw,index=1,media=disk",
        "-debugcon", f"file:{trace}",
    ]
    if socket is not None:
        command += ["-S", "-gdb", f"unix:{socket},server=on,wait=off"]
    return command


def run(debug):
    with lab_lock():
        GDB_SOCKET.unlink(missing_ok=True)
        socket = GDB_SOCKET if debug else None
        if debug:
            print(f"QEMU is paused. Connect GDB to ./{GDB_SOCKET} from this directory.",
                  flush=True)
        try:
            subprocess.run(qemu_command(ROOT, TRACE, "mon:stdio", socket), check=True)
        finally:
            if debug:
                GDB_SOCKET.unlink(missing_ok=True)


def boot_check(guest, socket, log):
    deadline = time.monotonic() + 10
    while not socket.exists():
        if guest.poll() is not None or time.monotonic() >= deadline:
            raise RuntimeError("QEMU did not open its GDB socket")
        time.sleep(0.05)

    result = subprocess.run(
        ["gdb", "-nx", "-batch", "kernel.elf", "-ex", f"target remote {socket}",
         "-x", BOOT_SCRIPT, "-ex", "detach"],
        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, timeout=30,
    )
    log.write_text(result.stdout)
    print(result.stdout, end="")
    if result.returncode or "Kanha boot checkpoints passed" not in result.stdout.splitlines():
        raise RuntimeError(f"GDB boot check failed; see {log}")


def expect_prompt(guest, selector, console):
    output = bytearray()
    deadline = time.monotonic() + 10
    while True:
        remaining = deadline - time.monotonic()
        if remaining <= 0 or not selector.select(remaining):
            raise RuntimeError(f"Timed out waiting for the shell prompt; see {console.name}")
        chunk = os.read(guest.stdout.fileno(), 4096)
        if not chunk:
            raise RuntimeError(f"QEMU closed its console; see {console.name}")
        console.write(chunk)
        console.flush()
        output.extend(chunk)
        if PROMPT.search(output):
            clean = ANSI.sub(b"", output)
            return clean.replace(b"\r", b"").decode(errors="replace").splitlines()


def run_commands(root, logs, name, commands, socket=None, qemu_args=()):
    trace = logs / f"{name}.trace"
    console_path = logs / f"{name}.console"
    with (
        console_path.open("wb") as console,
        (logs / f"{name}.qemu").open("wb") as errors,
        subprocess.Popen(
            qemu_command(root, trace, "stdio", socket) + list(qemu_args),
            stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=errors,
        ) as guest,
        selectors.DefaultSelector() as selector,
    ):
        try:
            if socket is not None:
                boot_check(guest, socket, logs / "boot.gdb.log")
            selector.register(guest.stdout, selectors.EVENT_READ)
            expect_prompt(guest, selector, console)
            for command, expected_line in commands:
                guest.stdin.write((command + "\r").encode())
                guest.stdin.flush()
                output = expect_prompt(guest, selector, console)
                if expected_line and expected_line not in output:
                    raise RuntimeError(
                        f"{name}: {command!r} did not produce {expected_line!r}; "
                        f"see {console_path}"
                    )
        except (OSError, RuntimeError, subprocess.SubprocessError):
            for path in (console_path, trace, Path(errors.name)):
                if path.exists():
                    lines = path.read_text(errors="replace").splitlines()
                    print(f"Last lines of {path}:", file=sys.stderr)
                    print("\n".join(lines[-15:]), file=sys.stderr)
            raise
        finally:
            if guest.poll() is None:
                guest.terminate()
                try:
                    guest.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    guest.kill()
    return trace


def read_trace(path):
    events = []
    for expected_sequence, line in enumerate(path.read_text().splitlines(), 1):
        sequence, event, *fields = line.split()
        if int(sequence) != expected_sequence:
            raise RuntimeError(f"Nonconsecutive trace sequence; see {path}")
        events.append((event, dict(field.split("=") for field in fields)))
    return events


def check_trace(path):
    events = read_trace(path)

    def find(event, start=0, **fields):
        for index in range(start, len(events)):
            name, actual = events[index]
            if name == event and all(actual.get(key) == str(value) for key, value in fields.items()):
                return index + 1, actual
        raise RuntimeError(f"Missing {event} {fields} after record {start}; see {path}")

    index, _ = find("kernel-entry", pid=0)
    index, _ = find("root-mounted", index, drive=1)
    index, shell = find("user-entry", index)
    parent = shell["pid"]

    # The first command creates the file. Tie the ext2 data block to both ATA sectors.
    # The child can run any time after the parent enters fork.
    index, _ = find("syscall-enter", index, pid=parent, number=8)
    fork_return, fork = find("syscall-return", index, pid=parent, number=8)
    writer = fork["result"]
    index, _ = find("syscall-return", index, pid=writer, number=9, result=0)
    index, _ = find("vfs-write", index, pid=writer, offset=0)
    index, block = find("ext2-write", index, pid=writer)
    block = int(block["block"])
    index, _ = find("ata-write-done", index, pid=writer, drive=1, lba=block * 2)
    index, _ = find("ata-write-done", index, pid=writer, drive=1, lba=block * 2 + 1)
    index, _ = find("process-exit", index, pid=writer, status=0)
    index, _ = find("process-reaped", max(index, fork_return), pid=parent, child=writer, status=0)

    index, _ = find("syscall-enter", index, pid=parent, number=8)
    fork_return, fork = find("syscall-return", index, pid=parent, number=8)
    reader = fork["result"]
    index, _ = find("ext2-read", index, pid=reader, block=block)
    index, _ = find("cache-hit", index, pid=reader, block=block)
    index, _ = find("process-reaped", max(index, fork_return), pid=parent, child=reader, status=0)
    index, fault = find("user-page-fault", index, address=0, error=4)
    find("process-reaped", index, pid=parent, child=fault["pid"], status=139)


def check_disk_integrity(root, logs):
    path = "/integrity"
    payload = "0123456789" * 8
    overflow = "x" * 160
    excess_args = " ".join(["word"] * 15)
    commands = [
        (f"mkdir {path}", None),
        (f"writefile {path}/note {payload}", None),
        (f"cat {path}/note", payload),
        (f"touch /overlong {overflow}", "Command line is too long"),
        (f"touch /too-many {excess_args}", "Too many command arguments"),
        ("cat /overlong", "cat: cannot open /overlong"),
        ("cat /too-many", "cat: cannot open /too-many"),
        ("pwd", "/"),
    ]
    commands.extend((f"touch {path}/lesson-{index:02d}-abcdefghijklmnopq", None)
                    for index in range(32))
    trace = run_commands(root, logs, "integrity", commands)
    outcomes = [fields["ok"] for event, fields in read_trace(trace) if event == "vfs-create"]
    if outcomes != ["1"] * 29 + ["0"] * 5:
        raise RuntimeError(f"Unexpected create results when filling an ext2 directory; see {trace}")

    report = logs / "e2fsck.log"
    result = subprocess.run(["e2fsck", "-fn", root], stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, text=True, timeout=30)
    report.write_text(result.stdout)
    if result.returncode:
        raise RuntimeError(f"Guest writes left ext2 metadata errors; see {report.resolve()}")


def check():
    logs = Path("lab-check")
    logs.mkdir(exist_ok=True)
    print(f"Writing walkthrough logs to {logs.resolve()}", flush=True)
    with tempfile.TemporaryDirectory(prefix="kanha-lab-") as temporary:
        temporary = Path(temporary)
        root = temporary / "root.img"
        shutil.copyfile(SEED, root)
        first_boot = run_commands(
            root, logs, "first-boot",
            [("writefile /note kanha-lab", None), ("cat /note", "kanha-lab"),
             ("fault", None), ("pwd", "/"),
             ("touch /empty-program", None), ("/empty-program", "Command not found: /empty-program"),
             ("writefile /replace abcdef", None), ("writefile /replace x", None),
             ("cat /replace/../note", "cat: cannot open /replace/../note")],
            temporary / "gdb.sock",
        )
        check_trace(first_boot)
        run_commands(root, logs, "same-disk", [("cat /note", "kanha-lab"), ("cat /replace", "x")])
        contents = subprocess.check_output(["debugfs", "-R", "cat /replace", root],
                                           stderr=subprocess.DEVNULL, timeout=10)
        if contents != b"x\n":
            raise RuntimeError("A shorter replacement did not survive reboot with the correct size")
        check_disk_integrity(root, logs)
        shutil.copyfile(SEED, root)
        run_commands(root, logs, "fresh-disk", [("cat /note", "cat: cannot open /note")])
    print("Passed boot checkpoints, trace, user fault recovery, shell input, disk persistence, and ext2 integrity checks.")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("action", choices=("init", "reset", "run", "debug", "check"))
    action = parser.parse_args().action

    try:
        if action == "init":
            if not ROOT.exists():
                with lab_lock():
                    if not ROOT.exists():
                        copy_root()
        elif action == "reset":
            with lab_lock():
                copy_root()
                print(f"Reset {ROOT} from {SEED}.")
        elif action in ("run", "debug"):
            run(action == "debug")
        else:
            check()
    except (OSError, RuntimeError, subprocess.SubprocessError) as error:
        parser.exit(1, f"lab: {error}\n")


if __name__ == "__main__":
    main()
