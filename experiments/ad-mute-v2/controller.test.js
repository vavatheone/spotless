const { test } = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const create = new Function(fs.readFileSync(__dirname + "/controller.js", "utf8") +
  ";return createAdMuteController;")();

test("mutes local ads and restores the previous volume", async () => {
  let snapshot = { raw: 32768, version: 1 }, calls = [];
  const update = create(() => snapshot, value => { calls.push(value); });
  await update(true, true);
  snapshot = { raw: 0, version: 2 };
  await update(true, true);
  await update(false, true);
  assert.deepEqual(calls, [0, 32768 / 65535]);
});

test("leaves remote devices and unknown volumes alone", async () => {
  let snapshot = null, calls = [];
  const update = create(() => snapshot, value => { calls.push(value); });
  await update(true, true);
  snapshot = { raw: 100, version: 1 };
  await update(true, false);
  await update(false, true);
  assert.deepEqual(calls, []);
});

test("preserves an intervening user volume change", async () => {
  let snapshot = { raw: 30000, version: 1 }, calls = [];
  const update = create(() => snapshot, value => { calls.push(value); });
  await update(true, true);
  snapshot = { raw: 20000, version: 2 };
  await update(false, true);
  assert.deepEqual(calls, [0]);
});

test("restores after a rapid transition during the mute command", async () => {
  let finish, calls = [];
  const update = create(() => ({ raw: 40000, version: 1 }), value => {
    calls.push(value);
    if (value === 0) return new Promise(resolve => { finish = resolve; });
  });
  update(true, true);
  await Promise.resolve();
  const done = update(false, true);
  finish();
  await done;
  assert.deepEqual(calls, [0, 40000 / 65535]);
});
