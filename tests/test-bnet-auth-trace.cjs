// SPDX-License-Identifier: MIT
// Copyright (c) 2026 John Knipper
// Tool controls: not Wine or Battle.net acceptance.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const vm = require('node:vm');
const { EventEmitter } = require('node:events');
const source = fs.readFileSync(require('node:path').join(__dirname, '../tools/trace-bnet-auth.js'), 'utf8');

function fixture(frozenService = false) {
    const calls = [], callbacks = [], records = [], timers = new Map();
    const returned = Promise.resolve('native reply');
    const post = function() { calls.push([...arguments]); return returned; };
    const service = {postCrossBrowserMessage: post};
    if (frozenService) Object.freeze(service);
    const events = new EventEmitter();
    const bridge = Object.preventExtensions({events, service});
    const connect = function(callback) { callbacks.push(callback); return 42; };
    const phoenix = {connect, ready: true, crossBrowser: bridge};
    const window = {phoenix, __arosAuthTraceRecord: data => records.push(JSON.parse(data))};
    window.top = window;
    let id = 0;
    const context = vm.createContext({window, performance: {now: () => 10},
        setInterval: callback => { timers.set(++id, callback); return id; },
        clearInterval: key => timers.delete(key),
        setTimeout: callback => { timers.set(++id, callback); return id; },
        clearTimeout: key => timers.delete(key)});
    const installed = vm.runInContext(source, context);
    return {window, installed, calls, callbacks, records, returned, post, service, events, connect, timers};
}

const f = fixture();
assert.equal(f.installed.armed, true, 'real nonextensible facade must be supported');
const secret = 'sentinel-never-log-this-token';
const message = {type: 'PHX:authTokenResult', source_hint: 'PhoenixHome', target_hint: 'browser'};
Object.defineProperty(message, 'data', {get() { throw Error('logger read secret data'); }});
const argument = {message, privateToken: secret};
const callback = () => {};
assert.equal(f.service.postCrossBrowserMessage(argument, callback), f.returned);
assert.equal(f.calls[0][0], argument, 'native argument identity');
assert.equal(f.calls[0][1], callback, 'native callback identity');
assert.equal(f.window.phoenix.connect(callback), 42);
assert.equal(f.callbacks[0], callback, 'connection callback identity');
let delivered;
f.events.on('CrossBrowserMessageReceived', value => { delivered = value; });
assert.equal(f.events.emit('CrossBrowserMessageReceived', argument), true);
assert.equal(delivered, argument, 'listener argument identity');
assert.ok(f.records.some(r => r.phase === 'post'));
assert.ok(f.records.some(r => r.phase === 'receive'));
assert.ok(!JSON.stringify(f.records).includes(secret));
f.window.__arosAuthTrace.stop();
assert.equal(f.service.postCrossBrowserMessage, f.post);
assert.equal(f.window.phoenix.connect, f.connect);
assert.equal(Object.hasOwn(f.events, 'emit'), false, 'restore inherited emitter');
assert.equal(f.timers.size, 0);

const failure = fixture(true);
assert.equal(failure.window.__arosAuthTrace.stopped, true);
assert.equal(failure.window.phoenix.connect, failure.connect, 'undo partial installation');
assert.equal(failure.service.postCrossBrowserMessage, failure.post);

const changed = fixture();
const replacement = () => 'application update';
changed.service.postCrossBrowserMessage = replacement;
changed.window.__arosAuthTrace.stop();
assert.equal(changed.service.postCrossBrowserMessage, replacement, 'do not undo an app change');
console.log('PASS auth trace argument/return/listener identity, secret exclusion, rollback and cleanup');
