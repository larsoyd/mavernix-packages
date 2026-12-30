# mavernix-packages

Arch Linux packages with the patches that the [`larsoyd` branch of Mavernix](https://github.com/larsoyd/mavernix) uses.

Mavernix itself builds and runs on Arch's own packages. Some features of that branch need a change in the compositor, in a toolkit or in a program, and those changes are here. Pick the ones you want.

## How it works

Each folder is a complete package: a `PKGBUILD`, the patches, and the checks it runs on itself. They are Arch's own packages with a block added at the end of the `PKGBUILD`, from the line that starts with `pkgrel+=`. Everything above it is Arch's. `wine-tkg` is the exception: it holds patches for a Wine you build with wine-tkg, and a page of its own.

The folders are copied here from the packages I run, after each one is built and installed. A change made only in this repository is overwritten by the next copy.

## Which ones you need

| Package | What it adds | Without it |
|---|---|---|
| `wlroots0.20` and `wayfire` | Frame pacing for games (fifo), sharp windows on scaled displays, menus of KDE programs from their first frame, and fixes for crashes and drags | The desktop runs, but the compositor can crash on a display scaled below 1 |
| `kvantum` | Mavericks' controls, tool bar buttons and text smoothing in Qt programs | Qt programs get the theme in a plainer form |
| `qqc2-desktop-style` | Menus, menu bars and tooltips of KDE programs built on Qt Quick follow the theme | Those are painted like Breeze |
| `libadwaita` | Libadwaita programs keep their layout under the desktop theme | Their cards and lists lose it |
| `xdg-utils` | Links and files open as a service of their own | A program such as Steam waits until the browser it opened is closed |
| `kwi` | Tabs that join the title bar, and keys that send a text of their own | Kwi keeps its own tab bar |
| `wine-tkg` | Windows programs get the desktop's title bars, menu bar, colours, font and text weight | They look and behave like stock Wine |
| `reaper` | REAPER runs on Wayland itself, with its menus in the menu bar | It runs through X11 |
| `gimp` | The start-up window draws its text cleanly inside the theme's frame | Old letters stay behind the new ones |
| `qt6-base` | Sharp Qt windows on a display scaled below 1, and side bar selections that follow the theme | Qt programs look softer at such a scale |

A good start is `wlroots0.20`, `wayfire` and `kvantum`. Leave `qt6-base` and `wine-tkg` for last. They take about an hour or more to build.

## Requirements

- Arch Linux, or a distribution on Arch's current packages, on x86_64
- `base-devel` and `git`
- For the checks of `kvantum`: `noto-fonts`
- For the checks of `libadwaita`: `xorg-server-xvfb`, `python-gobject`, `python-pillow`, Arch's own `libadwaita` and the `en_US.UTF-8` locale. If `locale -a` does not list that one, uncomment it in `/etc/locale.gen` and run `sudo locale-gen`

```sh
sudo pacman -S --needed base-devel git noto-fonts xorg-server-xvfb python-gobject python-pillow libadwaita
git clone https://github.com/larsoyd/mavernix-packages.git
cd mavernix-packages
```

## Build and install

Go into a folder, import the keys its sources are signed with, and build it:

```sh
cd kvantum
gpg --import keys/pgp/*.asc
makepkg -si
```

Folders without `keys` need no import. `makepkg` installs what it needs to build, and pacman asks before it replaces Arch's package.

### The compositor

Build `wlroots0.20` first. This `wayfire` needs this `wlroots0.20` and refuses Arch's.

```sh
(cd wlroots0.20 && gpg --import keys/pgp/*.asc && makepkg -si)
(cd wayfire && makepkg -si)
```

Then build Mavernix again, because its compositor plugins only load into the Wayfire they were built against. Log out and in to start the new compositor.

### Mavernix

The branch has a package of its own in [`packaging/arch-larsoyd`](https://github.com/larsoyd/mavernix/tree/larsoyd/packaging/arch-larsoyd):

```sh
git clone https://github.com/larsoyd/mavernix.git
cd mavernix/packaging/arch-larsoyd
makepkg -si
```

## Keeping them

An Arch update replaces a patched package as soon as Arch's version is higher. To hold the ones you installed, name them in `/etc/pacman.conf`:

```ini
IgnorePkg = wlroots0.20 wayfire kvantum
```

Do not hold `qt6-base` and `qqc2-desktop-style`. They belong to sets that move to a new version together, and an old one may not load beside new ones. Build them again after such an update instead.

A held package falls behind when a library it uses moves on, so update both together:

1. Run `git pull` here.
2. Build and install the packages that changed.
3. Update the system.

If pacman refuses an update because of a held package and there is nothing newer here yet, take Arch's own package for now. For the compositor that is `sudo pacman -S wlroots0.20 wayfire`, and Mavernix has to be built again after it.

## Going back

Installing a package by name brings Arch's own back:

```sh
sudo pacman -S kvantum
```

Your settings stay.

## Checks

Most packages check their patches while they build, and stop if one does not do what it should. A line such as `[smooth] result=PASS` in the output is one of those checks. If a check fails on your machine and you want the package anyway, `makepkg -si --nocheck` leaves the checks out.

## Limitations

- Only x86_64 on Arch is built and tested.
- There are no ready-made packages to download. Everything is built on your machine.
- A new Arch version can take some days to show up here.
- `qt6-base` is a heavy build that needs time and memory.

## Licence

Arch's packaging comes with its licence in `LICENSE` and `LICENSES`. A patch is under the licence of the program it changes, which the `PKGBUILD` names.
