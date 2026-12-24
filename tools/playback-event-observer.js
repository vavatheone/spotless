function observePlaybackEvent(event, kind, root) {
  try {
    var data = event && event.data, error = data && data.error;
    var code = typeof error === "number" ? error : error && error.code;
    var label = Number.isInteger(code) && code >= 0 && code <= 2000 ? String(code) : "unknown";
    var component = data && data.component;
    if (component !== "harmony" && component !== "standalonePlayer") component = "other";
    var doc = root.document, id = "spotless-playback-event", box = doc.getElementById(id);
    if (!box) {
      box = doc.createElement("div"); box.id = id;
      box.style.cssText = "position:fixed;top:8%;left:3%;z-index:2147483647;background:#151515;color:white;padding:8px;font-size:16px;pointer-events:none";
      doc.body.appendChild(box);
    }
    box.textContent = "Spotless " + kind + " error: " + label + " (" + component + ")";
    root.clearTimeout(root.__spotlessPlaybackEventTimer);
    root.__spotlessPlaybackEventTimer = root.setTimeout(function () {
      if (box.parentNode) box.parentNode.removeChild(box);
    }, 15000);
  } catch (ignored) {}
}
