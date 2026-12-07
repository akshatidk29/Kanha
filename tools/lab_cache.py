import argparse
from pathlib import Path
import shutil
import subprocess
import tempfile

from lab import SEED, read_trace, run_commands
from lab_exercise import debugfs


POLICIES = {"lru": "0", "fifo": "1"}
NOTE = "/cache-note"
PAYLOAD = "same file, two reads"


def check_demo(events, policy):
    begin = next((i for i, (name, _) in enumerate(events) if name == "cache-demo-begin"), None)
    end = next((i for i, (name, _) in enumerate(events) if name == "cache-demo-end"), None)
    if begin is None or end is None or begin >= end:
        raise RuntimeError("Missing or out-of-order cache demo markers")
    settings = events[begin][1]
    slots, first = int(settings["slots"]), int(settings["first"])
    if not any(name == "cache-policy" and fields["id"] == POLICIES[policy]
               and int(fields["slots"]) == slots for name, fields in events[:begin]):
        raise RuntimeError(f"Expected the {policy} cache policy")

    requests = []
    for name, fields in events[begin + 1:end]:
        if name == "cache-demo-request":
            if int(fields["index"]) != len(requests):
                raise RuntimeError("Cache fixture request indices are out of order")
            requests.append((int(fields["block"]), []))
        elif requests:
            requests[-1][1].append((name, fields))

    blocks = list(range(first, first + slots)) + [first, first + slots, first]
    if [block for block, _ in requests] != blocks or int(events[end][1]["requests"]) != len(blocks):
        raise RuntimeError("The guest did not run the expected block sequence")

    tail = ["cache-hit", "cache-miss", "cache-hit" if policy == "lru" else "cache-miss"]
    outcomes = ["cache-miss"] * slots + tail
    drive = events[end][1]["drive"]
    evicted = []
    for (block, recorded), outcome in zip(requests, outcomes):
        lookup = [(name, fields["block"], fields["drive"]) for name, fields in recorded
                  if name in ("cache-hit", "cache-miss")]
        sectors = [fields["lba"] for name, fields in recorded
                   if name == "ata-read-done" and fields["drive"] == drive]
        expected_sectors = [str(2 * block), str(2 * block + 1)] if outcome == "cache-miss" else []
        if lookup != [(outcome, str(block), drive)] or sectors != expected_sectors:
            raise RuntimeError(f"Unexpected cache or ATA activity for block {block}")
        evicted.extend(int(fields["block"]) for name, fields in recorded if name == "cache-evict")

    expected = [first + 1] if policy == "lru" else [first, first + 1]
    if evicted != expected:
        raise RuntimeError(f"Expected evicted blocks {expected}, saw {evicted}")

    return [
        f"Demo requests: {len(requests)}",
        f"Hits: {outcomes.count('cache-hit')}",
        f"Misses: {outcomes.count('cache-miss')}",
        f"Evicted blocks: {', '.join(map(str, evicted))}",
    ]


def check_file(events, block):
    reads = [(i, fields["pid"]) for i, (name, fields) in enumerate(events)
             if name == "ext2-read" and fields["block"] == str(block)]
    if len(reads) != 2 or reads[0][1] == reads[1][1]:
        raise RuntimeError(f"Expected two separate cat processes to read ext2 block {block}")

    lbas = [str(2 * block), str(2 * block + 1)]
    for (index, pid), outcome, expected in zip(reads, ("cache-miss", "cache-hit"), (lbas, [])):
        relevant = [(name, fields) for name, fields in events[index + 1:] if fields["pid"] == pid]
        lookup = next((name for name, fields in relevant
                       if name in ("cache-hit", "cache-miss") and fields["block"] == str(block)), None)
        sectors = [fields["lba"] for name, fields in relevant
                   if name == "ata-read-done" and fields["lba"] in lbas]
        if lookup != outcome or sectors != expected:
            raise RuntimeError(f"Expected {outcome} and ATA sectors {expected} for cat PID {pid}")

    return f"ext2 file block {block}: cold read at ATA sectors {lbas[0]} and {lbas[1]}, then a cache hit."


def main():
    parser = argparse.ArgumentParser(description="Record the Lab 10 cache workloads")
    parser.add_argument("policy", choices=POLICIES)
    policy = parser.parse_args().policy
    logs = Path("lab-cache")
    logs.mkdir(exist_ok=True)
    summary = logs / "summary.txt"
    summary.unlink(missing_ok=True)

    try:
        with tempfile.TemporaryDirectory(prefix="kanha-cache-") as temporary:
            directory = Path(temporary)
            image = directory / "root.img"
            payload = directory / "payload"
            shutil.copyfile(SEED, image)
            payload.write_text(PAYLOAD + "\n")
            debugfs(image, f"write {payload} {NOTE}", write=True)
            block = int(debugfs(image, f"blocks {NOTE}").strip())
            trace = run_commands(image, logs, "cache", [(f"cat {NOTE}", PAYLOAD)] * 2)
        events = read_trace(trace)
        demo = check_demo(events, policy)
        file_read = check_file(events, block)
    except (OSError, ValueError, RuntimeError, subprocess.SubprocessError) as error:
        parser.exit(1, f"lab-cache: {error}\nSee {logs.resolve()}\n")

    report = "\n".join([f"Cache policy: {policy}", *demo, file_read]) + "\n"
    summary.write_text(report)
    print(report, end="")
    print(f"Recordings saved in {logs.resolve()}")


if __name__ == "__main__":
    main()
