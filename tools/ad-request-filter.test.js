const assert = require("node:assert/strict");
const fs = require("node:fs");
const vm = require("node:vm");
const path = require("node:path");

async function main() {
  const calls = [], trace = [];
  const window = {
    fetch(input, options) { calls.push([input, options]); return Promise.resolve("response"); },
    __spotlessTrace(message) { trace.push(message); }
  };
  vm.runInNewContext(fs.readFileSync(path.join(__dirname, "ad-request-filter.js"), "utf8"),
    { window, URL, Promise, TypeError });
  for (const url of [
    "https://spclient.wg.spotify.com/ads/v3/ads?token=secret",
    "https://spclient.wg.spotify.com/user/ads?x=1",
    "https://spclient.wg.spotify.com/ad-logic/prefetch",
    "https://spclient.wg.spotify.com/spotify.ads.esperanto.proto.AdService/Get",
    "https://aet.spotify.com/event"
  ]) await assert.rejects(window.__spotlessFetch(url), TypeError);
  const options = { method: "GET" };
  for (const url of [
    "https://spclient.wg.spotify.com/nebula/v1/configuration/attributes",
    "https://api.spotify.com/v1/tracks",
    "https://example.com/ads",
    "https://spotify.com.example.org/ads",
    "not a URL"
  ]) assert.equal(await window.__spotlessFetch(url, options), "response");
  assert.equal(calls.length, 5);
  assert.ok(calls.every(call => call[1] === options));
  assert.deepEqual(trace, Array(5).fill("web ad request blocked"));
  console.log("Web request filter checks passed");
}
main().catch(error => { console.error(error); process.exitCode = 1; });
