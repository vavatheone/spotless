
    var lastAd = (0,gr.useRef)(false);
    var latest = (0,gr.useRef)(e);
    var queuedBeforeAd = (0,gr.useRef)(null);
    var lastQueueTrace = (0,gr.useRef)(null);
    latest.current = e;
    var nextTracks = Array.isArray(e.spotlessNextTracks) ? e.spotlessNextTracks : [];
    var nextTypes = nextTracks.slice(0,8).map(function(track){return track && track.type || "unknown";});
    var currentKey = e.currentTrack && (e.currentTrack.uid || e.currentTrack.uri) || null;
    if(!e.isAd && currentKey) {
      var queueSignature = currentKey + "|" + nextTypes.join(",");
      if(lastQueueTrace.current !== queueSignature) {
        lastQueueTrace.current = queueSignature;
        if(window.__spotlessTrace) window.__spotlessTrace("pre-ad queue types: " + (nextTypes.length ? nextTypes.join(",") : "empty"));
      }
    }
    function adIdentity(track) {
      return track && (track.uid || track.uri) || "ad";
    }
    var adKey = e.isAd ? adIdentity(e.currentTrack) : null;
    function validSong(track) {
      return !!track && track.type === "track" && typeof track.uri === "string" &&
        /^spotify:track:[A-Za-z0-9]+$/.test(track.uri);
    }
    if(!e.isAd) {
      queuedBeforeAd.current = validSong(e.currentTrack) && validSong(e.spotlessNextTrack) ?
        {track:e.spotlessNextTrack, context:e.contextUri} : null;
    }
    (0,gr.useEffect)(function(){
      function report(message) {
        if(window.__spotlessStatus) window.__spotlessStatus(message);
        if(window.__spotlessTrace) window.__spotlessTrace(message);
      }
      if (!e.isAd) {
        if(lastAd.current !== false) report("ad state ended");
        lastAd.current = false;
        if(window.__spotlessClearStatus) window.__spotlessClearStatus();
        return;
      }
      if(lastAd.current === adKey) return;
      delete window.__spotlessAdError;
      lastAd.current = adKey;
      window.__spotlessAdReport = report;
      report("ad queue types: " + (nextTypes.length ? nextTypes.join(",") : "empty"));
      if(typeof latest.current.skipNext === "function") {
        report("ad detected; dispatching Next");
        try { latest.current.skipNext(); }
        catch(error) { report("Next dispatch threw"); }
      } else report("Next action unavailable");
      var fallback = setTimeout(function(){
        var current = latest.current, next = current.spotlessNextTrack, saved = queuedBeforeAd.current;
        var context = current.contextUri;
        if(!current.isAd) return;
        if(!validSong(next) && saved && (!context || !saved.context || context === saved.context)) {
          next = saved.track;
          context = saved.context;
        }
        if(!validSong(next) || typeof current.spotlessPlayContext !== "function") {
          report("ad remains; no queued song available" +
            (typeof window.__spotlessAdError === "number" ? " (bridge error " + window.__spotlessAdError + ")" : "")); return;
        }
        var trackUID = typeof next.uid === "string" && next.uid ? next.uid : null;
        var request = {
          contextUri: trackUID && context ? context : next.uri,
          sourceStart: "unknown"
        };
        if(trackUID) request.trackUID = trackUID;
        report("ad remains; requesting queued song" + (trackUID && context ? " by context and track UID" : " by track URI"));
        delete window.__spotlessAdError;
        try { current.spotlessPlayContext(request); }
        catch(error) { report("Queued song dispatch threw"); }
      }, 4000);
      var verify = setTimeout(function(){
        var current = latest.current;
        if(current.isAd && adIdentity(current.currentTrack) === adKey)
          report("same ad still active after playback request");
      }, 11500);
      var clear = setTimeout(function(){
        if(window.__spotlessAdReport === report) delete window.__spotlessAdReport;
        delete window.__spotlessAdError;
      }, 15000);
      return function(){
        clearTimeout(fallback); clearTimeout(verify); clearTimeout(clear);
        if(window.__spotlessAdReport === report) delete window.__spotlessAdReport;
      };
    },[e.isAd,adKey]);
