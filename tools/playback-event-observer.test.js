const test = require('node:test');
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const observe = vm.runInNewContext('(' + fs.readFileSync(__dirname + '/playback-event-observer.js', 'utf8') + ')');
function fixture() {
  const nodes = {};
  const doc = {getElementById: id => nodes[id], createElement: () => ({style:{}}),
    body:{appendChild: n => {nodes[n.id] = n;}}};
  return {document:doc, clearTimeout() {}, setTimeout() {return 1;}, nodes};
}
test('shows numeric playback errors without exposing other fields', () => {
  const root = fixture();
  observe({data:{error:{code:1001,message:'secret'},component:'harmony'}}, 'playback', root);
  assert.equal(root.nodes['spotless-playback-event'].textContent, 'Spotless playback error: 1001 (harmony)');
});
test('redacts arbitrary strings and tolerates missing event data', () => {
  const root = fixture();
  observe({data:{error:'secret',component:'secret'}}, 'init', root);
  assert.equal(root.nodes['spotless-playback-event'].textContent, 'Spotless init error: unknown (other)');
  observe(null, 'init', root);
  assert.equal(root.nodes['spotless-playback-event'].textContent, 'Spotless init error: unknown (other)');
});
