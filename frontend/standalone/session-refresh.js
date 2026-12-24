var handler = this;
        return this.sessionObservable.set(session).then(function () {
            // At cold start the platform requests this before interactive sign-in.
            // Ask again once Spotify has published an authenticated session.
            // Only the stock Spotify listener handles the resulting event.
            var native = handler._bridgeSessionsHandler.tvBridge;
            if (enabled() && native && typeof native.sendLastRememberMeBlob === "function" &&
                handler.sessionObservable.getState() === session &&
                currentAuthenticated(handler, bridge)) {
                try {
                    Promise.resolve(native.sendLastRememberMeBlob()).catch(done);
                } catch (ignored) {
                    // Older players may not implement the request.
                }
            }
            return done();
        });
