"""Load the packaged inspector in an ephemeral GTK WebKit view on a private Broadway display."""
import json
import sys
from pathlib import Path
import gi

gi.require_version("Gtk","3.0")
gi.require_version("WebKit2","4.1")
from gi.repository import GLib, Gtk, WebKit2

url, shim, port = sys.argv[1:]
config = {"streamDeck":{"port":int(port),"info":{},"device":"fixture"}}
source = "window.__TAURILANZI__=" + json.dumps(config) + ";\n" + Path(shim).read_text()
source += """
window.addEventListener("load", () => {
  const img = document.getElementById("image")
  img.addEventListener("load", () => {
    if (img.naturalWidth !== 196) return
    const control = document.getElementById("iconSizeSlider")
    if (control.value === "37") {
      window.dispatchEvent(new PageTransitionEvent("pagehide"))
      setTimeout(() => { document.title = "WebKit OK" }, 200)
      return
    }
    document.querySelector("#icons .chip").click()
    if (document.querySelector("#icons .picker").hidden) return
    control.value = "37"
    control.dispatchEvent(new Event("input"))
  })
})
"""
view = WebKit2.WebView.new_with_context(WebKit2.WebContext.new_ephemeral())
view.get_user_content_manager().add_script(WebKit2.UserScript.new(
    source,WebKit2.UserContentInjectedFrames.TOP_FRAME,WebKit2.UserScriptInjectionTime.START,None,None))
window = Gtk.Window()
window.add(view)
window.show_all()
view.connect("notify::title",lambda web,*args: Gtk.main_quit() if web.get_title()=="WebKit OK" else None)
view.load_uri(url)
GLib.timeout_add_seconds(10,Gtk.main_quit)
Gtk.main()
assert view.get_title()=="WebKit OK", view.get_title()
print("PASS WebKitGTK preview, palette, live slider",flush=True)
