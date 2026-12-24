"""A minimal print portal on run.py's private bus. Receives the real GTK PDF by file descriptor."""

import os
from pathlib import Path
import shutil
import subprocess
import sys

import gi

gi.require_version("Gtk", "4.0")
from gi.repository import Gio, GLib, Gtk

BUS_NAME = "org.freedesktop.portal.Desktop"
PATH = "/org/freedesktop/portal/desktop"
XML = """
<node>
 <interface name="org.freedesktop.portal.Print">
  <method name="PreparePrint">
   <arg type="s" direction="in"/><arg type="s" direction="in"/>
   <arg type="a{sv}" direction="in"/><arg type="a{sv}" direction="in"/>
   <arg type="a{sv}" direction="in"/><arg type="o" direction="out"/>
  </method>
  <method name="Print">
   <arg type="s" direction="in"/><arg type="s" direction="in"/>
   <arg type="h" direction="in"/><arg type="a{sv}" direction="in"/>
   <arg type="o" direction="out"/>
  </method>
 </interface>
</node>
"""
calls = []
client = None
loop = GLib.MainLoop()


def invoke(bus, sender, path, interface, method, parameters, invocation):
    values = parameters.unpack()
    calls.append(method)
    if method == "PreparePrint":
        assert calls == ["PreparePrint"]
        token = values[-1]["handle_token"]
        handle = f"{PATH}/request/{sender[1:].replace('.', '_')}/{token}"
        invocation.return_value(GLib.Variant("(o)", (handle,)))
        if scenario in ("portal-wait", "portal-late"):
            Path("waiting").touch()
            if scenario == "portal-wait":
                return
        settings = Gtk.PrintSettings.new()
        page = Gtk.PageRange()
        page.start = page.end = 1
        settings.set_print_pages(Gtk.PrintPages.RANGES)
        settings.set_page_ranges([page])
        settings.set_n_copies(2)
        settings.set(Gtk.PRINT_SETTINGS_OUTPUT_URI, Path("destination.pdf").resolve().as_uri())
        details = {"settings": settings.to_gvariant(),
                   "page-setup": Gtk.PageSetup.new().to_gvariant(),
                   "token": GLib.Variant("u", 123)}
        response = 1 if scenario == "portal-cancel" else 0
        def reply():
            if scenario == "portal-late" and not Path("retired").exists():
                return True
            bus.emit_signal(sender, handle, "org.freedesktop.portal.Request", "Response",
                            GLib.Variant("(ua{sv})", (response, details)))
            if scenario == "portal-late":
                Path("late-response").touch()
            return False

        GLib.timeout_add(10, reply)
    else:
        assert calls == ["PreparePrint", "Print"] and values[-1]["token"] == 123
        if scenario == "portal-fail":
            invocation.return_dbus_error("org.freedesktop.portal.Error.Failed", "fixture refusal")
            return
        fd = invocation.get_message().get_unix_fd_list().get(values[2])
        with os.fdopen(fd, "rb") as source, open("captured.pdf", "xb") as target:
            shutil.copyfileobj(source, target)
        invocation.return_value(GLib.Variant("(o)", (PATH + "/request/output",)))


def own(bus, name):
    global client
    interface = Gio.DBusNodeInfo.new_for_xml(XML).interfaces[0]
    bus.register_object(PATH, interface, invoke, None, None)
    client = subprocess.Popen([tool, scenario])


def poll():
    if client is not None and client.poll() is not None:
        loop.quit()
        return False
    return True


if __name__ == "__main__":
    tool, scenario = sys.argv[1:]
    if os.getenv("CUPS_SERVER") != "127.0.0.1:9" or not Path("bus.conf").is_file():
        raise SystemExit("Only run inside the private bus fixture")
    owner = Gio.bus_own_name(Gio.BusType.SESSION, BUS_NAME, Gio.BusNameOwnerFlags.NONE,
                             None, own, None)
    GLib.timeout_add(50, poll)
    GLib.timeout_add_seconds(20, loop.quit)
    loop.run()
    if client is not None and client.poll() is None:
        client.kill()
        client.wait()
    Gio.bus_unown_name(owner)
    assert client is not None and client.returncode == 0
    if scenario == "portal-late":
        assert Path("late-response").is_file()
    cancelled = scenario in ("portal-cancel", "portal-wait", "portal-late")
    assert calls == (["PreparePrint"] if cancelled else ["PreparePrint", "Print"])
