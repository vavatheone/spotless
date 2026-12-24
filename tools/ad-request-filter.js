/* Filter only the TV app's shared API transport. Never rewrite responses,
 * credentials, or account state. The native player can use a separate path. */
(function (root) {
  if (typeof root.fetch !== "function" || root.__spotlessFetch) return;
  function isAdRequest(input) {
    try {
      var value = typeof input === "string" ? input : input && input.url;
      if (typeof value !== "string") return false;
      var url = new URL(value);
      var host = url.hostname.toLowerCase(), path = url.pathname.toLowerCase();
      if (!/(^|\.)spotify\.com$/.test(host)) return false;
      return host === "aet.spotify.com" ||
        /(^|\/)(ads|ad-logic)(\/|$)/.test(path) ||
        path.indexOf("spotify.ads.esperanto.proto") !== -1;
    } catch (ignore) { return false; }
  }
  root.__spotlessFetch = function (input, options) {
    if (isAdRequest(input)) {
      if (root.__spotlessTrace) root.__spotlessTrace("web ad request blocked");
      return Promise.reject(new TypeError("Spotless blocked ad request"));
    }
    return root.fetch(input, options);
  };
})(window);
