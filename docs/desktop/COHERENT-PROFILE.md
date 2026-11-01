<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Complete SDK qualification profile

The private qualification packager selects loader reservation with
`--loader-reservation 512`. It applies that declared configuration to the owned
ESP before final disk construction. Bundle verification proves every component
payload and every descriptor field unchanged except the loader memory size and
bundle digest. A fresh accepted BOOT0.ID binds the resulting bundle. The profile,
its source/tool hashes and its receipt become inputs of the complete distribution
provenance. Product pins, default packaging and reference disks are untouched.

This differs from the retained `--wine-loader-memory` diagnostic path, which
changes an already packaged workload image and keeps a DIAGNOSTIC_PASS verdict.
A reservation profile does not establish a successful boot or application run.

The strict runtime selects `--wine-native-api 32` for a matching source/SDK ABI.
It checks the source API initializer and installed take_domain header, compiles
against that SDK header and requires the actual API version/size at admission.
No component kernel or copied override header supplies this path. The existing
--wine-domain-work option retains its separate component diagnostic semantics.

`--wine-native-clipboard` uses the exact clipboard.device already provided by the
selected coherent SDK and distribution. Its bytes must match packaged provenance.
The Native worker is built against that SDK and opens the packaged device;
the runtime stages no replacement device. The older component-device option
retains its own build receipt and diagnostic verdict.

The [complete requirement matrix](FINAL-QUALIFICATION.md) controls acceptance.
HOST profile byte-equivalence and ESP/boot-ID checks live in
artifacts/w-coherent-reservation-host and
artifacts/w-coherent-reservation-packaging-host; these are not guest execution.
