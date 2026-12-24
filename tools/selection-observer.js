function observeSelection(call, root) {
  function report(status, error) {
    try {
      var code = root.__spotlessSelectionCode;
      if (!(Number.isInteger(code) && code >= 0 && code <= 2000)) {
        code = error && Number.isInteger(error.code) ? error.code :
          Number.isInteger(error) ? error : null;
      }
      var suffix = Number.isInteger(code) && code >= 0 && code <= 2000 ? " (" + code + ")" : "";
      var doc = root.document, id = "spotless-selection-diagnostic";
      var box = doc.getElementById(id);
      if (!box) {
        box = doc.createElement("div");
        box.id = id;
        box.style.cssText = "position:fixed;top:3%;left:3%;z-index:2147483647;background:#151515;color:white;padding:8px;font-size:16px;pointer-events:none";
        doc.body.appendChild(box);
      }
      box.textContent = "Spotless selection: " + status + suffix;
      root.clearTimeout(root.__spotlessSelectionTimer);
      root.__spotlessSelectionTimer = root.setTimeout(function () {
        if (box.parentNode) box.parentNode.removeChild(box);
      }, 10000);
    } catch (ignored) {}
  }
  root.__spotlessSelectionCode = null;
  var result;
  try { result = call(); }
  catch (error) { report("request threw", error); throw error; }
  try {
    if (result && typeof result.then === "function") {
      result.then(function () { report("request accepted"); },
                  function (error) { report("request rejected", error); });
    } else report("request returned");
  } catch (ignored) {}
  return result;
}
