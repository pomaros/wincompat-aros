<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# When John is back

## Outcome

W1 is complete as a bounded audit. W2 has a passing real-MMU mechanism
experiment, not a working Wine port or full AROS integration. See the
[roadmap](docs/ROADMAP.md), [evidence](docs/w2/README.md) and
[next implementation sequence](docs/w2/INTEGRATION.md).

The diagnostic passed 2,000 context switches with private backing, checked
fault/retry and forbidden memory accesses. Four deliberately broken variants
failed at their expected assertions. No production scheduler or POSIX code
was modified. The generic diagnostic is committed in canonical `../aros-core`
as `40608fb1e90a93de237f63fcc39fa037a3add9d2`; that commit is local and
unpublished. The private project records the evidence, without copying a
second OS source tree into this repository.

## Questions and doubts for later

None needs to interrupt the diagnostic work already completed.

1. **Public generic test publication:** the new core commit contains generic
   APL diagnostic code only, with no Apple native sources or private ancestry.
   It is suitable for review/publication through our common-core origin. It
   has not been sent to AROS upstream. Upstream acceptance is not a delivery
   dependency, especially given the previous POSIX refusal.
2. **Scope of the first restricted process:** recommendation is a freestanding
   payload with a narrow native-service broker, followed by an ARM64 PE.
   Native AROS libraries expect shared pointers and native TLS; loading them
   directly into the isolated process would defeat the boundary being tested.
   The native TLS anchor currently lives in saved task-context storage, so
   restricted TLS needs an explicit separate allocation/contract.
3. **Executable memory policy:** the fixture tests user NX, but its EL1 identity
   alias is RWX. Production alias-wide W^X and Windows applications that expect
   writable executable code need a considered policy, including translator
   invalidation. Do not claim the present leaf helpers solve that problem.
4. **Full integration cost:** native worker lifetime, callbacks, fault upcalls,
   root switching through idle/exit and SMP reclamation remain open. Implement
   and test ownership before adding broad POSIX interfaces. No delivery date
   or Diablo IV feasibility conclusion follows from this mechanism pass.
5. **D4Mac reuse:** its versioned application bundle/profile is useful packaging
   guidance. Its Metal/GPTK backend is not an AROS graphics implementation.
   The CrossOver Wine changes, ARM translation and Vulkan/Direct3D capability
   audits retain their own gates. No third-party binaries were imported.

## Exact continuation state

- Work root: `/Users/jkn/Source/aros-project/wincompat-aros` (private origin).
- Generic diagnostic: sibling `aros-core`, commit above; source tree clean
  after committing. Product `CORE.lock` files were not advanced.
- Wine patch queue: sibling `wine-aros`, bootstrap commit
  `d402333aaa82f9940783366190548a5f84f6103b`; patch series empty.
- W1 retained VM source/SDK cohort: core
  `9b25c2456d74a3970dd8c3829849a0f9064bf056`, SDK
  `../Build/pomaros-vm-common-reference/bin/apple-aarch64/AROS/Developer`.
  W2 did not rebuild or qualify that product image; it built a separate ELF.
- Passing receipt: `artifacts/w2-domain-committed/result.json`; source/ELF
  hashes and tool versions are also in `docs/w2/evidence.json`.
- Earlier exploratory artifacts are retained under `artifacts/w2-domain-*`.
  `w2-domain-access` is a FAIL caused by an overly broad negative mutation;
  do not confuse it with the corrected committed-input PASS.
- No diagnostic QEMU/build processes are left running. No board/retired agents
  were restarted and no physical target access occurred. Existing holds apply.
- Quota watcher last consulted reported OK, 82% weekly remaining and no
  handover request; this document is the requested continuation note.

Reproduce into a fresh output directory:

```sh
cd /Users/jkn/Source/aros-project/aros-core
python3 developer/debug/test/kernel/restricted_domain_qemu/run.py \
  --cc /Users/jkn/Source/aros-project/aros-crosstools/bin/clang \
  --out /Users/jkn/Source/aros-project/wincompat-aros/artifacts/w2-domain-review
```

The next substantive change should implement the generic coordinator and its
ownership tests in canonical aros-core, following the integration sequence.
Before modifying production dispatch, audit the actual guest exception mapping
and TLS dependencies. Keep the fixture as a regression, not as a replacement
for the required AROS VM acceptance run.
