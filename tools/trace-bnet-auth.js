// SPDX-License-Identifier: MIT
// Copyright (c) 2026 John Knipper
// Lab metadata only: preserve arguments, callback identities and return values.
(() => {
    if (window.top !== window) return {installed: false, subframe: true};
    if (window.__arosAuthTrace && !window.__arosAuthTrace.stopped)
        return {installed: true, existing: true, armed: !!window.__arosAuthTrace.armed};
    const trace = window.__arosAuthTrace = {events: [], dropped: 0, stopped: false, armed: false};
    const restores = [];
    const add = (phase, extra = {}) => {
        if (trace.stopped) return;
        if (trace.events.length >= 128) { trace.dropped++; return; }
        const row = {phase, wall_ms: Date.now(), local_ms: performance.now(), ...extra};
        trace.events.push(row);
        try {
            if (typeof window.__arosAuthTraceRecord === 'function')
                window.__arosAuthTraceRecord(JSON.stringify(row));
        } catch (_) { /* A disconnected diagnostic must not affect the app. */ }
    };
    const hint = value => ['PhoenixHome', 'ContentHomepage', 'browser'].includes(value) ? value : 'other';
    const record = (phase, type, source, target) => {
        if (type === 'PHX:authToken' || type === 'PHX:authTokenResult')
            add(phase, {type, source: hint(source), target: hint(target)});
    };
    const replace = (object, key, make) => {
        const own = Object.getOwnPropertyDescriptor(object, key);
        const original = object[key];
        const wrapped = make(original);
        object[key] = wrapped;
        if (object[key] !== wrapped) throw Error('method not replaceable');
        restores.push(() => {
            if (object[key] !== wrapped) return;
            if (own) Object.defineProperty(object, key, own);
            else delete object[key];
        });
    };
    let poll, expiry, connected = false, connectWrapped = false, bridgeWrapped = false;
    trace.stop = () => {
        if (trace.stopped) return;
        add('stopped');
        trace.stopped = true;
        clearInterval(poll); clearTimeout(expiry);
        for (const restore of restores.reverse()) restore();
    };
    const tick = () => {
        try {
            const phoenix = window.phoenix;
            if (!phoenix) return;
            if (!connectWrapped && typeof phoenix.connect === 'function') {
                replace(phoenix, 'connect', original => function() {
                    add('connect_call', {ready: !!phoenix.ready});
                    return original.apply(this, arguments);
                });
                connectWrapped = true;
            }
            const bridge = phoenix.crossBrowser;
            let service;
            try { service = bridge && bridge.service; }
            catch (_) { return; } // Normal while native services initialize.
            if (!bridgeWrapped && bridge && bridge.events && typeof bridge.events.emit === 'function' &&
                service && typeof service.postCrossBrowserMessage === 'function') {
                // The facade is nonextensible; its native service is mutable.
                // Read only routing metadata, never the serialized data field.
                replace(service, 'postCrossBrowserMessage', original => function() {
                    const message = arguments[0] && arguments[0].message;
                    if (message) record('post', message.type, message.source_hint, message.target_hint);
                    return original.apply(this, arguments);
                });
                replace(bridge.events, 'emit', original => function() {
                    if (arguments[0] === 'CrossBrowserMessageReceived') {
                        const event = arguments[1], message = event && event.message;
                        if (message) record('receive', message.type, message.source_hint, message.target_hint);
                    }
                    return original.apply(this, arguments);
                });
                bridgeWrapped = true;
                trace.armed = true;
                add('armed', {ready: !!phoenix.ready});
            }
            if (!connected && phoenix.ready) {
                connected = true; add('bridge_ready');
            }
            if (connectWrapped && bridgeWrapped && connected) clearInterval(poll);
        } catch (_) { add('instrumentation_failed'); trace.stop(); }
    };
    add('document_observed');
    poll = setInterval(tick, 16);
    expiry = setTimeout(() => trace.stop(), 120000);
    tick();
    return {installed: true, armed: trace.armed};
})()
