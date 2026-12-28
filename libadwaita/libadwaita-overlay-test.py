#!/usr/bin/env python3
"""Verifies libadwaita keeps its base stylesheet and loads gtk-4.0/libadwaita.css when GTK_THEME is set."""
import os
import resource
import sys
import tempfile
from pathlib import Path

resource.setrlimit(resource.RLIMIT_CORE, (0, 0))

def main():
    with tempfile.TemporaryDirectory(prefix="adw-overlay-test-") as d:
        root = Path(d)
        tdir = root / "share" / "themes" / "OverlayTest" / "gtk-4.0"
        tdir.mkdir(parents=True)
        # gtk.css paints red; libadwaita.css paints green so we know which loaded on top
        (tdir / "gtk.css").write_text("window { background-color: #c80000; }\n")
        (tdir / "libadwaita.css").write_text("window.background { background-color: #00c800; }\n")
        os.environ["GTK_THEME"] = "OverlayTest"
        os.environ["XDG_DATA_DIRS"] = f"{root / 'share'}:/usr/share"
        os.environ["XDG_DATA_HOME"] = str(root / "data")
        os.environ["GSK_RENDERER"] = "cairo"
        os.environ["GTK_A11Y"] = "none"

        import gi
        gi.require_version("Gtk", "4.0")
        gi.require_version("Adw", "1")
        from gi.repository import Adw, Gdk, GLib, Gtk

        Adw.init()
        fails = 0

        def expect(name, ok, detail):
            nonlocal fails
            print(f"[libadwaita-overlay] case={name} {detail} result={'PASS' if ok else 'FAIL'}", flush=True)
            if not ok:
                fails += 1

        win = Adw.ApplicationWindow(default_width=400, default_height=240)
        page = Adw.PreferencesPage()
        grp = Adw.PreferencesGroup(title="Group")
        row = Adw.ActionRow(title="Row Title")
        grp.add(row)
        page.add(grp)
        win.set_content(page)
        win.present()

        ctx = GLib.MainContext.default()
        end = GLib.get_monotonic_time() + 400000
        while GLib.get_monotonic_time() < end:
            ctx.iteration(False)

        # 1. Libadwaita layout preserved: PreferencesPage clamp box has 12+ px side margin (0 when base skipped)
        ok_b, rect = row.compute_bounds(win)
        row_x = round(rect.get_x()) if ok_b else -1
        expect("base_layout_kept", row_x >= 10, f"row_x={row_x} want>=10")

        # 2. Overlay CSS applied on top of libadwaita: window background is green #00c800
        paintable = Gtk.WidgetPaintable.new(win)
        snap = Gtk.Snapshot.new()
        paintable.snapshot(snap, 400, 240)
        node = snap.to_node()
        renderer = win.get_renderer()
        tex = renderer.render_texture(node, None) if node and renderer else None
        if tex is not None:
            png_bytes = tex.save_to_png_bytes().get_data()
            from io import BytesIO
            from PIL import Image
            img = Image.open(BytesIO(png_bytes)).convert("RGB")
            px = img.getpixel((200, 230))
            is_green = px[0] < 30 and px[1] > 180 and px[2] < 30
            expect("overlay_css_applied", is_green, f"pixel={px} want=(0,200,0)")
            # 3. Application-priority CSS (600) must still beat the theme overlay (402)
            app_css = Gtk.CssProvider()
            app_css.load_from_string("window.background { background-color: #0000c8; }\n")
            Gtk.StyleContext.add_provider_for_display(
                win.get_display(), app_css, Gtk.STYLE_PROVIDER_PRIORITY_APPLICATION)
            end = GLib.get_monotonic_time() + 150000
            while GLib.get_monotonic_time() < end:
                ctx.iteration(False)
            snap2 = Gtk.Snapshot.new()
            paintable.snapshot(snap2, 400, 240)
            tex2 = renderer.render_texture(snap2.to_node(), None)
            img2 = Image.open(BytesIO(tex2.save_to_png_bytes().get_data())).convert("RGB")
            px2 = img2.getpixel((200, 230))
            is_blue = px2[0] < 30 and px2[1] < 30 and px2[2] > 180
            expect("app_css_still_wins", is_blue, f"pixel={px2} want=(0,0,200)")
        else:
            expect("overlay_css_applied", False, "no_texture")

        win.destroy()
        print(f"[libadwaita-overlay] result={'FAIL' if fails else 'PASS'} failures={fails}", flush=True)
        return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
