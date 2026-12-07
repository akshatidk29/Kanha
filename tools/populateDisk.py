from pathlib import Path
import subprocess
import sys
import tempfile


disk_image = Path(sys.argv[1]).resolve()
bin_dir = Path(sys.argv[2]).resolve()

if not disk_image.exists():
    subprocess.run(["mke2fs", "-b", "1024", "-I", "128", "-F", "-O", "none",
                    "-m", "0", disk_image, "32M"], check=True)

# Give debugfs simple relative host paths. Its command parser is independent of
# subprocess argument quoting, and some command errors leave exit status zero.
with tempfile.TemporaryDirectory(prefix="kanha-binaries-") as directory:
    staging = Path(directory)

    def debugfs(command, *, write=False):
        return subprocess.run(["debugfs", *(["-w"] if write else []), "-R", command, disk_image],
                              cwd=staging, check=True, capture_output=True, text=True).stdout

    for name in ("bin", "work"):
        debugfs(f"mkdir /{name}", write=True)
        if "Type: directory" not in debugfs(f"stat /{name}"):
            raise RuntimeError(f"Could not prepare /{name} in {disk_image}")

    binaries = [entry for entry in sorted(bin_dir.iterdir()) if entry.is_file()]
    if not binaries:
        raise RuntimeError(f"No user binaries found in {bin_dir}")

    for source in binaries:
        target = f"/bin/{source.name}"
        (staging / "program").write_bytes(source.read_bytes())
        debugfs(f"rm {target}", write=True)
        debugfs(f"write program {target}", write=True)
        (staging / "installed").unlink(missing_ok=True)
        debugfs(f"dump {target} installed")
        if not (staging / "installed").exists() or (staging / "installed").read_bytes() != (staging / "program").read_bytes():
            raise RuntimeError(f"Could not verify {target} in {disk_image}")

print("Populated disk.img with user binaries in /bin")
