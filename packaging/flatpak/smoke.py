# SPDX-License-Identifier: GPL-3.0-only
"""Run only on a fresh GitHub-hosted runner. No access to any user's library."""
from pathlib import Path
import hashlib
import json
import os
import subprocess

from PIL import Image, ImageDraw


def run(*args):
    return subprocess.check_output(args, text=True, timeout=90).strip()


if os.environ.get("GITHUB_ACTIONS") != "true" or os.environ.get("NKPHOTOS_CI_RUNNER") != "github-hosted":
    raise SystemExit("Requires a disposable hosted Actions VM")
app = "org.nextks.photos"
dist = Path("dist")
plan = json.loads((dist / f"{app}.flatpak-release.json").read_bytes())
arch = os.uname().machine
assert plan["appId"] == app and plan["revision"] == run("git", "rev-parse", "HEAD")
assert list(plan["bundles"]) == [arch]
bundle = plan["bundles"][arch]
asset = dist / bundle["asset"]
assert hashlib.sha256(asset.read_bytes()).hexdigest() == bundle["sha256"]
profile = Path.home() / ".var/app" / app
assert not profile.exists() and app not in run("flatpak", "list", "--user", "--columns=application").splitlines()
data = profile / "data"
images = data / "fixture"
images.mkdir(parents=True)
for i in range(9):
    im = Image.new("RGB", (400, 300), (30 + 20 * i, 160, 225 - 20 * i))
    ImageDraw.Draw(im).ellipse((25 + 10 * i, 42, 295, 270), fill=(230, 170, 85))
    im.save(images / f"photo {i}.png")


def originals():
    return {p.name: hashlib.sha256(p.read_bytes()).hexdigest() for p in images.iterdir()}


before = originals()
for theme, view in [("light", "gallery"), ("dark", "viewer")]:
    run("flatpak", "install", "--user", "--assumeyes", "--no-deps", "--noninteractive", "--bundle", str(asset))
    assert run("flatpak", "info", "--user", "--show-commit", app) == bundle["commit"]
    location = Path(run("flatpak", "info", "--user", "--show-location", app)) / "files"
    assert (location / "share/applications" / (app + ".desktop")).is_file()
    assert (location / "share/licenses/kos-surface-shape/LICENSE").is_file()
    assert (location / "lib/qt6/qml/Kos/SurfaceShape/libkos_surface_shape.so").is_file()
    elf = (location / "bin/nkphotos").read_bytes()
    assert elf[:6] == b"\x7fELF\x02\x01" and int.from_bytes(elf[18:20], "little") == {"x86_64": 62, "aarch64": 183}[arch]
    assert b"libwayland-client.so" in elf
    args = ["flatpak", "run", "--user", "--unshare=network", "--env=QT_QPA_PLATFORM=xcb",
            "--env=QT_QUICK_BACKEND=software", "--env=QT_DEBUG_PLUGINS=1", app,
            "--profile", "/var/data/profile", "--appearance", theme, "--language", "en",
            "--window-size", "1080x720", "--screenshot-view", view,
            "--screenshot", f"/var/data/{view}.png", "/var/data/fixture"]
    process = subprocess.run(args, text=True, capture_output=True, timeout=55)
    if process.returncode != 0:
        print(process.stderr[-3500:])
        process.check_returncode()
    plugin = [line for line in process.stderr.splitlines() if "libkos_surface_shape.so" in line]
    print(theme, view, plugin)
    assert any("loaded library" in line.lower() for line in plugin)
    screenshot = data / f"{view}.png"
    with Image.open(screenshot) as window:
        assert window.size == (1080, 720)
        assert len(set(window.convert("RGB").resize((100, 80)).getdata())) > 30
    (dist / screenshot.name).write_bytes(screenshot.read_bytes())
    run("flatpak", "uninstall", "--user", "--assumeyes", "--noninteractive", app)
    assert app not in run("flatpak", "list", "--user", "--columns=application").splitlines()
    assert originals() == before and screenshot.is_file() and (data / "profile").is_dir()
    print("Verified", arch, view, bundle["commit"])
