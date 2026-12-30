"""Keeps the Nyxelia packages up to date from GitHub (they are not in the AUR)."""

import os
import re
import shutil
import subprocess
from pathlib import Path

from caelestia.utils.io import info, log, warn
from caelestia.utils.paths import cache_dir

REPO_URL = "https://github.com/toi2/{}.git"
CLI_PKG = "nyxelia-cli"
SHELL_PKG = "nyxelia-shell"
# Changes to these don't affect the built package
DOC_PATHS = (":!*.md", ":!.github", ":!.gitignore")
_VERSION = re.compile(r"\.r(\d+)\.([0-9a-f]{7,})-")


def _git(repo: Path, *args: str) -> str:
    return subprocess.check_output(["git", "-C", str(repo), *args], text=True, stderr=subprocess.DEVNULL).strip()


def _sync_repo(package: str) -> Path:
    """Clone or update our copy of the package's repo."""

    repo = cache_dir / "nyxelia" / package
    if (repo / ".git").is_dir():
        subprocess.run(["git", "-C", str(repo), "fetch", "-q", "--tags", "origin", "main"], check=True)
        subprocess.run(["git", "-C", str(repo), "reset", "-q", "--hard", "FETCH_HEAD"], check=True)
    else:
        repo.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run(["git", "clone", "-q", "--branch", "main", REPO_URL.format(package), str(repo)], check=True)
    return repo


def _needs_update(repo: Path, installed: str) -> bool:
    match = _VERSION.search(installed)
    if match is None:
        return True

    count, rev = int(match[1]), match[2]
    if int(_git(repo, "rev-list", "--count", "HEAD")) <= count:
        return False  # Same version, or a newer local build

    try:
        return bool(_git(repo, "diff", "--name-only", rev, "HEAD", "--", ".", *DOC_PATHS))
    except subprocess.CalledProcessError:
        return True  # Installed from a commit that isn't in the repo


def _installed_version(package: str) -> str | None:
    result = subprocess.run(["pacman", "-Q", package], capture_output=True, text=True)
    name, _, version = result.stdout.strip().partition(" ")
    return version if result.returncode == 0 and name == package else None


def update_packages(noconfirm: bool = False) -> bool:
    """Update the installed Nyxelia packages, returning whether everything went well."""

    print()
    log("Updating Nyxelia...")
    if shutil.which("pacman") is None or shutil.which("makepkg") is None:
        info("Skipping Nyxelia packages (not on Arch)")
        return True

    ok = True
    shell_updated = False
    for package in (CLI_PKG, SHELL_PKG):
        installed = _installed_version(package)
        if installed is None:
            info(f"{package} is not installed as a package, skipping")
            continue

        try:
            repo = _sync_repo(package)
            if not _needs_update(repo, installed):
                info(f"{package} is up to date ({installed})")
                continue

            info(f"Building {package}, this can take a few minutes...")
            directory = repo / "packaging"
            for old in directory.glob("*.pkg.tar*"):
                old.unlink()
            subprocess.run(
                ["makepkg", "-fsi", *(["--noconfirm"] if noconfirm else [])],
                cwd=directory,
                env={**os.environ, "PACMAN_AUTH": "sudo"},  # Stop makepkg from resetting sudo
                check=True,
            )
            shell_updated = shell_updated or package == SHELL_PKG
        except (subprocess.CalledProcessError, OSError) as e:
            warn(f"failed to update {package}, keeping {installed}: {e}")
            ok = False

    if shell_updated:
        info("Restarting the shell...")
        subprocess.run(["caelestia", "shell", "-r", "-d"], check=False, stdout=subprocess.DEVNULL)
    return ok
