"""Exercise the real watcher loop with a deterministic build and preview process."""
import importlib.util
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import Mock, patch

SCRIPT = Path(__file__).resolve().parents[1] / "tools/watch_simulator.py"
SPEC = importlib.util.spec_from_file_location("watch_simulator", SCRIPT)
watcher = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(watcher)


class WatchTests(unittest.TestCase):
    def test_shared_widget_structure_requires_host_rebuild(self):
        self.assertNotIn(watcher.ROOT / "src/shared/page_shell.h", watcher.LIVE_FILES)

    def exercise(self, operations, exit_code=0, exit_during_build=False, modules=True):
        with tempfile.TemporaryDirectory() as folder:
            build_dir = Path(folder)
            module = build_dir / "preview.fake"
            module.write_text("candidate", encoding="utf-8")
            if modules:
                (build_dir / "simulator-layout-Debug.txt").write_text(str(module), encoding="utf-8")
            sources = {watcher.LIVE_LAYOUT: 0, watcher.LIVE_STYLE: 0, watcher.ROOT / "src/app/app.cpp": 0}
            process = Mock()
            process.poll.return_value = None
            request = None
            status_path = None
            messages = []
            builds = 0
            operation = iter(operations)

            def launch(manifest, request_file, checkpoint, status):
                nonlocal request, status_path
                request = request_file
                status_path = status
                return process, None

            def edit(_):
                action = next(operation, "exit")
                if action == "exit":
                    process.poll.return_value = exit_code
                elif action == "host":
                    sources[watcher.ROOT / "src/app/app.cpp"] += 1
                elif action == "style":
                    sources[watcher.LIVE_STYLE] += 1
                else:
                    sources[watcher.LIVE_LAYOUT] += 1

            def compile_(command, **kwargs):
                nonlocal builds
                builds += 1
                if builds > 1 and exit_during_build:
                    process.poll.return_value = exit_code
                return subprocess.CompletedProcess(command, int(builds == 2 and "bad" in operations))

            def report(message):
                messages.append(message)
                if message.startswith(("Host changed.", "Build ready.")):
                    self.assertEqual(status_path.read_text().strip(), "reopen")
                if "last good preview stays open" in message:
                    self.assertEqual(status_path.read_text().strip(), "error")
                if message.startswith("Layout change sent"):
                    self.assertEqual(status_path.read_text().strip(), "current")
                    self.assertIsNone(process.poll())
                    self.assertEqual(Path(request.read_text().strip()).read_text(), "candidate")
                    process.terminate.assert_not_called()

            with patch.multiple(watcher, snapshot=lambda: dict(sources),
                                launch=Mock(side_effect=launch), report=report, SETTLE=0), \
                 patch.object(watcher.subprocess, "run", side_effect=compile_), \
                 patch.object(watcher.time, "sleep", side_effect=edit):
                result = watcher.watch(build_dir, "Debug")
                watcher.launch.assert_called_once()
                process.terminate.assert_not_called()
            return result, messages

    def test_layout_reload_survives_build_error_in_same_process(self):
        code, messages = self.exercise(["bad", "fix"])
        self.assertEqual(code, 0)
        self.assertTrue(any("last good preview stays open" in m for m in messages))
        self.assertEqual(sum(m.startswith("Layout change sent") for m in messages), 1)

    def test_row_style_hot_reloads_in_existing_preview(self):
        code, messages = self.exercise(["style"])
        self.assertEqual(code, 0)
        self.assertEqual(sum(m.startswith("Layout change sent") for m in messages), 1)

    def test_host_changes_never_restart_window_or_hot_load_stale_abi(self):
        code, messages = self.exercise(["host", "layout"])
        self.assertEqual(code, 0)
        self.assertTrue(any(m.startswith("Host changed.") for m in messages))
        self.assertFalse(any(m.startswith("Layout change sent") for m in messages))

    def test_exit_never_opens_replacement_even_if_build_is_running(self):
        for code in (0, 7, -9):
            for during in (False, True):
                with self.subTest(code=code, during_build=during):
                    result, messages = self.exercise(["layout"] if during else [], code, during)
                    self.assertEqual(result, code if code >= 0 else 128 - code)
                    self.assertEqual(messages.count("Preview opened."), 1)
                    self.assertFalse(any(m.startswith("Layout change sent") for m in messages))

    def test_duplicate_watch_cannot_acquire_the_same_build(self):
        with tempfile.TemporaryDirectory() as folder:
            path = Path(folder) / "watch.lock"
            with watcher.preview_lock(path):
                with self.assertRaises(watcher.PreviewAlreadyRunning):
                    with watcher.preview_lock(path):
                        self.fail("duplicate watch obtained the lock")
            with watcher.preview_lock(path):
                pass

    def test_launch_isolates_preferences_and_runtime_for_each_build(self):
        environments = []
        with tempfile.TemporaryDirectory() as folder:
            for name in ("one", "two"):
                build = Path(folder) / name
                build.mkdir()
                manifest = build / "simulator-Debug.txt"
                manifest.write_text(str(build / "fake-preview"), encoding="utf-8")
                with patch.object(watcher.subprocess, "Popen") as popen:
                    watcher.launch(manifest)
                env = popen.call_args.kwargs["env"]
                environments.append(env)
                for variable, child in (("XDG_CONFIG_HOME", "config"), ("XDG_RUNTIME_DIR", "run")):
                    directory = build.resolve() / ".preview" / child
                    self.assertEqual(env[variable], str(directory))
                    self.assertTrue(directory.is_dir())
                    if watcher.os.name != "nt":
                        self.assertEqual(directory.stat().st_mode & 0o777, 0o700)
            for variable in ("XDG_CONFIG_HOME", "XDG_RUNTIME_DIR"):
                self.assertNotEqual(environments[0][variable], environments[1][variable])

    def test_non_hot_reload_platform_leaves_window_open(self):
        code, messages = self.exercise(["layout"], modules=False)
        self.assertEqual(code, 0)
        self.assertTrue(any(m.startswith("Build ready.") for m in messages))
        self.assertFalse(any(m.startswith("Layout change sent") for m in messages))


if __name__ == "__main__":
    unittest.main()
