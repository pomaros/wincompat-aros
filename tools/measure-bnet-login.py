#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 John Knipper
"""Time a fresh Wine launch to a rendered Battle.net login form via local CDP."""
import argparse
import importlib.util
import json
from pathlib import Path
import subprocess
import sys
import time
import urllib.request

spec = importlib.util.spec_from_file_location("bnet_lab", Path(__file__).with_name("bnet-lab.py"))
lab = importlib.util.module_from_spec(spec)
spec.loader.exec_module(lab)

# Check the same document that was selected from the target list. Target order
# may change as helpers and offscreen pages appear during startup.
READY = """(() => {
    if (document.readyState !== 'complete' || document.visibilityState !== 'visible') return null;
    if (location.protocol === 'chrome-error:') return 'navigation_error';
    for (const control of document.querySelectorAll('input,button')) {
        if (control.matches(':disabled,[aria-disabled="true"]')) continue;
        const editable = control.tagName === 'INPUT' && !control.readOnly &&
            ['text','email','password','tel','number'].includes(control.type);
        const submit = control.type === 'submit' && control.form;
        if (!editable && !submit) continue;
        const r = control.getBoundingClientRect();
        if (r.width && r.height && control.contains(document.elementFromPoint(
            r.left + r.width / 2, r.top + r.height / 2))) return editable ? 'input' : 'submit';
    }
    return null;
})()"""


def targets(port, timeout):
    with urllib.request.urlopen(f"http://127.0.0.1:{port}/json/list", timeout=timeout) as response:
        return json.load(response)


def measure(port, seconds, launch, progress=None):
    try:
        targets(port, 1)
    except OSError:
        pass
    else:
        raise ValueError("DevTools already responds before launch")
    start = time.monotonic()
    end = start + seconds
    result = {"result": "TIMEOUT", "origin": "host dispatch of Wine launch",
              "timeout_s": seconds}
    def mark(stage):
        key = stage + "_s"
        if key not in result:
            elapsed = round(time.monotonic() - start, 3)
            result[key] = elapsed
            if progress:
                progress(stage, elapsed)

    # The adapter returns when launch has been submitted. The measured interval
    # includes dispatch, Wine startup and all waits until the inspected DOM responds.
    subprocess.run(launch, timeout=seconds, check=True)
    while (remaining := end - time.monotonic()) > 0:
        try:
            pages = [p for p in targets(port, min(2, remaining)) if p.get("type") == "page"]
            mark("devtools")
            if pages:
                mark("first_page")
            for page in pages:
                if not page.get("id") or not page.get("webSocketDebuggerUrl"):
                    continue
                if "login" not in page.get("url", "").lower() or "login" not in page.get("title", "").lower():
                    continue
                remaining = end - time.monotonic()
                if remaining <= 0:
                    break
                reply = lab.cdp("Runtime.evaluate", {"expression": READY, "returnByValue": True},
                                target=page, timeout=min(3, remaining), port=port)
                control = reply.get("result", {}).get("result", {}).get("value")
                if control == "navigation_error":
                    mark("navigation_error")
                if control in ("input", "submit"):
                    result.update(result="PASS", login_ready_s=round(time.monotonic() - start, 3),
                                  target=page["id"], control=control)
                    return result
        except (OSError, EOFError, ValueError, RuntimeError):
            pass
        time.sleep(min(0.5, max(0, end - time.monotonic())))
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--port", required=True, type=int)
    parser.add_argument("--seconds", type=int, default=180)
    parser.add_argument("--out", required=True, type=Path)
    parser.add_argument("launch", nargs=argparse.REMAINDER)
    args = parser.parse_args()
    command = args.launch[1:] if args.launch[:1] == ["--"] else args.launch
    if not command or args.seconds <= 0 or not 0 < args.port <= 65535:
        parser.error("provide a launch command, a positive deadline and a TCP port")
    with args.out.open("x") as output:
        try:
            def report(stage, elapsed):
                print(f"{elapsed:.3f}s {stage}", file=sys.stderr, flush=True)

            result = measure(args.port, args.seconds, command, progress=report)
        except (OSError, ValueError, subprocess.SubprocessError) as exc:
            result = {"result": "ERROR", "reason": str(exc)}
        json.dump(result, output, indent=2)
        output.write("\n")
    print(json.dumps(result))
    return 0 if result["result"] == "PASS" else 1


if __name__ == "__main__":
    raise SystemExit(main())
