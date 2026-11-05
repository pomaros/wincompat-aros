<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Certificate data boundary

`src/certs/store.[ch]` converts public PEM certificate blocks into owned DER
snapshots. Loading is atomic: malformed Base64, noncanonical DER container
lengths, an unterminated later block or a capacity failure preserves the previous
store. Input is bounded to2MiB, each decoded object to64KiB and the count to512.
The store retains no borrowed input pointers and exposes no native pointers to
Windows. It performs container checks, not X.509 or trust validation.

`tools/test-certs.py --bundle PATH --out FRESH` runs the C implementation under
address/undefined-behavior sanitizers and compares every decoded certificate
with Python's independent PEM decoder. The fixture exercises a damaged suffix,
capacity refusal, ownership after input destruction and repeated teardown.
Actual certificate chains, signatures and hostname policy belong to the crypto
provider and require their own runtime checks.

The selected public input is the118-root Mozilla export dated2026-10-20 from
[curl's CA extraction service](https://curl.se/docs/caextract.html), underMPL2.0.
[Input and HOST evidence](certificate-bundle-evidence.json) records its exact
source URL, published checksum match and decoded-data hash. The bundle stays
in ignored Build downloads; no macOS keychain, credentials or private key is
copied. Packaging must retain its license/source notices and use explicit
profile updates rather than silently changing trust roots.

The Wine host-helper connection, certificate import/verification and encrypted
network transport have separate acceptance in the [roadmap](../ROADMAP.md).
