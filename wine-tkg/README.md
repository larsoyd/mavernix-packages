# Wine for Mavernix

Patches that make Windows programs fit the `larsoyd` branch of [Mavernix](https://github.com/larsoyd/mavernix). They are for [wine-tkg](https://github.com/Frogging-Family/wine-tkg-git), which builds Wine with your own patches, so this folder has no `PKGBUILD`.

| Patch | What it does |
|---|---|
| `0006` | Only a helper header from Alexander Wilms' Wine merge request 10060, which `0016` needs. The file dialogs of that patch are not here |
| `0011` | Title bars drawn by the desktop, on Wine's Wayland driver. By Etaash Mathamsetty, with fixes for compositors that offer version 1 of the protocol |
| `0016`, `0018` | Colours and interface font follow the desktop |
| `0017` | A program's menu can go to the desktop's menu bar |
| `0019` | Text has the weight it has in GTK and Qt programs |
| `0020` | Loads `AppInit_DLLs`, which Mavernix uses to move menus before a window first shows |
| `0021`, `0022` | A tiled window leaves no old scroll bars behind while it is resized, and keeps up with the drag |
| `0023` | A window dragged off a tile, or taken out of full screen or maximized, gets its earlier size back |
| `0024` | A window keeps its size on the desktop when it moves to a screen with another scale |

`wine-version` names the Wine these were last built and used with. On another version a patch may not apply.

## Build

```sh
git clone https://github.com/Frogging-Family/wine-tkg-git.git
cp *.mypatch wine-tkg-git/wine-tkg-git/wine-tkg-userpatches/
cd wine-tkg-git/wine-tkg-git
makepkg -si
```

wine-tkg asks before it applies each patch. Keep the numeric order. A Wine build takes from half an hour to a few hours.

Programs use these on Wine's Wayland driver. Turn it on for a prefix:

```sh
wine reg add 'HKCU\Software\Wine\Drivers' /v Graphics /d wayland
```

## Settings

- `WAYLANDDRV_SSD=0` gives a program Wine's own title bar.
- `WINE_THEME_SYNC=0` leaves Wine's colours and font alone. For a whole prefix, set `ThemeSync` to `never` under `HKCU\Software\Wine\Desktop`.
