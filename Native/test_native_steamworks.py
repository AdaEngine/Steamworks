import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
from zipfile import ZipFile


NATIVE = Path(__file__).resolve().parent
ENGINE_ROOT = os.environ.get("ADAENGINE_SOURCE")
ROOT = Path(ENGINE_ROOT) if ENGINE_ROOT else Path()
INCLUDE = ROOT / "Sources/CAdaNativeExtension/include"


@unittest.skipUnless(os.name == "nt" and shutil.which("cl") and ENGINE_ROOT, "Requires x64 MSVC and ADAENGINE_SOURCE")
class NativeSteamworksTests(unittest.TestCase):
    def run_compiler(self, directory, arguments):
        run = subprocess.run(["cl", "/nologo", "/W4", "/WX", "/std:c11", "/MT", *arguments],
                             cwd=directory, capture_output=True, text=True, check=False)
        self.assertEqual(run.returncode, 0, run.stdout + run.stderr)

    def test_release_package_and_game_lifecycle(self):
        with tempfile.TemporaryDirectory(prefix="ada-steam-native-") as work:
            output = Path(work)
            archive = output / "steamworks-native-1.0.1.zip"
            builder = NATIVE / "build_extension.py"
            build = subprocess.run(
                [sys.executable, str(builder), str(archive), "--engine-root", str(ROOT)],
                capture_output=True, text=True, check=False,
            )
            self.assertTrue(archive.is_file(), f"The Windows build did not produce the Steamworks ZIP. {build.stdout}{build.stderr}")
            self.assertEqual(build.returncode, 0, build.stderr)
            with ZipFile(archive) as package:
                self.assertIn("native-extension.json", package.namelist(), "The Windows Store ZIP must use the native extension manifest")
                manifest = json.loads(package.read("native-extension.json"))
                self.assertEqual(manifest["version"], "1.0.1")
                self.assertEqual(manifest["id"], "adaengine.steamworks")
                self.assertEqual(manifest["abiVersion"], 2)
                self.assertEqual(manifest["windowsX64"]["localDependencies"][0]["path"], "bin/windows-x64/steam_api64.dll")
                self.assertNotIn("bin/windows-x64/steam_api64.dll", package.namelist())
                api = json.loads(package.read(manifest["api"]))
                self.assertEqual(api["namespace"], "SteamAchievements")
                self.assertEqual(api["revision"], 2)
                self.assertTrue({"unlockAchievement", "createLobby", "inviteFriend", "sendCoopText"}.issubset(
                    method["name"] for method in api["methods"]))
                library = output / "ada_steamworks.dll"
                library.write_bytes(package.read(manifest["windowsX64"]["library"]))
            fixture = output / "steam_api64.dll"
            check = output / "adapter_test.exe"
            for arguments in (
                ["/LD", str(NATIVE / "Tests/steam_fixture.c"), f"/Fe:{fixture}"],
                [f"/I{INCLUDE}", str(ROOT / "Sources/CAdaNativeExtension/Windows.c"),
                 str(NATIVE / "Tests/adapter_test.c"), f"/Fe:{check}"],
            ):
                self.run_compiler(output, arguments)
            for mode in ("developer", "exported"):
                launch_directory = output / mode
                launch_directory.mkdir()
                exercised = subprocess.run(
                    [str(check), str(fixture), str(library), mode], cwd=launch_directory,
                    capture_output=True, text=True, check=False,
                )
                self.assertEqual(exercised.returncode, 0, exercised.stdout + exercised.stderr)
                self.assertIn("verified native Steamworks lifecycle", exercised.stdout)

            coop_dir = output / "coop"
            coop_dir.mkdir()
            coop_fixture = coop_dir / "steam_api64.dll"
            coop_check = coop_dir / "coop_test.exe"
            self.run_compiler(coop_dir, ["/LD", "/DCOOP_FIXTURE", str(NATIVE / "Tests/steam_fixture.c"),
                                        str(NATIVE / "Tests/coop_fixture.c"), f"/Fe:{coop_fixture}"])
            self.run_compiler(coop_dir, [f"/I{INCLUDE}", str(ROOT / "Sources/CAdaNativeExtension/Windows.c"),
                                        str(NATIVE / "Tests/coop_test.c"), f"/Fe:{coop_check}"])
            for mode in ("host", "guest", "cold", "full", "incompatible", "retry"):
                with self.subTest(coop_mode=mode):
                    arguments = [str(coop_check), str(coop_fixture), str(library), mode]
                    if mode == "cold":
                        arguments.extend(["+connect_lobby", "900001"])
                    exercised = subprocess.run(arguments, cwd=coop_dir, capture_output=True, text=True, check=False)
                    self.assertEqual(exercised.returncode, 0, exercised.stdout + exercised.stderr)
                    self.assertIn("verified native Steam co-op lifecycle", exercised.stdout)

    @unittest.skipUnless(os.environ.get("STEAMWORKS_SDK_HEADERS"), "Set the Steamworks SDK public/steam header path")
    def test_steam_sdk_abi(self):
        headers = Path(os.environ["STEAMWORKS_SDK_HEADERS"])
        with tempfile.TemporaryDirectory(prefix="ada-steam-sdk-") as work:
            run = subprocess.run(["cl", "/nologo", "/std:c++17", "/W4", "/WX", f"/external:I{headers}", f"/external:I{headers.parent}", "/external:W0",
                                  "/c", str(NATIVE / "Tests/sdk_abi_test.cpp")],
                                 cwd=work, capture_output=True, text=True, check=False)
            self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
