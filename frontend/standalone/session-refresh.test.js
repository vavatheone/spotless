
test("refresh native remember-me after validated login only", async () => {
    const h = harness();
    let calls = 0;
    h.handler._bridgeSessionsHandler.tvBridge = {
        sendLastRememberMeBlob() {
            calls++;
            assert.equal(h.state().bridgeSession, h.bridge);
            return Promise.resolve();
        }
    };
    await h.handler.onBridgeSession(h.bridge);
    assert.equal(calls, 1);
    await h.state().logout();
    assert.equal(calls, 1);
    assert.equal(h.counts.nativeLogout, 1);
});
test("no refresh if the native account changes during publication", async () => {
    const h = harness();
    let calls = 0;
    h.handler._bridgeSessionsHandler.tvBridge = { sendLastRememberMeBlob() { calls++; } };
    const pending = h.handler.onBridgeSession(h.bridge);
    h.setNative(null);
    await pending;
    assert.equal(calls, 0);
});
test("missing or unavailable refresh does not break login", async () => {
    for (const fail of [() => { throw Error("unsupported"); }, () => Promise.reject(Error("offline"))]) {
        const h = harness();
        h.handler._bridgeSessionsHandler.tvBridge = { sendLastRememberMeBlob: fail };
        await h.handler.onBridgeSession(h.bridge);
        assert.equal(h.state().bridgeSession, h.bridge);
    }
});
