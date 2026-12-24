/* Local volume control. No media requests or playback commands. */
function createAdMuteController(getVolume, setVolume) {
  var desired = false, saved = null, startVersion = 0, queue = Promise.resolve();
  function reconcile() {
    var snapshot = getVolume();
    if (desired && saved === null) {
      if (!snapshot || !Number.isInteger(snapshot.raw) ||
          snapshot.raw <= 0 || snapshot.raw > 65535) return;
      var volume = snapshot.raw / 65535;
      startVersion = snapshot.version;
      return Promise.resolve(setVolume(0)).then(function () { saved = volume; });
    }
    if (!desired && saved !== null) {
      // Respect an intervening nonzero volume change.
      if (snapshot && snapshot.version > startVersion && snapshot.raw > 0 &&
          Math.abs(snapshot.raw / 65535 - saved) > 1 / 65535) {
        saved = null;
        return;
      }
      var restore = saved;
      return Promise.resolve(setVolume(restore)).then(function () { saved = null; });
    }
  }
  function update(isAd, local) {
    desired = !!isAd && !!local;
    queue = queue.then(reconcile, reconcile).catch(function () {});
    return queue;
  }
  update.refresh = function () {
    queue = queue.then(reconcile, reconcile).catch(function () {});
    return queue;
  };
  return update;
}
