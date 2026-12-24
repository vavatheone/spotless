"""Build a separate frontend variant from the verified session-only baseline."""
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
BASE = ROOT / "build/016/frontend/standalone/spotifytv.standalone.js"
EXPECTED = "b90b324b49c57b291e620e4832e205816c109c5cd72ae7e703aed596ac1c7a71"


def anchors_and_boot():
    anchors = [
        ("var wc=(0,h.G_)({EVENTS:sc,CONNECTIVITY:lc,available:!1,connected:!0,init:function(e,n,t){",
         "var wc=(0,h.G_)({EVENTS:sc,CONNECTIVITY:lc,available:!1,connected:!0,init:function(e,n,t){"
         "window.__spotlessLocalVolumeSet=function(v){return wc.setVolume(v)};"),
        ("a.onPlayerStateChange=function(e){",
         "a.onPlayerStateChange=function(e){"
         "var sv=e&&e.playback_state;if(sv&&sv.active_device&&Number.isInteger(sv.volume)"
         "&&sv.volume>=0&&sv.volume<=65535){window.__spotlessLocalVolumeSnapshot={"
         "raw:sv.volume,version:((window.__spotlessLocalVolumeSnapshot||{}).version||0)+1};"
         "if(window.__spotlessAdMuteUpdate)window.__spotlessAdMuteUpdate.refresh()}"),
        ("function aH(e){",
         "function aH(e){"
         "(0,gr.useEffect)(function(){if(window.__spotlessAdMuteUpdate)"
         "window.__spotlessAdMuteUpdate(e.isAd,!!(e.activeDevice&&e.activeDevice.local));"
         "},[e.isAd,!!(e.activeDevice&&e.activeDevice.local)]);"
         "(0,gr.useEffect)(function(){return function(){if(window.__spotlessAdMuteUpdate)"
         "window.__spotlessAdMuteUpdate(false,false)}},[]);"),
    ]
    controller = (HERE / "controller.js").read_text(encoding="utf-8")
    boot = (";(function(){\n" + controller + "\n"
            "window.__spotlessAdMuteUpdate=createAdMuteController("
            "function(){return window.__spotlessLocalVolumeSnapshot},"
            "function(v){if(typeof window.__spotlessLocalVolumeSet!=='function')"
            "throw Error('Volume unavailable');return window.__spotlessLocalVolumeSet(v)});"
            "\n})();\n")
    return anchors, boot


if __name__ == "__main__":
    from payload import main
    main()
