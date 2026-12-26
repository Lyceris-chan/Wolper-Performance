#!/usr/bin/env python3
"""Install or restore this specific local Paladins build via Tempest's mod CLI."""
import fcntl
import hashlib
import json
import os
from pathlib import Path
import shutil
import socket
import stat
import struct
import subprocess
import sys
import tempfile
import zipfile

from verify_local import verify, require

ROOT = Path(__file__).resolve().parent
sys.path.insert(0, str(ROOT / "profile"))
import tune

HOME = Path.home()
GAME = HOME / "Games/Steam/steamapps/common/Paladins"
PREFIX = HOME / ".config/com.lowrezstudio.tempest/prefix-proton-444090/pfx"
TEMP = HOME / ".local/share/com.lowrezstudio.tempest"
SOURCE = "wolper-performance"
TARGET = "wolper-performance-proton"
DLL = "dlls/64/WolperPerformance.dll"
LOCAL = ROOT / "out/WOLPER-Performance-5.3.0+proton.4.tempest"
ORIG = ROOT / "snapshots/5.3.0.tempest"
CACHE = TEMP / "mod-cache/wolper-performance/5.3.0.tempest"
ORIGINAL_HASH = "6dd213b3b3834d0d76ab3f8128096d36e2ab5336077bd8adcfc91a288afc3d67"
FINGERPRINT = "CEF038EF563935CDC1C28D4C85375405515B7460"
CONFIG = {
    "performance.json": PREFIX / "drive_c/users/steamuser/AppData/Roaming/Wolper/performance.json",
    "fps-unlocker.toml": GAME / "ChaosGame/Config/mods/fps-unlocker.toml",
    "tempest-launcher-lowlatency": HOME / ".local/bin/tempest-launcher-lowlatency",
}


def digest(data):
    return hashlib.sha256(data).hexdigest()


def wine_session_active():
    p = PREFIX.stat()
    server_dir = Path(f"/tmp/.wine-{os.getuid()}/server-{p.st_dev:x}-{p.st_ino:x}")
    lock = server_dir / "lock"
    if lock.is_file():
        with lock.open("rb") as f:
            # struct flock { short l_type, l_whence; off_t l_start, l_len; pid_t l_pid; }
            flock = struct.pack("hhqqI", fcntl.F_RDLCK, 0, 0, 0, 0)
            res = fcntl.fcntl(f.fileno(), fcntl.F_GETLK, flock)
            l_type = struct.unpack("hhqqI", res)[0]
            if l_type != fcntl.F_UNLCK:
                return True
    sock = server_dir / "socket"
    if sock.is_socket():
        s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
        try:
            s.connect(str(sock))
            return True
        except OSError:
            return False
        finally:
            s.close()
    return False


def check_idle():
    require(not wine_session_active(), "The Paladins Wine session is open. Close Paladins before switching packages.")
    if (TEMP/"SingletonLock").is_symlink():
        print("Restart Tempest before the next game so it reads the launcher environment.")


def write_file(path, data):
    require(not path.is_symlink(), f"Unexpected link at {path}")
    mode = stat.S_IMODE(path.stat().st_mode) if path.exists() else 0o600
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as tmp:
        tmp.write(data)
        tmp.flush()
        os.fchmod(tmp.fileno(), mode)
        os.fsync(tmp.fileno())
    try:
        os.replace(tmp.name, path)
    finally:
        Path(tmp.name).unlink(missing_ok=True)


def cli(game, action, *options, check=True):
    run = subprocess.run(["tempest", "mod", action, game, *options, "--json"],
                         capture_output=True, text=True)
    if not run.stdout.strip():
        raise RuntimeError(run.stderr.strip())
    result = json.loads(run.stdout)
    if check and (run.returncode or not result.get("Success", True)):
        raise RuntimeError(result.get("Message") or run.stderr)
    return result


def mods(game):
    return {entry["Id"]: entry for entry in cli(game, "list")["Mods"]}


def other(installed):
    return {k: v for k, v in installed.items() if k not in (SOURCE, TARGET)}


def verify_install(game, mod, package):
    entry = mods(game)[mod]
    require(entry["Enabled"] and entry["Verified"], f"Inactive or unsigned package {mod}")
    folder = game/".tempest/v2/mods"/mod
    with zipfile.ZipFile(package) as z:
        for name in z.namelist():
            require((folder/name).read_bytes() == z.read(name), f"Installed {name} differs from package")
    if mod == TARGET:
        require(entry["Signer"] == FINGERPRINT, "Unexpected signing key")
        require(any(i["Id"] == SOURCE for i in entry["Incompatible"]), "Conflict rule missing")
    print(f"Checked installed {entry['Name']} {entry['Version']} including DLL, manifest and signature")


def install_options(game, archive):
    args = [archive]
    result = cli(game, "install", *args, "--defer", check=False)
    if result.get("Unverified") and archive == LOCAL:
        # The offline Tempest CLI recognises only built-in keys. Approve only
        # this locally built, independently verified archive for this one call.
        require(FINGERPRINT in (result.get("Signer") or ""), "Unrecognised local signature")
        verify(LOCAL, ROOT/"source/out/build/proton/bin/WolperPerformance.dll")
        require(digest(LOCAL.read_bytes()) == Path(str(LOCAL)+".sha256").read_text().split()[0], "Archive changed")
        print("Tempest does not list the local signer. Approving this verified local package only.")
        args.append("--allow-untrusted")
        result = cli(game, "install", *args, "--defer", check=False)
    require(result.get("Deferred"), result.get("Message") or "Preflight failed")
    return args


def switch(game, files, storage, restore=False):
    live = game == GAME
    if live:
        check_idle()
    else:
        require(game.is_relative_to(ROOT/"source/out/tests"), "Unexpected rehearsal path")
    require(digest(ORIG.read_bytes()) == ORIGINAL_HASH, "The original archive has changed")
    original = CACHE if CACHE.exists() and digest(CACHE.read_bytes()) == ORIGINAL_HASH else ORIG
    subprocess.run(["tempest", "mod", "verify", original, "--game-path", game], check=True)
    old, new, archive, next_archive = ((TARGET, SOURCE, LOCAL, original) if restore
                                       else (SOURCE, TARGET, original, LOCAL))
    before = mods(game)
    require(new not in before and old in before, "The expected mod selection changed")
    require(before.get("fps-unlocker",{}).get("Enabled"), "FPS Unlocker must be active for this profile")
    verify_install(game, old, archive)
    if not restore:
        verify(LOCAL, ROOT/"source/out/build/proton/bin/WolperPerformance.dll")
    initial = {name: path.read_bytes() for name, path in files.items()}
    snapshot = storage/"original"
    if restore:
        desired = {name: (snapshot/name).read_bytes() for name in files}
        require({k: digest(v) for k,v in desired.items()} == json.loads((snapshot/"hashes.json").read_text()), "Backup changed")
        destination = Path(tempfile.mkdtemp(prefix="before-restore-", dir=storage))
    else:
        require(digest(initial["tempest-launcher-lowlatency"]) == "b6c89c5954d3bbec8ec0b437ee9298c3988b9c21d784389996d9cf854d982018", "Launcher changed")
        desired = tune.build(initial["performance.json"], initial["fps-unlocker.toml"])
        require(all(v == (ROOT/"out/settings"/k).read_bytes() for k,v in desired.items()), "Review changed settings first")
        if snapshot.exists():
            require(all((snapshot/k).read_bytes() == v for k,v in initial.items()), "Another backup exists")
        else:
            snapshot.mkdir()
        destination = snapshot
    for name, path in files.items():
        shutil.copy2(path, destination/name)
    shutil.copy2(game/".tempest/mods/mods.json", destination/"mods.json")
    (destination/"hashes.json").write_text(json.dumps({k: digest(v) for k,v in initial.items()}, indent=2)+"\n")
    print("Saved rollback files in", destination)
    if live:
        check_idle()
    try:
        cli(game, "disable", before[old]["Name"])
        args = install_options(game, next_archive)
        cli(game, "install", *args)
        verify_install(game, new, next_archive)
        if live:
            check_idle()
        for name, path in files.items():
            require(path.read_bytes() == initial[name], f"Concurrent edit to {path}")
            write_file(path, desired[name])
            require(path.read_bytes() == desired[name], f"Could not apply {name}")
        require(other(before) == other(mods(game)), "An unrelated mod changed")
        cli(game, "remove", before[old]["Name"])
        final = mods(game)
        require(old not in final and final[new]["Enabled"] and other(final)==other(before), "Mod selection mismatch")
        verify_install(game, new, next_archive)
        print(f"Switched to {new}, checked all three settings files and {len(other(before))} unrelated mod records")
    except BaseException:
        for name, path in files.items():
            if path.read_bytes() == desired[name]:
                write_file(path, initial[name])
        current = mods(game)
        if new in current and current[new]["OriginalPath"] == str(next_archive):
            cli(game, "remove", current[new]["Name"])
        if old not in current:
            cli(game, "install", *install_options(game, archive))
        elif not current[old]["Enabled"]:
            cli(game, "enable", before[old]["Name"])
        verify_install(game, old, archive)
        raise


def upgrade(game):
    live = game == GAME
    if live:
        check_idle()
    else:
        require(game.is_relative_to(ROOT/"source/out/tests"), "Unexpected rehearsal path")
    verify(LOCAL, ROOT/"source/out/build/proton/bin/WolperPerformance.dll")
    require(digest(LOCAL.read_bytes()) == Path(str(LOCAL)+".sha256").read_text().split()[0], "Archive changed")
    before = mods(game)
    require(TARGET in before and SOURCE not in before, "Expected wolper-performance-proton to be installed")
    old_entry = before[TARGET]
    prev_archive = Path(old_entry["OriginalPath"])
    require(prev_archive.is_file(), f"Previous archive missing for rollback: {prev_archive}")
    if live:
        check_idle()
    try:
        if old_entry["Enabled"]:
            cli(game, "disable", old_entry["Name"])
        cli(game, "remove", old_entry["Name"])
        args = install_options(game, LOCAL)
        cli(game, "install", *args)
        verify_install(game, TARGET, LOCAL)
        final = mods(game)
        require(SOURCE not in final and final[TARGET]["Enabled"] and other(final) == other(before), "Mod selection mismatch")
        print(f"Upgraded {TARGET} {old_entry['Version']} -> {final[TARGET]['Version']} and checked {len(other(before))} unrelated mod records")
    except BaseException:
        current = mods(game)
        if TARGET in current and current[TARGET]["OriginalPath"] == str(LOCAL):
            cli(game, "remove", current[TARGET]["Name"])
        if TARGET not in mods(game):
            try:
                cli(game, "install", *install_options(game, prev_archive))
            except BaseException:
                verify(prev_archive)
                cli(game, "install", prev_archive, "--allow-untrusted")
        if old_entry["Enabled"] and not mods(game)[TARGET]["Enabled"]:
            cli(game, "enable", old_entry["Name"])
        raise


def rehearse():
    with tempfile.TemporaryDirectory(dir=ROOT/"source/out/tests", prefix="switch-") as directory:
        folder = Path(directory)
        game = folder/"game"
        for name in ("Binaries/Win64", "Engine", "ChaosGame/Config"):
            (game/name).mkdir(parents=True)
        available = mods(GAME)
        for mod in ("tempest-scripting", "settings-lib", "fps-unlocker", "wolper-loadouts", "wolper-scoreboard"):
            cli(game, "install", available[mod]["OriginalPath"])
        cli(game, "install", CACHE)
        files = {name: folder/name for name in CONFIG}
        for name, path in files.items():
            shutil.copy2(CONFIG[name], path)
        saved = {k: v.read_bytes() for k, v in files.items()}
        switch(game, files, folder)
        switch(game, files, folder, True)
        require(saved == {k: v.read_bytes() for k, v in files.items()}, "Rehearsal settings mismatch")
        print("Rehearsal passed. The original signed package and settings were restored byte for byte.")


if __name__ == "__main__":
    os.umask(0o077)
    if sys.argv[1:] == ["rehearse"]:
        rehearse()
    elif sys.argv[1:] in (["install"], ["restore"]):
        switch(GAME, CONFIG, ROOT/"snapshots", sys.argv[1] == "restore")
    elif sys.argv[1:] == ["upgrade"]:
        upgrade(GAME)
    elif sys.argv[1:] == ["verify"]:
        verify(LOCAL, ROOT/"source/out/build/proton/bin/WolperPerformance.dll")
        verify_install(GAME, TARGET, LOCAL)
        require(SOURCE not in mods(GAME), "Two Performance mods installed")
    else:
        raise SystemExit("Use rehearse, install, upgrade, verify or restore.")
