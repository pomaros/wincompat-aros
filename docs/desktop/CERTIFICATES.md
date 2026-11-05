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

## Typed Wine transport

The opt-in `--wine-unix-helpers --wine-ca-bundle PATH` profile admits the public
root provider for a published crypt32 module with matching native/WoW64 layout.
Helper IDs are process-owned numeric capabilities, never host function pointers.
A guest copies bounded192-byte chunks into its own buffers. The provider advances
only after complete-copy acknowledgement; short buffers retain the same root.
Module unmap cancels pending leases and revokes its helper ID. PFX and unrelated
cryptographic operations fail explicitly; certificate checks are not bypassed.

`tools/build-unix-roots.py` builds a genuine x86 Windows transport probe. It
maps crypt32 with DONT_RESOLVE_DLL_REFERENCES to isolate the private Wine protocol,
reads all118 roots, writes127103 DER bytes, checks their CRC, unloads the module
and rejects its stale ID. The QEMU controller independently rereads the Windows
file and compares exact bytes against Python decoding. The unchanged PE rejects
a117-root input with exit90. [Evidence](certificate-bundle-evidence.json).
This qualifies transport and lifecycle, not crypt32 public APIs, X.509, HTTPS or
Battle.net login. The actual installer separately passes crypt32 helper attach
and next requires the Winsock host helper. Native64 calls and M1 remain unqualified.


The [PE SIP factory profile](pe-sip-profile-evidence.json) supplies standard Wine
provider-registration metadata independently of the public root-certificate
snapshot. It permits real Wine signature-provider lookup and embedded-data reads.
Provider registration and certificate bytes alone establish neither a trusted
signature nor a validated HTTPS connection.

The same profile also names Wine’s genuine RSA/AES provider. With rsaenh.dll
packaged, the public x86 APIs parse Battle.net’s unchanged embedded signed message
and extract its signer certificate/name. This is signer extraction, not signature
verification, chain trust, revocation checking or HTTPS acceptance.
