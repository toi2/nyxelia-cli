# Nyxelia CLI

The command line tool for [Nyxelia Shell](https://github.com/toi2/nyxelia-shell).

This is a fork of [MiDNight CLI](https://github.com/dim-ghub/midnight-cli) by DiM, itself a fork of
[Caelestia CLI](https://github.com/caelestia-dots/cli). It can be run as `nyxelia` or `caelestia`; both do the same.

<details><summary id="dependencies">Dependencies</summary>

- [`caelestia-lib`](https://github.com/caelestia-dots/lib) - colour schemes, wallpapers, screenshots and theming
- [`ftxui`](https://github.com/ArthurSonzogni/FTXUI) - the dotfiles installer (the Arch package builds it in)
- [`qt6-base`](https://doc.qt.io/qt-6/) and `qt6-wayland`
- [`gpu-screen-recorder`](https://git.dec05eba.com/gpu-screen-recorder/about) - screen recording
- [`wl-clipboard`](https://github.com/bugaevc/wl-clipboard) - copying to clipboard
- [`cliphist`](https://github.com/sentriz/cliphist) - clipboard history
- [`fuzzel`](https://codeberg.org/dnkl/fuzzel) - clipboard and emoji picker while the shell isn't running
- `curl` - searching with a region of the screen
- [`dart-sass`](https://github.com/sass/dart-sass) - Discord theming (optional)

</details>

## Installation

### Arch Linux

```sh
paru -S --needed caelestia-lib # from the AUR
git clone https://github.com/toi2/nyxelia-cli.git
cd nyxelia-cli/packaging && makepkg -si
```

If you are updating from version 1, run the first command before `nyxelia update`.

### Nix

The Nix files are inherited from upstream and have not been tested with Nyxelia.

### Additional steps

#### Auto folder colour theming

For automatic Papirus folder icon colour syncing, you must have [`papirus-folders`](https://github.com/PapirusDevelopmentTeam/papirus-folders)
installed, and `papirus-folders` must to be able to run with `sudo` without a password prompt.

You can allow this by creating a sudoers file:

```sh
echo "$USER ALL=(ALL) NOPASSWD: $(which papirus-folders)" | sudo tee /etc/sudoers.d/papirus-folders
sudo chmod 440 /etc/sudoers.d/papirus-folders
```

#### Chromium-based browser theming

For live Chromium-based browser theming, the CLI must be allowed to create certain directories in `/etc`
and write to them via `sudo` without a password prompt.

You can allow this by creating a sudoers file:

```fish
# Fish shell
for dir in /etc/chromium/policies/managed /etc/brave/policies/managed /etc/opt/chrome/policies/managed
    echo "$USER ALL=(ALL) NOPASSWD: $(which mkdir) -p $dir" | sudo tee -a /etc/sudoers.d/caelestia-chromium
    echo "$USER ALL=(ALL) NOPASSWD: $(which tee) $dir/caelestia.json" | sudo tee -a /etc/sudoers.d/caelestia-chromium
end
sudo chmod 440 /etc/sudoers.d/caelestia-chromium
```

```sh
# Bash/other shells
for dir in /etc/chromium/policies/managed /etc/brave/policies/managed /etc/opt/chrome/policies/managed; do
    echo "$USER ALL=(ALL) NOPASSWD: $(which mkdir) -p $dir" | sudo tee -a /etc/sudoers.d/caelestia-chromium
    echo "$USER ALL=(ALL) NOPASSWD: $(which tee) $dir/caelestia.json" | sudo tee -a /etc/sudoers.d/caelestia-chromium
done
sudo chmod 440 /etc/sudoers.d/caelestia-chromium
```

## Usage

All subcommands/options can be explored via the help flag.

```
$ nyxelia -h
usage: nyxelia [-h] [-v] [-j] COMMAND ...

The command line tool for Nyxelia Shell

commands:
  shell       manage the shell
  toggle      toggle a special workspace
  app         launch a default app
  scheme      manage the colour scheme
  screenshot  take a screenshot
  search      search the web with a region of the screen
  record      manage screen recording
  clipboard   clipboard history
  emoji       emoji/glyph utilities
  wallpaper   manage the wallpaper
  install     install the Caelestia dotfiles
  update      update the system, Nyxelia and the Caelestia dotfiles
  edit        change the components of the Caelestia dotfiles

options:
  -h, --help     show this help message and exit
  -v, --version  print the current version
  -j, --json     print machine-readable output
```

The syntax of version 1 (`caelestia shell -d`, `caelestia record -r`, ...) still works, so old keybinds don't break.

`search` uploads the selected region to [uguu.se](https://uguu.se), a temporary file host, for Google Lens to read.

### User templates

Custom user templates can be defined in `~/.config/caelestia/templates/`.

#### Template syntax

`{{ <color>.<format> }}`

- `<color>` is a theme color role derived from the Material You color system (e.g. `primary`, `secondary`, `background`)
- `<format>` is the output format: `hex`, `rgb`, `hsl`, or a single channel (`red`, `green`, `blue`, `hue`, `saturation`, `lightness`)

#### Examples

- `{{ primary.hex }}` outputs `3f4ba2`
- `{{ primary.rgb }}` outputs `rgb(193, 132, 207)`
- `{{ primary.red }}` outputs `193`
- `{{ primary.hsl }}` outputs `hsl(268,41%,66%)`
- `{{ primary.hue }}` outputs `268`

Output files are written to `~/.local/state/caelestia/theme/`. You can symlink them to your desired locations.

## Configuring

The options are in `~/.config/caelestia/config.json`. If it doesn't exist yet, it is created from the old `cli.json`,
`shell.json` and `hypr-vars.lua`.

<details><summary>Example configuration</summary>

```json
{
    "apps": {
        "terminal": ["foot"],
        "browser": ["firefox"],
        "editor": ["codium"],
        "fileExplorer": ["thunar"],
        "audioSettings": ["pwvucontrol"]
    },
    "paths": {
        "wallpapersDir": "~/Pictures/Wallpapers",
        "screenshotsDir": "~/Pictures/Screenshots",
        "recordingsDir": "~/Videos/Recordings"
    },
    "record": {
        "refreshRate": 60,
        "extraArgs": []
    },
    "scheme": {
        "smart": { "mode": true, "flavour": true }
    },
    "theme": {
        "targets": { "discord": false },
        "iconThemeLight": "Papirus-Light",
        "iconThemeDark": "Papirus-Dark",
        "postHook": "echo $SCHEME_NAME $SCHEME_FLAVOUR $SCHEME_MODE $SCHEME_COLOURS"
    }
}
```

</details>

- `record.refreshRate` sets the recording frame rate. Without it, the monitor's refresh rate is used. It can be
  overridden with `nyxelia record start --fps <rate>`.
- The apps of the special workspaces (`nyxelia toggle`) are still configured under `toggles` in `cli.json`.
