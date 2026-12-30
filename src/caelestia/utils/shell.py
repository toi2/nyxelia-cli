from pathlib import Path

from caelestia.utils.dots.packages import PackageInstaller

# AUR package names
CLI_PKG_NAMES = ("nyxelia-cli-git", "nyxelia-cli")
SHELL_PKG_NAMES = ("nyxelia-shell-git", "nyxelia-shell")


def detect_shell_management_source(installer: PackageInstaller) -> str | None:
    """Work out how the shell should be managed.

    Priority follows the advised "install CLI, then run `caelestia install`" flow:
    1. "shell"  - shell AUR package already installed directly.
    2. "cli"    - shell isn't installed yet, but the CLI was installed via AUR;
                  install the shell from the same source.
    3. "manual" - manual-install marker present.
    4. None     - nothing detected; fall back to pkgit.
    """
    if any(installer.is_installed(name) for name in SHELL_PKG_NAMES):
        return "shell"

    if any(installer.is_installed(name) for name in CLI_PKG_NAMES):
        return "cli"

    marker = Path.home() / ".local" / "state" / "caelestia" / "shell-managed"
    if marker.exists():
        return "manual"

    return None


def shell_package_matching_cli(installer: PackageInstaller) -> str:
    """The shell package that belongs to the installed CLI package."""
    return SHELL_PKG_NAMES[0]
