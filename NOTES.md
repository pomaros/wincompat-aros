<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Journal

## 2026-10-30 — Self-contained Diablo IV profile

John highlighted D4Mac's bundled application model as a way to simplify delivery.
Inspected the locked fork's launch environment, prefix setup and component
inventory. Recorded a versioned profile requirement, CrossOver-specific Wine
patch dependency, both VC++ architectures and portable versus backend-specific
settings in the [target card](docs/DIABLO-IV.md). Updated the
[plan](docs/PLAN.md) and [roadmap](docs/ROADMAP.md) to qualify one complete runtime
combination, including provision, upgrade and rollback. No runtime code or
third-party binaries were imported; no compatibility claim was added.

## 2026-10-30 — Private project bootstrap

Created the project documentation and pinned external inspection inputs.
The plan treats the prior upstream POSIX refusal as a delivery constraint:
PomAROS maintains the required facilities, while selected generic improvements
can be offered upstream later with evidence and authorization.

Diablo IV through Battle.net became the stretch target. D4Mac's README supplied
an early mixed-bitness dependency warning; no game or launcher was executed.
The implementation starts with the capability audit and an isolated-process
service-boundary proof. No OS source, target image or accepted SDK was changed.

See the [program roadmap](https://github.com/pomaros/wincompat-aros/blob/main/docs/ROADMAP.md).

Verified both GitHub repositories are private. Local Markdown links and JSON
parse checks passed; source commits, URLs, clean checkouts, disabled upstream
push URLs and agreement of the two Wine locks were checked. The Wine patch
series is empty. These checks qualify setup only, not build or runtime support.
