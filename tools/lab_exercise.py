import argparse
import hashlib
import os
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

from lab import ANSI, SEED, run_commands


NOTE = "/note"
PAYLOAD = "kanha-exercise"


def debugfs(image, command, *, write=False):
    args = ["debugfs"]
    if write:
        args.append("-w")
    return subprocess.run(
        [*args, "-R", command, str(image)],
        check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE,
        text=True, timeout=10,
    ).stdout


def digest(image):
    checksum = hashlib.sha256()
    with image.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            checksum.update(chunk)
    return checksum.hexdigest()


def source_revision(source):
    try:
        commit = subprocess.check_output(
            ["git", "-C", source, "rev-parse", "HEAD"],
            stderr=subprocess.DEVNULL, text=True, timeout=10,
        ).strip()
        status = subprocess.check_output(
            ["git", "-C", source, "status", "--porcelain"],
            stderr=subprocess.DEVNULL, text=True, timeout=10,
        )
    except (OSError, subprocess.SubprocessError):
        return "unavailable"
    return f"{commit} (working tree has changes)" if status else commit


def record(build, source, output):
    revision = source_revision(source)
    seed = build / SEED
    for name in ("kanha.img", "kernel.elf"):
        shutil.copyfile(build / name, output / name)

    baseline = output / "baseline.img"
    case_a = output / "case-a.img"
    case_b = output / "case-b.img"
    shutil.copyfile(seed, baseline)

    write = f"writefile {NOTE} {PAYLOAD}"
    read = f"cat {NOTE}"
    missing_file = f"cat: cannot open {NOTE}"
    with tempfile.TemporaryDirectory(prefix="kanha-exercise-gdb-") as temporary:
        run_commands(
            baseline, output, "original",
            [(write, None), (read, PAYLOAD), (read, PAYLOAD)],
            Path(temporary) / "gdb.sock",
        )

    stat = debugfs(baseline, f"stat {NOTE}")
    match = re.search(r"^Inode:\s+(\d+)", stat, re.MULTILINE)
    if not match or debugfs(baseline, read) != f"{PAYLOAD}\n":
        raise RuntimeError("The original recording did not produce a readable file on disk")
    inode = int(match[1])
    run_commands(baseline, output, "control-reboot", [(read, PAYLOAD)])

    shutil.copyfile(seed, case_a)
    shutil.copyfile(baseline, case_b)
    # Isolate the missing name from the inode and data using a copy of the saved disk.
    debugfs(case_b, f"unlink {NOTE}", write=True)

    run_commands(case_a, output, "case-a", [(read, missing_file)])
    run_commands(case_b, output, "case-b", [(read, missing_file)])
    factory_hash = digest(seed)
    image_hashes = {image.name: digest(image) for image in (baseline, case_a, case_b)}
    if image_hashes[case_a.name] != factory_hash or debugfs(case_b, f"cat <{inode}>") != f"{PAYLOAD}\n":
        raise RuntimeError("The case images do not reproduce the expected disk state")

    for console in output.glob("*.console"):
        console.write_bytes(ANSI.sub(b"", console.read_bytes()).replace(b"\r\n", b"\n"))

    details = [
        f"Source revision: {revision}",
        "Capture command: cmake --build build/labs --target lab-exercise",
        f"Original guest commands: {write}, {read}, {read}",
        f"Reboot guest command: {read}",
        "Cases use controlled disk changes between boots.",
        "",
        "SHA-256 after recording",
        f"{factory_hash}  factory image",
    ]
    details.extend(f"{checksum}  {name}" for name, checksum in image_hashes.items())
    details.append("")
    for tool, flag in (("qemu-system-i386", "--version"), ("gdb", "--version"), ("debugfs", "-V")):
        version = subprocess.check_output(
            [tool, flag], stderr=subprocess.STDOUT, text=True, timeout=10,
        ).splitlines()[0]
        details.append(version)
    (output / "capture.txt").write_text("\n".join(details) + "\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    source = parser.parse_args().source.resolve()
    build = Path.cwd()
    try:
        output = Path(tempfile.mkdtemp(prefix="lab-exercise-", dir=build))
        print(f"Writing exercise recordings to {output}", flush=True)
        os.chdir(output)
        record(build, source, output)
    except (OSError, RuntimeError, subprocess.SubprocessError) as error:
        parser.exit(1, f"lab-exercise: {error}\n")
    print(f"Exercise recordings verified. Open {output / 'capture.txt'} for the manifest.")


if __name__ == "__main__":
    main()
