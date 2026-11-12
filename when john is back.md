<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# When John is back

## État de reprise — 11 novembre, 22 h 57 UTC

La séance active est `wake-french-client1` (QEMU76010, contrôle76009,
surveillant76011), profil `Build/w-bnet-tdstate/profile`. Le débranchement du
disque par John a arrêté la VM précédente70093 ; son arrêt propre n'est pas
validé. fsck_msdos en lecture seule des deux volumes de l'image sort0.
Le noyau ab5defea30 reste inchangé ; Intuition5cd7 candidate25fba2d2350f est dans
le paquet5a36b977db2c, slot1/séquence36, démarré sans repli. Slot0/séquence35
conservé comme retour arrière. Contrôleur actif `LinuxHost-french2`, Qt vendeur,
helper `agent-ipc-exit32.exe --battle-debug 3400`, relais slots8/port9226.

L'observateur2100s, session d'exécution64818, est encore actif. La page principale
reste sur son chargement avec réponses DevTools intermittentes ; aucun gain
présentation/clavier/stabilité n'est accepté. Browser Win356/TID360 continue
ses messages ; renderer Win968/TID972 est observé dans
NtWaitForAlertByThreadId/RtlSleepConditionVariableSRW. Les deux séries12 captures
sont DONE/aux2+3 sortent0, tous les threads reprennent. L'Agent refait sa mise à
jour bna jusqu'au folder merge22:48:31 et2123 revient. Lire
`lab/wake-french-client1/diagnostic-status.json`, les traces et les échantillons
avant de changer encore la configuration. La séance précédente échoue au test
de réactivité après environ29min19s : voir yield-client1/stability-result.json.

Deux commits locaux :7d08742 (remplacement vérifié du module de démarrage,
identification des rôles CEF) et3b2b110 (compteurs de capacité disque réels).
`LinuxHost-capacity2` est livré sous un nom distinct. Son test Linux indépendant
sort0 et vide ses ressources :128GiB réels, contrôles de chemins/fd/pointeur
corrects (`Build/w-statfs-capacity1/result.json`). Le client Windows actif n'a
pas ce contrôleur : sa validation Windows est à faire. Accès gros fichiers et
reprise après interruption restent non corrigés. Aucun téléchargement Diablo.
Les modifications préexistantes des traces host.c/net.c, de la couche AROS et
de la documentation restent préservées. Aucun push.

## Nuit du 11 novembre 2026 (Claude, Battle.net) : architecture et lancement

### Architecture : Mac (D4Mac) et AROS, couche par couche

Relevé sur le client D4Mac connecté, le 11 novembre (`vmmap`, `file`, journaux).

| Couche | Mac, D4Mac 0.4.4 | AROS, labo QEMU |
|---|---|---|
| Noyau | XNU | noyau AROS aarch64, domaines restreints (un espace d'adresses par processus Linux) |
| Appels système des processus Wine | directs vers XNU | personnalité Linux `LinuxHost`, traitée sur la tâche native du thread appelant (mode servi), un verrou global |
| C du côté Unix de Wine | libSystem | musl (patch 0008, appel servi) |
| Côté Unix de Wine (`ntdll.so`…) | x86_64, traduit par Rosetta 2 | aarch64 natif |
| Code Windows x64 (Battle.net, Agent, CEF) | Rosetta 2 : traduction à l'avance, gardée sur disque | FEX par l'interface ARM64EC de Wine : JIT à chaque lancement, rien gardé |
| wineserver | arm64 natif | aarch64 Linux dans un domaine |
| Fichiers | APFS par XNU | posixc puis DOS puis FAT, sur la première tâche du contrôleur |
| Sockets | XNU | bsdsocket, sur la première tâche du contrôleur |
| Rendu CEF | logiciel (`--in-process-gpu --use-gl=swiftshader`) | logiciel (`--disable-gpu`) |

Deux différences comptent pour le temps de lancement :

1. **La traduction x64.** Rosetta traduit une fois et réutilise. Notre FEX traduit à chaque lancement. FEX contient le même mécanisme pour ARM64EC : fichiers « code map » des blocs exécutés, compilation par `FEXOfflineCompiler`, chargement par image (`Source/Windows/Common/ImageTracker.cpp`, `EnableCodeCachingWIP`). Il n'est pas activé chez nous.
2. **Le chemin des fichiers.** Chaque opération sur un fichier passe par la première tâche du contrôleur, en série. Sur un lancement réussi (`loopE1`, 175 s), le contrôleur passe 20 s dans `fstat` (313 µs par appel), 17 s dans `newfstatat`, 9,5 s dans `getdents64` et 5,6 s dans `openat`. Sur le Mac, un `fstat` coûte environ 1 µs.

Le nombre d'appels n'est pas en cause. Le client Mac fait environ 16 000 appels BSD par seconde une fois connecté, et 42 millions dans ses 16 premières minutes (wineserver 18,2 millions, processus principal 18,0 millions). Nous en faisons 3 000 à 30 000 par seconde. Wine est ainsi fait.

Référence Mac, mesurée dans ses journaux : Agent prêt 1 s après le lancement, page de login chargée à 7 s, connexion terminée 6 s après l'authentification.

### Où part le temps (profil des vCPU pendant le chargement de la page)

- Le code invité (Wine, FEX, Battle.net) n'occupe que **4 à 10 %** des CPU. La traduction x64 n'est pas le goulot aujourd'hui.
- **CPU 1 inactif 41 %, CPU 0 jamais inactif.** Tous les appels de fichiers et de sockets passaient par la première tâche du contrôleur, une à la fois, pendant que le thread appelant attendait en tenant le verrou global.
- QEMU (11.0.1, HVF) émule le GIC dans son espace utilisateur : pendant un chargement, environ 2 800 interruptions et 2 200 IPI par seconde, chacune une sortie de VM.
- Le noyau arrête tous les autres CPU (rendez-vous par IPI) pour chaque changement de protection d'une page.

### Ce qui a été fait cette nuit (wincompat-aros, commits locaux, rien poussé)

| Commit | Changement | Résultat |
|---|---|---|
| `e8e82f6` | epoll rendait toujours les mêmes descripteurs prêts, ceux du début de la liste, quand il y en avait plus que `max` (le wineserver en lit 128). Les descripteurs signalés passent en fin de liste, comme sous Linux. | lancements : 4 réussis sur 5 (`loopE`), contre 0 sur 2 avant |
| `0ecadf5` | `--native-io` : les appels de fichiers vont à DOS sur le thread appelant (`src/linux/dosio.c`), plus par la première tâche. Mêmes opérations DOS et même conversion des dates que posixc. Cache taille et date des fichiers ouverts. | `newfstatat` 233 → 44 µs, `openat` 106 → 49 µs, `fstat` 313 → 26 µs ; **DevTools à 33-38 s de VM éteinte** (avant : 44-70 s) |

### Blocage de l'Agent avec ntsync : trouvé et corrigé (`632b262`)

- Symptôme : l'Agent se bloquait pendant sa mise à jour TACT, avec les réponses du CDN arrivées mais jamais lues. A/B dans le même état : avec ntsync 0 sur 3, sans ntsync 2 sur 2.
- Cause : un signal envoyé à un thread entre deux de ses appels attendait la réponse de l'appel suivant. Si cet appel s'endormait, il n'y avait jamais de réponse, et le signal ne partait jamais. Linux fait échouer cet appel avec `EINTR` avant qu'il dorme. Avec ntsync, le wineserver envoie `SIGUSR1` pour chaque APC système (dont la fin d'une lecture asynchrone sur socket), parce que les threads clients n'attendent plus dans le serveur.
- Correction : un appel qui va dormir alors qu'un signal est en attente répond aussitôt `-EINTR` avec le signal (sauf le parent d'un `vfork`). Résultat : avec ntsync, l'Agent passe dans 4 lancements sur 4 (DevTools à 37-42 s).
- Hypothèses réfutées en route : réveil ntsync perdu (aucun objet signalé sous une attente) ; serveur qui rate un événement quand il dort (le réveiller toutes les 10 ms ne change rien).

### L'Agent se réinstalle à chaque démarrage : cause trouvée, correction en test

- Chaque lancement, l'Agent écrit `Build marked non-playable for agent: Permissions check failure (2123)`, retélécharge et refusionne son dossier (environ 60 s), puis lance la mise à jour du client. La page de login passe alors à environ 290 s. Sur le Mac, `OP_UPDATE` se termine en moins d'une seconde.
- Cause : Wine range le descripteur de sécurité NT d'un fichier dans son mode Unix (`set_file_sd` fait un `fchmod`, `file_get_sd` relit le mode). Notre contrôleur ignorait `chmod` et rapportait toujours 0755 : les droits que l'Agent pose sur son dossier étaient perdus aussitôt.
- Correction en test (`LinuxHost-mode3`) : les modes posés par `chmod`/`fchmod`/`fchmodat`, et désormais ceux demandés à la création (`open` avec `O_CREAT`, `mkdir`, umask déduit), sont gardés dans une table. Elle est persistée dans `/.lxmodes` à la racine de l'arbre Linux, rapportée par `stat` et déplacée avec les renommages. Le Mac n'a pas besoin de plus : son dossier Agent est en 0755 sans attribut `wine.sd`.
- Deuxième cause de lenteur au lancement, trouvée en comparant `product.db` avec le Mac : une demande de mise à jour du client (`/update/battle.net`) est restée en attente, et l'Agent la reprend à chaque démarrage (recopie de toute l'installation dans `.battle.net/.extract`). Mes boucles de test coupaient la VM à 300 s, avant la fin. Une session est en cours pour la laisser aboutir.
- Noyau `152fb9ba5b` (aros-core, local) : un CPU inactif de la VM attend 2 ms avant de s'endormir, au lieu de 200 µs. Les IPI pendant un chargement passent de 2 200 à 1 200 par seconde ; l'effet sur le temps total n'est pas encore mesurable tant que l'Agent fait ses mises à jour.

### État à 7 h et prochaine piste

- Commits locaux (rien poussé) : wincompat-aros `e8e82f6` (epoll), `0ecadf5` (fichiers natifs), `632b262` (signaux et ntsync), `9bd61d6` (modes, removexattr, fadvise) ; aros-core `152fb9ba5b` (attente active de 2 ms, installé dans l'image du labo).
- Configuration actuelle : `LinuxHost-mode5 --no-audit --smp --served --native-io`, noyau `Build/w-linux-kernel-idle2`. DevTools en 31 à 38 s de VM éteinte. Page de login en 220 à 270 s, parce que l'Agent refait sa mise à jour à chaque lancement.
- Le Mac aussi refait cette mise à jour à chaque démarrage (`Build marked non-playable`, puis `Update: 20`, 6 fichiers « L-Files »), mais elle dure 0,4 s. Chez nous, le téléchargement de ces 6 fichiers prend 37 s et l'un d'eux échoue en **HTTP 408** : le CDN n'a pas reçu notre requête complète à temps (`Agent.9852/Logs/bc-*.log`, à comparer ligne à ligne avec le Mac). **Prochaine piste : le chemin HTTP sortant et entrant** (envoi partiel ou notification `POLLOUT` tardive, lecture asynchrone via le serveur Wine). C'est générique : toute application réseau en profitera.
- Ouvert : l'Agent marque sa version « non jouable » avec `Permissions check failure (2123)` (le Mac : `Failed Install Handler - 2110`). Cause non trouvée ; les traces Wine `+advapi,+security` bloquent le lanceur de test.
- Le préfixe garde des restes d'anciennes expériences (`Agent/data-before-*`, `product-before-alias.db`, client installé dans `Battle.net-before-alias`). Le Mac a une installation standard.

### Options écartées ou reportées, avec la raison

- **Cache de code de FEX** (équivalent de Rosetta, présent dans FEX pour ARM64EC : `EnableCodeCachingWIP`, `FEXOfflineCompiler`) : utile plus tard, mais le code invité ne prend que 4 à 10 % du temps.
- **TSO matériel** : macOS 15+ l'expose à une VM (`HV_SYS_REG_ACTLR_EL1`, bit EnTSO), et FEX le demande par `prctl(PR_SET_MEM_MODEL)`. Il faudrait patcher QEMU et le noyau, et le M1 natif l'a directement. Même raison : à faire quand le code invité sera le goulot.
- **GIC intégré d'Apple (`hv_gic`) dans QEMU** : réduirait le coût de chaque interruption. Non disponible dans notre QEMU.

### Décisions pour toi

Aucune bloquante. Rien n'est poussé.

## Execution resumed after external storage migration

John released the execution hold. Build and wincompat artifacts are symlinks to
AROSWORK; the original paths remain usable. QEMU only,4096MiB/HVF; no publication
or M1 access. Local control client-disconnect regression passed, and the resumed
control server uses `artifacts/w-bnet-setup-control/control.sock` (PID53571,
session30539). Current QEMU PID53854, lock-holding supervisor session36539;
QMP/GDB/serial remain under `artifacts/w-bnet-setup-profile`. Independent LLDB
was attached before guest execution. Setup has been submitted again.

Latest candidate: `artifacts/w-bnet-setup-integrated-build/WineBootstrap`, installed
and independently reread in `artifacts/w-bnet-setup-profile/runtime/System.img`;
see `integrated-installed.json`. This final candidate compiled, but its conditional
native alpha-layer transition has not been exercised. The preceding candidate
actually ran the official setup in AROS and created ProgramData/Battle.net plus
Setup/bna_2/Logs. Their persistence was independently checked after shutdown in
`directory-persistence.txt`. This is not a completed installation or a usable UI.

Wine queue main is local `d75cb37`, through patch184. The source worktree is
`../Build/w-bnet-directory-source`, clean at `54bc572c`; isolated replay of
patches178–184 exactly matches its tree (`queue-delta-replay.json`). The actual
guest directory-security assembly and layered desktop host checks passed.
Wincompat changes remain uncommitted. Keep the current source/SDK and final
candidate while storage is moved; a symlink at the original Build location can
preserve existing worktree, build and receipt paths.

Control server PID49123 has exited. Its uncaught reply to a disconnected host
client is corrected in `tools/wine-vm-control.py`, untested under the execution
hold; do not assume its old socket
is usable. A7.5MiB upload timed out (`operation-0078.json`) while the guest was
running; small transfers worked. Its partial WineBootstrapNext upload was removed
offline. Restart a control server in a fresh artifacts directory only after the
execution hold is released. The inspector now uses acknowledged multiprocess
detach `D;1` to resume QEMU reliably after capture; `D` alone returns E22.

Remaining observed boundaries: ordinary read-only directory open for the setup
log folder (access100081/options4020), Windows AFD sockets, token groups and native
alpha presentation. The first genuine Wine-rendered error bitmap is preserved as
`directory-failure-bitmap.png`; it predates the directory fix and is not an AROS
display capture. Native surface pixels were read separately; visible composition
is not qualified. The experimental dependency inventory is not acceptance data;
its unfinished prototype is retained in
`../Build/w-bnet-night/inspect-pe-dependencies-experimental.py`.

The closed172993873-byte HVF MMIO trace was losslessly compressed and round-trip
hash checked as `artifacts/w-bnet-live-profile/qemu-hvf2.log.gz`; receipt
`retired-mmio-trace.json`. Quota watcher PID4155 reported91% remaining at16:04UTC;
its next check is16:34UTC. The older live-process instructions below are historical.

Current objective: run the official Windows Battle.net setup **inside AROS**, complete
its installation there, and launch the resulting client. Copying an application
installed under macOS Wine does not satisfy this objective. QEMU only for this
stage; John will handle login. No usable client/login/HTTPS acceptance yet.
No publication, push, upstream submission, FEX change, subagent or M1 probe.

## Direct installer continuation — current

Isolated profile `artifacts/w-bnet-setup-profile`, QEMU PID70334, lock holder
PID70224/session96409, HVF explicitly selected,4096MiB RAM. QMP `qmp.sock`,
GDB127.0.0.1:60453, independent host LLDB ready before execution. Serial
`runtime/serial-setup.log`. Control server PID49123/session87087 at
`artifacts/w-bnet-live-control/control.sock` owns this new guest connection.
Never host-write its active image. The old copied-client VM is stopped.

Fresh preparation `preparation.json` installs the Wine runtime and official
`C:\install\Battle.net-Setup.exe` only; no copied Battle.net client, Qt plugins,
Agent, ProgramData payload or Blizzard registration. Empty `apps/bnet` skeleton
removed. Controller `artifacts/w-bnet-setup-native-build/WineBootstrap`,
SHAfef37cf3fba7c58834ca85965ae4b60979a619cd0765fa86d2c6f32ef93589d4.
Compile command `../Build/w-bnet-night/setup-native-build-command.json`;
source8c9e394ffb7f, API35, same existing SDK/kernel components. Genuine setup
SHAf4643a2086c0cecb1ab68cc601bf38c1a0a6f7ef5914ad03375cc9449385bec6.
Launch `Run Execute VMWORK0:System/C/SetupNative.script`.

Direct setup creates its496x176 startup window and worker threads, but no visible
frame yet. Debugger `setup-loop-context.json` shows main thread repeatedly
creating DIB sections from its WM_TIMER callback, rather than an unsupported-NT
hold. Native driver explicitly rejects layered surfaces; investigate the actual
request before changing it. Worker has unsupported file create/open requests
(access100080/c0100000); capture their actual paths/attributes at the NT boundary
on the next run. `setup-now.png` is the current AROS desktop, not a setup/login
success. A debugger-directed NtTerminateProcess attempt was refused with multiple
live workers by the current backend; no clean application exit claimed.

WineDev final agent SHA48c0856abb3c7c409f1ddc76919d430e384e2c9a36e1aa4e73f85cc823e6f0c0
is actually booted (`put_flush=1 final_readback=1`). PUT now flushes the destination
volume after rename and CRC-checks the final installed pathname before ACK.
Use hot compilation/delivery, not SDK/image rebuilds. Previous persistence failure
explained stale controller reappearing after reboot; `durable-disk-check.json` in
the old profile proves the corrected controller/agent persisted after explicit flush.
Quota watcher PID4155 checked91% remaining at15:34UTC; below20% requires handover.

Everything below is historical copied-client debugging evidence, **not** direct
installation acceptance. Its PIDs, controller names and continuation commands
are superseded by the section above.

## Live continuation — 2026-11-05, CEF arena capacity

John requests QEMU only,4096MiB, fast execute/fix/iterate. No M1 probes or pushes.
Persistent profile `artifacts/w-bnet-live-profile`, same installed System.img.
Host control PID49123/session87087/socket `artifacts/w-bnet-live-control/control.sock`.
Current QEMU PID95621; lock-holding wrapper session36805. Command/owner:
`command-high-ready.json`, `owner-high-ready.json`; serial
`runtime/serial-high-ready.log`, QMP `qmp.sock`, GDB60453 unowned.
Do not host-write the active disk. Native agent reconnects after boot; wait for
`[WDEV] ready` before sending commands (last early command returned guest transport
closed against the preceding boot connection, not an application failure).

Current controller: `artifacts/w-bnet-live-build-mesa-final/WineBootstrap`,
SHAa08359f75ebd36050b8e3c1316f1fef033f9d444e881d5bf4f7d10e3fd80ad9d.
Hot delivered7.5MiB in2.318s, launch0.006s, same VM without reboot. Current launch
`Run Execute VMWORK0:System/C/LiveMesa.script` (Stack262144, unique stdout
VMWORK0:live-bnet-mesa.txt). Compile command/receipt
`../Build/w-bnet-night/live-build-mesa-final-command.json`,
`artifacts/w-bnet-live-build-mesa-final/result.json`. Use frozen baseline source
be6ff43dc6 and latest kernel delta high-control-ready, not older review receipt.
Compilation-only now excludes unrelated packaged-image recipe fingerprints;
normal runtime qualification retains every package check.

First high-stack run published the full167264256-byte CEF image, then failed
Wine opengl32 Unixlib attachmentc0000135. Actual initialization/login did not
complete. Independent registers show native unwind lookup looping through
RtlEnterCriticalSection(dynamic_unwind_section); lock itself was free, so do not
call this a diagnosed held-lock deadlock. Debugger-directed NtTerminateProcess
c0000142 stopped that instance (`forced-opengl-stop.json`). Native cleanup hit
fixture-only global atom count23 before all resource drain; next controller
latches this strict criterion, drains, then rejects at the end, preserving tests.
Current client has not been declared exited/clean from this forced stop.

Mesa-dist-win24.3.4 MSVC x86 opengl32/libglapi/libgallium_wgl/pipe_swrast are
installed in VMWORK0:apps/bnet with actual CRC32 reread receipts38–41. Source,
archive and DLL SHA identities and current serial_start_offset in `mesa-run.json`.
Read serial ONLY AFTER that offset for current results. Environment explicitly
GALLIUM_DRIVER=llvmpipe and LIBGL_ALWAYS_SOFTWARE=1; genuine D4Mac args
--in-process-gpu --use-gl=swiftshader. Mesa attempt in progress, not GL acceptance.
Archive/DLLs/license page retained in ../Build/w-bnet-mesa-win. Raw Windows DLLs
are not Apple GPTK binaries. No FEX change. Last quota14:04:28UTC92%, next14:34.

Initial core correction70c93d82ff: private DATA/stack alias preparation fixed4096MiB
startup. Actual client progressed through real atom names/protocol35, Qt and
OpenGL imports to CEF, then real launcher DLL error. Serial `serial-alias.log`
proves `[MM] code page arena ... used=63251 capacity=63251`: about247MiB arena
exhaustion while native free memory was3.46GB. Screenshot `current.png` is this
error, not a login. Previous diagnostic receipt `private-alias-progress.json`.

Candidate core worktree `../Build/w-bnet-core-low-address`, branch
`work/wine-low-identity`,656ffb9f1c: VM arena capacity1GiB, private control/thread
window moved to128..132GiB above the64..128GiB public high window. This avoids
DATA4GiB overlapping the loader's retained EL1 stack allocation when its
reservation grows to2GiB. Mapping arena includes the new private slots;
public RegionReserve range admission unchanged. Core main locally fast-forwarded to656ffb9f1c; private high-stack launch passes.
Current kernel build
`../Build/w-bnet-kernel-high-control-ready/result.json` passes baseline ELF
comparison/relink, not application acceptance. Actual client loader runs with high stacks; CEF qualification pending.
Stage2-only delta `../Build/w-bnet-large-arena-stage2/receipt.json` recompiles
stage2_loader and retains selected SDK objects. EFI loader delta
`../Build/w-bnet-large-arena-efi/BOOTAA64.EFI`. VM main localecf6f88 (codefef59c9) raises
component reservation limit2GiB (schema and generated header); actual VM still4GiB.
Current bundle `high-ready.BND`;2GiB loader reservation; expected arena~1GiB.
No product CORE/TOOLS pins or validated reference changes.

Frozen sparse baseline `../Build/w-bnet-baseline-core` atbe6ff43dc6 matches SDK.
Use it for component builder now canonical main has moved. Run sparse-checkout
init --cone --sparse-index BEFORE set/read-tree; full initial checkout exhausted
host disk and was removed. Retired four superseded own boot bundles with hashes
in `retired-boot-bundles.json`; current/preceding bundles retained. Host disk has
little free space; do not recreate SDKs/full checkouts. Restart helper
`../Build/w-bnet-night/restart-component.py` keeps installed disk, locks/excludes
live consumers, replaces only kernel component, updates generation, starts4GiB VM.

Wine queue main local9b89328 includes175–177; source worktreef648ba3ff877.
Wincompat main088514b integrated the original batch; subsequent Mesa iteration
changes are pending local commit. Original batch (native
fast transport, build-only/debug flags, image buffer release, low-pool image
placement, real atom names, strict cleanup before result assertions). No pushes.
Goal ACTIVE; no usable launcher/login/browser/HTTPS acceptance.

Actual hot delivery and independent guest file readback pass: 7.5MiB controller
first17.309s, next2.657s; small wrapper0.085s; command accepted0.006s. Receipts
`artifacts/w-bnet-live-control/operation-*.json`. Native agent build
`../Build/w-bnet-dev-agent-ready/result.json`. No tests/matrices replacing client.

Current actual client uses `artifacts/w-bnet-live-build-low/WineBootstrap`
(SHA818361414623f5776bba79c6dd98dba1ff67069e571c805083df2b4bad55bc23),
delivered into VMWORK0:System/C/WineBootstrap. Started via
`Run Execute VMWORK0:System/C/LiveBnet.script`; script source
`../Build/w-bnet-night/live-bnet-low.script` sets Stack262144 and launches the
controller directly with unique stdout `VMWORK0:live-bnet-low.txt`. This avoids
WineRun's fixture-only captured stdout, which remained locked after its earlier
failure. Do not run simultaneous Battle.net instances or overwrite in-use DLLs.
Observe the serial suffix after the last corresponding WDEV command marker.

Real loader trace fixed missing apisetschema.dll (map1010000,83024bytes). The
next actual failures exposed112MiB dedicated x86 DLL window and64MiB image cap.
Wine source cleanf7a99e2a on work/bnet-large-images admits512MiB PE images and
allows controller images to share free gaps in the VM low allocation window;
private allocations exclude these views. Dedicated window31000000..38000000
remains preferred. HOST existing virtual-ledger regression passes in0.85s.
Source a51a7528 is its previous image-size-only commit. Owner wine-aros has
uncommitted queue175/176 and series entries. No source/kernel/FEX rebuild.

The rejected experiment with image window40000000..78000000 failed because
QEMU's privileged physical identity mappings occupy that VA range. 2GiB VM
also fails KUSER commit before Wine entry; restore validated1GiB physical RAM.
Current persistent VM is1024MiB. Do not raise RAM or use identity-mapped guest
VAs blindly. A prior failed controller may have retained a domain: its CHECK
aborted before teardown. The latest controller defers execution-status/stdout
assertions until after teardown, but other fixture assertions may still require
application-mode cleanup. Avoid interpreting its PASS/FAIL fixture verdict as
Battle.net acceptance. No usable login yet; inspect actual framebuffer.

Wincompat main9ccd6bc; current work/bnet-loader-trace is dirty with fast-loop,
image-placement and cleanup changes. Wine owner mainf3160d4, VM main5c06b9b.
Native source/backend snapshots and binaries for current run are frozen in its
build artifact; future edits compile into fresh build-only output directories.
`--wine-build-only --wine-debug-loader` compiles the two native programs without
creating a disk/VM and enables the genuine Wine debug-options page. Last source
command `../Build/w-bnet-night/live-build-low-command.json`. Upload modified files
through control tool, then launch an owned unique-output script in this VM.

Quota watcher4155 remains live: last13:04UTC93%, next13:34UTC. Keep monitoring;
below20% close operations, preserve handover, pause goal and stop. No publication.

## Current application checkpoint — 2026-11-05 12:16UTC

Real unchanged Battle.net17986 previously rendered its required-DLL launch-error
modal under AROS/QEMU. Captures:
`artifacts/w-bnet-client-sustained/application-2.png` and
`artifacts/w-bnet-client-sip-progress/application-3.png`. No usable login yet.

The versioned main DLL opens successfully and its real signature block is read.
With ten standard Wine PE SIP factory values, public CryptSIPLoad succeeds, but
CryptQueryObject fails0x80092009. Adding the genuine Wine rsaenh.dll and its
standard Microsoft Enhanced RSA/AES provider Type24 / Image Path metadata makes
the SAME x86 diagnostic and unchanged signed DLL succeed through CryptQueryObject,
CryptMsgGetParam, CertFindCertificateInStore and CertGetNameStringA. It reports
"Blizzard Entertainment, Inc.". Runtime result DIAGNOSTIC_PASS, exact30-byte
stdout, exit0, zero pending/pages: `artifacts/w-bnet-crypt-query-x86-rsa`.
This proves embedded-message parsing and signer extraction, not signature trust,
HTTPS, login or M1 acceptance. The original diagnostic without --wine-prefix-profile
is a missing-profile control, not a failure of the configured SIP provider.

The RSA client observation is terminal (owned driver68686 deliberately stopped
after application-current.png captured the same modal). Its real serial log
shows the main DLL, Qt and CEF loading. No login was reached.

Current full-client rerun ACTIVE: driver85623, exec session42700,
`artifacts/w-bnet-client-imports-progress`. Command and explicit observer environment:
`../Build/w-bnet-night/client-imports-progress-{command,environment}.json`;
log `client-imports-progress.log`. It packages the17 absent normal-import Wine
DLLs, including MSWSOCK, D3D11/DXGI, WineD3D/OpenGL, DirectWrite and theme libraries.
Recursive static normal imports now have no unresolved library names; this does
not prove DLL initialization, dynamic imports or application behavior. The audit
script and evidence are `../Build/w-bnet-night/audit-client-imports.py` and
`client-static-normal-imports-ready.json`. Observe this run before restarting.
OpenGL32 requires its Unix side at process attach; our current host helper only
supports crypt32/ws2_32. Confirm the actual failure before designing its bridge
or selecting a real software-rendering provider. No fake attach success.

Current prefix-values batch provisions12 typed defaults. Runtime uses the exact
tracked profile; all source inputs stay frozen until terminal. The schema2/SIP
and RSA public-API evidence are in docs/desktop/pe-sip-profile-evidence.json.
Sparse Wine backend checkout clean929ed914; unavailable crypt32 files can be
inspected with git show. Existing I386 DLL build's actual srcdir is the clean
`../Build/w-gui-win32u-source` e476e630, not w-bnet-wine-source. Its configured
Makefile emits literal bison commands: prepend /opt/homebrew/opt/bison/bin and
LLVM-mingw/bin to PATH when building the missing DLLs. No crypto code changed.

Quota watcher4155 is live; last12:04UTC93%, next12:34UTC. Two owned terminal FAIL
320MiB installer images and the owned terminal RSA modal-observation image retired under profile lock with lsof/hash receipts to
relieve disk pressure; PASS references retained. No publication or M1 probe.
Native target availability document currently says AVAILABLE, but re-read it and
the target-control procedure before access; this batch remains QEMU only.

## Verified and integrated

- Wine owner main f3160d4 integrates queue174. Source
  ../Build/w-bnet-directory-source clean929ed914 on work/w-bnet-findfirst.
  Full174-patch isolated-index replay matches its tree; not a git-am history replay.
- Genuine public x86 FindFirstFile/Ex, FindNextFile/FindClose pass under Wine/FEX:
  metadata, restart, EOF, missing parent, unsupported non-star filter,59 exact
  independently verified stdout bytes, exit0 and zero pending/pages.
  docs/desktop/find-first-evidence.json. Supports NULL or single-star masks and
  class63; other filters and stable file IDs remain unavailable. No synthetic entries.
- Earlier ARM64/x86 real directory-create gates pass73 stdout bytes/exit0/zero
  resources. Actual installer creates its cache directories, then requests a
  non-NULL SD for ProgramData/Battle.net, still unsupported. The direct installed
  client bypass avoids that bootstrapper; no ACL preservation claimed.
- Wincompat closes work/bnet-findfirst into main before the registry-data batch.
  Main isb612354 before the current prefix-values batch; check actual Git state.
- VM main5c06b9b integrates256..2048MiB WORK in64MiB steps, explicit FAT16
  clusters above1GiB, packaging/mount/runner propagation. Reproducibility,
  real2GiB boundary/file roundtrip and four distribution closure checks pass.
- Core be6ff43dc6671bb30d9e53d7b672fd83663c0281 unchanged; SDK
  ../Build/w-gfx-main-sdk and API35 delta ../Build/w-gfx-main-review.
  Demand-loaded ../Build/w-bnet-night/dos64-component-full/dos64.library.
  Native Win32u artifacts/w-bnet-native-nls-candidate/win32u.dll SHA256
  66b602736288fb48b23cbe153218708f6dda64bff8fb534c39cd0c7f05e008b6.
  FEX source/binary unmodified; no kernel or native source changes this batch.

## Important diagnosis corrections

NtCreateUserProcess captured explorer.exe /desktop, not a demonstrated Battle.net
child. Pinned Wine win32u/winstation.c explicitly permits that failure and retries
native get_desktop_window force1, already implemented. No Explorer/desktop or fake
process workaround is warranted. Genuine mixed-bitness children remain unqualified.

Two discarded FindFirst probe failures survive: misescaped C paths (deliberately
aborted), then an extra newline in --wine-console-text (driver appends one).
Final SAME clean PE with corrected invocation is strict PASS. Do not rebuild or
weaken assertions because of those fixture errors. Periodic module32 snapshots
can fail when stopped in Native kernel context; module32 walk succeeds at real
file-call entry and is retained in the read capture.

## D4Mac acquisition and reproduction

John confirmed no installed M5 prefix is available. Read-only source
../references/d4mac-michaellod and release tag v0.4.4 both resolve to
 d5ee259b3e8fe35dc6203ec1169f04b2f9212e6e. Public ZIP downloaded/hash-verified;
Wine11 initialized an isolated macOS prefix and the official installer installed
Battle.net17986. No credentials; home/root links removed. Prefix-specific server
stopped. This is macOS acquisition only, never AROS qualification.

../Build/w-bnet-d4mac-host/client-acquisition.json and client-files.json retain
provenance and364 public payload hashes (803046110bytes). Public client/agent,
registry data and logs remain; duplicate ZIP and temporary host Wine/windows
runtime were retired with hashes, so host-run.py needs reacquisition before reuse.
Actual app tree: ../Build/w-bnet-d4mac-host/prefix/drive_c/Program Files (x86)/Battle.net.

2GiB actual-client Resources: ../Build/w-bnet-client-2g-package/Resources.
Small console Resources: ../Build/w-bnet-findfirst-package/Resources.
Both use maintained packaging with matching WORK.mount bounds, SMP and512MiB
loader reservation. Diagnostic kernel/Wine components are separate from coherent
or M1 acceptance. Full commands/logs: ../Build/w-bnet-night/client-*-command.json;
latest read command is client-dll-read-command.json. Always choose fresh outputs.

## Quota, cleanup and follow-ups

Watcher PID4155; ~/.local/share/codex-quota/aros-watch.json. Latest11:34UTC93%,
next12:04UTC, every30min. Below20%: close operations, record precise handover,
pause goal and stop. Missing/error is unknown quota.

Only our terminal failed/exploratory runtime image copies and temporary host
acquisition runtime were retired under locks/no-open-consumer checks, with hash
receipts. All passing evidence, source/SDK/reference images and actual captures
survive. Free space must be checked before another2GiB run. Retire only terminal
runtime/System.img when needed; never another agent's work. Older central receipt:
artifacts/bnet-failed-runtime-retention-20261105.json. Do not revive retired SDKs.

No question blocks the next factory-prefix correction. Native/TEB32 last-error
propagation remains a scoped later follow-up. Native target access needs a fresh
hold/procedure check when QEMU application prerequisites are ready; John owns GPU
hardware work. Registry state is currently controller-local/volatile; durable
prefix and cross-process state remain requirements, not qualifications.

### 11 novembre, matin (Claude)

- Le HTTP 408 ne venait pas du réseau. Le magasin CASC local de l'Agent (`ProgramData/Battle.net/Agent/data`) avait été abîmé par les anciens bugs chmod et xattr : environ 40 réécritures d'index, un `.extract/` jamais nettoyé, un `00tempfile.idx`. L'Agent allait donc rechercher à chaque démarrage une plage d'une archive CDN de 254 Mo. Remplacé par le magasin du Mac (même build 26000534, 5,4 Mo). L'ancien est gardé dans `data-before-macseed`.
- Résultat (LinuxHost-mode5 `--no-audit --smp --served --native-io`) : DevTools 33-35 s, page de connexion à 86 s au deuxième lancement (avant : 222-269 s). Le lot de mise à jour de l'Agent prend 11 s sans aucun téléchargement (Mac : 0,04 s).
- Régression de ma part cette nuit : le lanceur `cef-session-root15` reconstruit pour `CEF_SESSION_WINEDEBUG` empêchait le client de démarrer. L'ancien est remis en place, le cassé est gardé sous `cef-session-root15-wdbg`.
- Suite : les 11 s du lot local et le premier lancement qui reconstruit l'état (205 s).
- Profil de l'Agent (trace µs, commit 021a4f6) : son vérificateur de droits envoie environ 30 000 requêtes au serveur Wine (`create_file`, `get_security_object` ×2 par fichier, `close_handle`, `set_security_object`, `get_object_name`). Une requête coûte 0,5 à 1 ms ; le serveur la traite en quelques µs, mais il reprend la main en moyenne 261 µs après son réveil epoll (9,7 s cumulées, 4 400 réveils au-delà de 100 µs). La latence de réveil entre tâches, pas le travail, fait la lenteur.
- Essai rejeté : serveur à la priorité +1 (`SetTaskPri`) gèle la VM dès le premier lancement (famine). Code retiré.
- Piste suivante : réveil croisé entre CPU (IPI sous HVF) contre réveil sur le même CPU ; essayer d'exécuter le serveur sur le CPU de l'appelant, ou de traiter la requête serveur sur le thread appelant (méthode du but).
- Attention : `tools/launch-loop.sh` tue toute `qemu-system-aarch64` ; la VM du labo s'appelle `product-check` (outil qemu-product-check).
- Sans `--smp`, la latence de reprise du serveur est la même (349 µs en moyenne) : ce n'est pas l'IPI entre CPU, c'est l'ordonnanceur (une tâche réveillée à priorité égale passe derrière toutes les tâches prêtes).
- Deuxième essai rejeté : priorité +1 seulement du réveil epoll au prochain epoll (`--wake-boost`). La VM gèle aussi, avec ou sans SMP ; le serveur reste hors appel. Changer la priorité d'une tâche servie casse quelque chose dans `run_served` : à comprendre côté noyau avant de réessayer. Code retiré.
- Cause racine des 261-349 µs : dans un trou de 1 ms du serveur, aucun appel tracé ne passe ; un autre processus (probablement le client Battle.net en calcul FEX) garde le CPU jusqu'à la fin de son quantum. Exec réveille une tâche à priorité égale en queue de `TaskReady` (`rom/exec/signal.c`, `Enqueue` FIFO ; `arch/aarch64-apple/kernel/kernel_scheduler.c` : « the task waits its turn on the ready list like any other of its priority »). Linux (CFS) fait passer le serveur réveillé devant.
- Correctif proposé (aros-core, générique, à tester en VM d'abord) : une tâche qui sort d'une attente entre en tête de son groupe de priorité dans `TaskReady` et, si la tâche courante a déjà consommé une part de son quantum, la préempte (comme le wakeup preemption de CFS). Une tâche de calcul repasse derrière. Risque : famine des tâches de calcul si deux tâches se réveillent en boucle, à borner par le temps consommé.
