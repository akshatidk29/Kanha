import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile

from lab import ANSI, SEED, read_trace, run_commands


BASE = 0x00900000
PAGE_SIZE = 4096
PAGES = 16
WORKLOADS = {"sparse": [0, 7, 15], "full": list(range(PAGES))}


def check_workloads(events, policy, console):
    eager = policy == "eager"
    reserved = PAGES if eager else 0
    reservations = [(index, fields) for index, (name, fields) in enumerate(events)
                    if name == "anon-reserve" and fields["pages"] == str(PAGES)]
    if len(reservations) != len(WORKLOADS):
        raise RuntimeError("Expected one reservation per workload")
    lines = console.splitlines()
    if lines.count(f"vm-demo: resident after reserve {reserved}") != len(WORKLOADS):
        raise RuntimeError("Unexpected resident counts at reservation")

    results = []
    for (mode, touched), (index, reservation) in zip(WORKLOADS.items(), reservations):
        pid = reservation["pid"]
        resident = PAGES if eager else len(touched)
        expected_pages = list(range(PAGES)) if eager else touched
        expected_maps = [(BASE + page * PAGE_SIZE, 0 if eager else 1) for page in expected_pages]
        expected_faults = [] if eager else [
            (BASE + page * PAGE_SIZE + (0 if page == 7 else PAGE_SIZE - 1), 6 if page == 7 else 4)
            for page in touched
        ]
        maps = [(i, int(fields["address"]), int(fields["reason"]))
                for i, (name, fields) in enumerate(events)
                if name == "anon-map" and fields["pid"] == pid]
        faults = [(int(fields["address"]), int(fields["error"])) for name, fields in events[index + 1:]
                  if name == "anon-fault" and fields["pid"] == pid]
        if int(reservation["resident"]) != reserved or [(address, reason) for _, address, reason in maps] != expected_maps:
            raise RuntimeError(f"Unexpected resident frame mappings for {mode}")
        if any((map_index < index) != eager for map_index, _, _ in maps) or faults != expected_faults:
            raise RuntimeError(f"Unexpected mapping order or fault codes for {mode}")
        if f"vm-demo: touched {len(touched)}, resident after access {resident}" not in lines:
            raise RuntimeError(f"Unexpected console result for {mode}")
        releases = [fields for name, fields in events[index + 1:]
                    if name == "anon-release" and fields["pid"] == pid]
        if len(releases) != 1 or (int(releases[0]["resident"]), int(releases[0]["freed"])) != (resident, resident):
            raise RuntimeError(f"The physical allocator did not recover all {resident} frames for {mode}")
        results.append(f"{mode}: {reserved} frames at reservation, {resident} after access, {len(faults)} recovered faults")

    if lines.count("vm-demo: resident after release 0") != len(WORKLOADS):
        raise RuntimeError("Both workloads must release their frames")
    return results


def check_boundary(events):
    for index, (name, fields) in enumerate(events):
        if name == "user-page-fault" and fields["address"] == str(BASE + PAGE_SIZE) and fields["error"] == "4":
            if any(event == "process-reaped" and item["child"] == fields["pid"] and item["status"] == "139"
                   for event, item in events[index + 1:]):
                return "Access beyond a one-page reservation exited with status 139. The shell continued."
    raise RuntimeError("Expected the out-of-region access to fault and be reaped")


def main():
    parser = argparse.ArgumentParser(description="Record the Lab 4 virtual memory workloads")
    parser.add_argument("policy", choices=("eager", "demand-zero"))
    policy = parser.parse_args().policy
    logs = Path("lab-vm")
    logs.mkdir(exist_ok=True)
    summary = logs / "summary.txt"
    summary.unlink(missing_ok=True)

    try:
        with tempfile.TemporaryDirectory(prefix="kanha-vm-") as temporary:
            root = Path(temporary) / "root.img"
            shutil.copyfile(SEED, root)
            trace = run_commands(root, logs, "memory", [
                ("vm-demo sparse", "vm-demo: resident after release 0"),
                ("vm-demo full", "vm-demo: resident after release 0"),
                ("vm-demo inherit", f"vm-demo: parent resident {4 if policy == 'eager' else 2}, page 0 = 11"),
                ("vm-demo outside", "vm-demo: reading beyond the reserved page"),
                ("pwd", "/"),
            ])
        console = ANSI.sub(b"", (logs / "memory.console").read_bytes()).decode()
        events = read_trace(trace)
        reports = check_workloads(events, policy, console)
        expected_child = "4 -> 4" if policy == "eager" else "2 -> 3"
        if f"vm-demo: child resident {expected_child}, page 0 = 99" not in console.splitlines():
            raise RuntimeError("The fork exercise did not preserve private page contents")
        boundary = check_boundary(events)
    except (OSError, ValueError, RuntimeError, subprocess.SubprocessError) as error:
        parser.exit(1, f"lab-vm: {error}\nSee {logs.resolve()}\n")

    report = "\n".join([f"Memory policy: {policy}", *reports, boundary]) + "\n"
    summary.write_text(report)
    print(report, end="")
    print(f"Recordings saved in {logs.resolve()}")


if __name__ == "__main__":
    main()
