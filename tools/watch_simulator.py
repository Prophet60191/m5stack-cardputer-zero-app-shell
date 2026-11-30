#!/usr/bin/env python3
"""Watch a desktop build and refresh its layout in the same window."""

import argparse
from contextlib import contextmanager
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
SOURCE_DIRS = ("src", "assets", "config", "cmake", "examples")
BUILD_FILES = ("CMakeLists.txt", "app-identity.cmake", "vcpkg.json",
               "vcpkg-configuration.json")
POLL = 0.20
SETTLE = 0.40
LIVE_LAYOUT = ROOT / "src/app/starter_ui_layout.h"
LIVE_STYLE = ROOT / "src/shared/row_focus_style.h"
LIVE_FILES = {LIVE_LAYOUT, LIVE_STYLE}


def snapshot():
    paths = [ROOT / name for name in BUILD_FILES]
    for name in SOURCE_DIRS:
        paths.extend(p for p in (ROOT / name).rglob("*") if not p.name.startswith("."))
    result = {}
    for path in paths:
        try:
            if path.is_file():
                stat = path.stat()
                result[path] = (stat.st_mtime_ns, stat.st_size, stat.st_ino)
        except FileNotFoundError:
            # An editor can replace a file atomically while this scan is in progress.
            pass
    return result


def stop(process):
    if process is None or process.poll() is not None:
        return
    process.terminate()
    try:
        process.wait(timeout=3)
    except subprocess.TimeoutExpired:
        process.kill()
        process.wait()


def launch(manifest, request=None, checkpoint=None, status=None):
    binary = Path(manifest.read_text(encoding="utf-8").strip())
    stage = None
    try:
        if os.name == "nt":
            # Windows locks running executables and DLLs. Run a copy so the next
            # build can still write its outputs while the last good preview runs.
            stage = tempfile.TemporaryDirectory(prefix="cardputer-simulator-")
            dest = Path(stage.name)
            for dll in binary.parent.glob("*.dll"):
                shutil.copy2(dll, dest / dll.name)
            binary = shutil.copy2(binary, dest / binary.name)
        env = dict(os.environ)
        # Each configured preview owns its preferences; never use device/user state.
        local = manifest.parent.resolve() / ".preview"
        local.mkdir(mode=0o700, exist_ok=True)
        for variable, name in (("XDG_CONFIG_HOME", "config"), ("XDG_RUNTIME_DIR", "run")):
            directory = local / name
            directory.mkdir(mode=0o700, exist_ok=True)
            directory.chmod(0o700)
            env[variable] = str(directory)
        if request is not None:
            env["CP0_PREVIEW_LAYOUT"] = str(request)
        if checkpoint is not None:
            env["CP0_PREVIEW_SESSION"] = str(checkpoint)
        if status is not None:
            env["CP0_PREVIEW_STATUS"] = str(status)
        return subprocess.Popen([str(binary)], cwd=ROOT, env=env), stage
    except BaseException:
        if stage is not None:
            stage.cleanup()
        raise


def report(message):
    print(f"[simulator watch] {message}", flush=True)


def preview_exited(code):
    if code == 0:
        report("Window closed. Watch stopped.")
        return 0
    report(f"Simulator exited with code {code}. Watch stopped; rerun it when ready.")
    return code if code > 0 else 128 - code


def watch(build, config, checkpoint=None):
    manifest = build / f"simulator-{config}.txt"
    module_manifest = build / f"simulator-layout-{config}.txt"
    process = stage = None
    host_sources = None
    generation = 0
    work = tempfile.TemporaryDirectory(prefix="cardputer-layout-")
    workdir = Path(work.name)
    request = workdir / "current.txt"
    status = workdir / "status.txt"

    def show_status(value):
        tmp = workdir / "next-status.txt"
        tmp.write_text(value + "\n", encoding="utf-8")
        tmp.replace(status)

    last_built = None
    observed = snapshot()
    changed_at = time.monotonic() - SETTLE
    report("Watching source, assets and config. Close the window or press Ctrl+C to stop.")
    try:
        while True:
            if process is not None and (code := process.poll()) is not None:
                return preview_exited(code)
            current = snapshot()
            if current != observed:
                observed = current
                changed_at = time.monotonic()
            if current == last_built or time.monotonic() - changed_at < SETTLE:
                time.sleep(POLL)
                continue
            last_built = current
            report("Building…")
            result = subprocess.run(
                ["cmake", "--build", str(build), "--config", config], cwd=ROOT
            )
            if process is not None and (code := process.poll()) is not None:
                return preview_exited(code)
            if result.returncode != 0:
                if process is not None and process.poll() is None:
                    show_status("error")
                    report("Build failed. The last good preview stays open; save a fix to retry.")
                else:
                    report("Build failed. Save a fix to retry.")
                continue
            # If files changed during compilation, wait for a stable build before publishing.
            if snapshot() != last_built:
                continue
            try:
                host_now = {p: v for p, v in current.items() if p not in LIVE_FILES}
                if process is None:
                    request.unlink(missing_ok=True)
                    show_status("current")
                    process, stage = launch(manifest, request if module_manifest.is_file() else None,
                                            checkpoint, status)
                    host_sources = host_now
                    report("Preview opened.")
                elif not module_manifest.is_file():
                    show_status("reopen")
                    report("Build ready. Close and rerun watch mode to apply it on this platform.")
                elif host_now != host_sources:
                    show_status("reopen")
                    report("Host changed. Close and rerun watch mode to apply it; this window stays open.")
                else:
                    module = Path(module_manifest.read_text(encoding="utf-8").strip())
                    generation += 1
                    published = workdir / f"layout-{generation}{module.suffix}"
                    shutil.copy2(module, published)
                    next_request = workdir / "next.txt"
                    next_request.write_text(str(published) + "\n", encoding="utf-8")
                    next_request.replace(request)
                    if generation > 3:
                        (workdir / f"layout-{generation - 3}{module.suffix}").unlink(missing_ok=True)
                    show_status("current")
                    report("Layout change sent to the existing preview.")
            except (OSError, ValueError) as error:
                report(f"Could not update simulator: {error}. Save a change to retry.")
    except KeyboardInterrupt:
        report("Watch stopped.")
        return 0
    finally:
        stop(process)
        if stage is not None:
            stage.cleanup()
        work.cleanup()


class PreviewAlreadyRunning(Exception):
    pass


@contextmanager
def preview_lock(path):
    # The OS releases the lock on exit, even if a watcher crashes. A lock file
    # left on disk is not itself evidence that a preview is still running.
    with path.open("a+b") as lock:
        lock.seek(0)
        try:
            if os.name == "nt":
                import msvcrt
                msvcrt.locking(lock.fileno(), msvcrt.LK_NBLCK, 1)
            else:
                import fcntl
                fcntl.flock(lock.fileno(), fcntl.LOCK_EX | fcntl.LOCK_NB)
        except OSError as error:
            raise PreviewAlreadyRunning from error
        yield


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build_dir", type=Path, help="configured CMake desktop build directory")
    parser.add_argument("--config", choices=("Debug", "Release"), default="Debug")
    parser.add_argument("--fresh", action="store_true",
                        help="start at Home and forget the local preview checkpoint")
    args = parser.parse_args()
    build = args.build_dir.resolve()
    if not (build / "CMakeCache.txt").is_file():
        parser.error(f"{build} is not configured; run a desktop CMake configure preset first")
    if shutil.which("cmake") is None:
        parser.error("cmake was not found on PATH")
    settings = (build / "CMakeCache.txt").read_text(encoding="utf-8").splitlines()
    if "USE_DESKTOP:BOOL=OFF" in settings:
        parser.error("watch mode requires a desktop build (USE_DESKTOP=ON)")
    try:
        local = build / ".preview"
        local.mkdir(mode=0o700, exist_ok=True)
        with preview_lock(local / "watch.lock"):
            checkpoint = local / "session.txt"
            if args.fresh:
                checkpoint.unlink(missing_ok=True)
            return watch(build, args.config, checkpoint)
    except PreviewAlreadyRunning:
        parser.error("there is already a watch preview for this build; keep using its window")
    except OSError as error:
        parser.error(f"could not prepare local preview state: {error}")


if __name__ == "__main__":
    raise SystemExit(main())
