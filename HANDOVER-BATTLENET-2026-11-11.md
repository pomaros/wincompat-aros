## Suite : verrou dormant intégré et essai client actif, 21:35 UTC

HEADwincompat45951d5. src/linux/host.c : acquisition atomique libre, sleepers sur
condition seulement en contention, compteur waiters+recheck+unlock SC pour éviter
réveil perdu. Premier task garde priorité et traite host_jobs en attendant; pas
remplacé par attente bloquante sur ownership. Préexistants dirty host/net préservés.

HOST w-served-lock-host3 PASS45k acquisitions/20priorités+job, ASan/UBSan,
mutant priorité rejeté. Native w-sleepgate-aros2 : service-wake1024, signals,
memfd-private35 PASS, exits0/joins/sockets0/NTSync0. Premier prototype sleepgate1
était plus lent sans contention et est abandonné. sleepgate2 old/new/old/new
65536appels :745144/787468/701893/670695us. Pas encore gain Battle.net établi.
Source/binaire receipt w-linux-host-sleepgate2/source-receipt.json.

LIVE VM70093/control70092 mêmeAPI39, session sleepgate-client1,
LinuxHost-sleepgate2, Qt vendeur restaurébb171aea, NTSyncON, mêmes traces CEF.
Runner READY, job1 helper agent-ipc-job32 --battle-debug1200 lancé. Main WinPID
non encore identifié : ne pas réutiliser312. Aux1 inspecteur modules soumis.
Observer600s handle51742 ACTIF, logs watcher450s handle36024 ACTIF.
Réinterroger ces handles/artefacts avant nouvelle action. Aucun stop/QUIT.
Échéances exactes dans lab/state.json; proxy9224 jusqu'à22:03UTC, VM23:00UTC.
Aucune installation. Le candidat doit prouver vraie interface et performance;
les tests de mécanisme ne qualifient pas Battle.net.

## Suite : comparaison Qt terminée, 21:31 UTC

HEADwincompat167db6d. cef-qt-handshake1 confirme DLL corrigée397f4542 dans le
processus Win312, mais reproduit CEF FATAL frame5,6 à21:30:09.036UTC.
Observer600s terminal CAPTURED_CEF_FATAL à487.741s. Qt seul ne résout pas le
problème. Captures12 main contexts toutes reprises, pas de thread suspendu.

Session TERMINÉE : aux3 termine312, helper220 exit24, QUIT2; final-host.log
confirme159 workers rejoints, sockets0, NTSync contexts/objects/waits0.
DLL Qt vendeurbb171aea restaurée après fermeture et readback SHA vérifié.
VM70093/control70092 seuls restent en activité avec proxy9224; mêmes échéances
VM23:00UTC/proxy22:03UTC. Aucune installation. Tous les handles d'essai de ce tour
sont terminés. État lab conserve session cef-qt-handshake1/job1/aux3 mais aucun
controller/client Wine actif. Artifacts w-qt-handshake1 et lab/cef-qt-handshake1.

Suite : verrou global served dans src/linux/host.c. Les handlers ordinaires
spin400 puis KrnSwitch tant qu'occupé; tester une admission dormante. Préserver
first_task_waits et le traitement host_jobs par le premier task pendant son
attente, sinon deadlock avec un handler qui lui délègue des I/O. Aucun changement
de ce verrou encore écrit. Voir NOTES pour limites pthread et protocole de tests.

## Suite : cef-handshake2 fermé proprement, 21:21 UTC

VM70093/control70092 restent actifs; noyauAPI39. Aucun client/controller Wine
actif après QUIT2 : final-host.log confirme177 workers rejoints, sockets0,
NTSync contexts/objects/active_waits0. État lab conserve session cef-handshake2,
aux7/job1 mais cette session est TERMINÉE. Proxy slots8 guest9224 toujours borné
par son ancienne échéance22:03UTC. VM échéance23:00UTC. Aucun téléchargement.

wincompat HEAD b91516d : corrige les points-virgules non protégés du lanceur et
ajoute noms/owner des threads au sampler. Traces CEF ciblées actives avec
--log-severity=verbose;--vmodule=frame_impl=1,frame_host_impl=1;--enable-logging=stderr.
Une frame5,5 a ACK, frame5,7 échoue. Pendant ses retries,32 captures de
CrBrowserMain (Win340/TID344) :24 PeekMessage,6 CallNextHookEx,2 ntdll+4c22c,
piles candidates Qt. Tous les139 contextes repris;1 lecture de pile échoue.
Ce sont des diagnostics intrusifs, pas des mesures de performance.
Voir NOTES.md et lab/cef-handshake2/handshake-result.json.

Suite proposée : A/B ciblé Qt corrigé avec même noyau/controller/traces, après
vérification de hash et readback. DLL encore vendeur bb171aea, aucune substitution
faite ce tour. Correctif existant qt-aros/tools/patch-vendor-qtcore.py.
Inspecteur thread-sample32-owner.exe installé C:\cef-probe; PID0 résout le
propriétaire du TID fourni. Tous les observers/inspecteurs de ce tour sont terminés.

## Suite : cut-client1 après timeout, 21:13 UTC

Observer terminal CAPTURED_CEF_FATAL à245.665s; auth probe terminal
NO_CONTENT_TARGET. VM70093/control70092 restent actifs, mêmes échéances.
Main Windows340/TID344 confirmé; aux3/Win1264 terminé0,55 threads inspectés et
repris. Aucun thread laissé suspendu. Rapports thread-sample-result.json et
sample-pending-{wine,host}.log dans lab/cut-client1. Notes et outil
win-thread-sample.c documentent la limite : relevés après crash, pas preuve du
blocage pré-timeout. Pas de changement de DLL ni de noyau ce tour.

## Continuation — 21:07 UTC: API39 integrated and running in Battle.net

Coreab5defea30 (parentaa18a45406) implements shared chunk metadata lifetime and
cut_memory API39. wincompatc9f9f10 replaces split_private data copies with that
API, preparing left/right state before removal and omitting peer suspension
for private cuts. Preexisting other dirty files/hunks are still untouched.
All new code committed locally; nothing pushed.

Native root storage has linked-view accounting under coordinator and atomic
storage refs for native frees. Root may detach/free its own physical pages
before peers; chunks/root descriptor freed only after all native frees finish.
Whole-domain teardown uses refs too. r_backing adds chunk_offset. New chunks
attached through any slice are counted at root. API cut preallocates one small
right descriptor and refuses live backing in the cut, leases, shared views and
publication. It preserves retained fault/code identities. LinuxHost decommits
only removed pages; on later refusal those removed pages remain holes, while
retained neighbours are intact (not full rollback of the removed interval).

Verified evidence:
- w-cut-storage-host2: allocation rollback and36 detach/free permutations PASS.
- w-cut-controller-host1:44 success/preallocation/decommit/cut cases PASS.
- w-linux-kernel-cut1: clean kernel build, actual boot slot0 sequence35 API39.
  Tool result still has historicalAPI32 label; guest logs prove39.
- w-linux-host-cut1: compiled, source-receipt.json; four old net.c brace warnings.
- w-cut-aros1/result.json: actual protected overlays4, memfd-private35,
  admission9 cases PASS; each process exits0 and workers/socket/NTSync retire.
- Same kernel/VM old1/new1/old2/new2 overlay comparison:18 samples percontroller;
  medians26542.5us old vs148.5us new. All marker/shared-coherence checks pass.
  New tests/linux/anon-overlay-bench.c reproduces it. This is component speed,
  NOT Battle.net speed/stability. Initial general admission64MiB slowed vsolder
  recorded run (~0.9s map/~0.85s unmap); same-kernel attribution still pending.

LIVE: VM70093/watchdog70094/control70092, control socket from lab/state.json.
Profile/lab unchanged w-bnet-tdstate. Session cut-client1, controllerLinuxHost-cut1,
vendor Qt/NTSyncON, job1 uses agent-ipc-job32.exe --battle-debug2700. Agent HTTP
ready6172ms; client CreateProcess6963ms. Windows main PID not identified yet.
No closure/QUIT issued. Do not reuse Win328 or336 from old sessions.
Bounds:
- deadline: 2026-11-11T23:00:32.549902+00:00
- client_deadline: 2026-11-11T21:48:29.807188+00:00
- runner_deadline: 2026-11-11T22:03:00.994162+00:00
- proxy_deadline: 2026-11-11T22:03:01.061243+00:00

Active tool handles, re-poll before assuming terminal:
- 92328: observe-bnet.py --seconds1800, last elapsed120.040,target0/probeerror1.
- 19024: probe-bnet-auth.py --wait300, outputdir
  cut-client1/auth-probe-1794431021802776000; no outcome yet.
- CPU sampler70795 and screenshot/HTTP query3542 have finished.

IMPORTANT observer wiring correction: new CefDebugProxy-slots8 was launched
with3600 but NO explicit port, so serial says ready9224. I had forwarded9226.
Corrected live QMP host19224 -> guest9224 and saved proxy_port9224 in state.
The FIRST roughly60s of discovery/probe errors are harness errors, not app
latency. The same observers continue (they use host19224). Subsequent direct
HTTP still timed out; screenshot startup-port-fixed.png actually viewed and
shows gray Workbench/tiny client window, not usable Battle.net yet. Prior
wake-fifo1 really used9226 per its serial; this correction is new-session only.

Actual client startup-host.log shows all observed private partial-unmap intervals
with0 pages copied and0 peers held. cpu-startup.txt independent200samples still
shows CPU0 kernel66/native26/guest8 percent; inspect fullCPU1 data too. Kernel
and controller locking/scheduling overhead remain candidates, not proven root.
A useful next investigation is global served big_lock: handlers spin400 then
KrnSwitch repeatedly while another handler owns the lock. First task must still
serve host_jobs while waiting, so blindly replacing ALL locks with a blocking
mutex can deadlock host_run. Consider sleeping regular handlers with a mutex,
first-task trylock+host_jobs and preserved first-task admission priority; test
service-wake/masked-signals/memfd/actualWine before performance claims. This is
only an investigated direction, no lock code changed this turn.

Current runtime has not passed UI or30min acceptance. No Diablo download.
Default bnet-lab.py session/client still selects old binaries unless explicitly
specified; retain controllerLinuxHost-cut1 and job helper for continuation.
Rollback slot1seq34 is FIFO249857c2; slot0old44c0b2 was replaced bycandidate39.
Source worktree w-wake-fifo-core retained while that rollback is selected.

## Continuation — 20:56 UTC: generic/space slicing implemented, native API next

Common core HEAD now contains the chunked-slicing mechanism (inspect git log).
KrnMappingObject gains chunk_offset. PageAt/ChunkMissing/AttachChunk honor it.
KrnMappingCutChunked supports drained prefix/suffix/middle/full cuts with shared
caller-owned metadata, retaining physical records and their generations.
AROSRestrictedRegionCut preserves reservation identity, checks real request
leases and publication state, updates region links and offset backing access.
The native allocator/API does NOT call it yet. No guest performance claim.

Tests: Build/w-chunked-cut-host3 DIAGNOSTIC_PASS20 semantic controls;
w-region-cut-host3 DIAGNOSTIC_PASS66 cases; w-cut-allocation-regression1 PASS.
Production code+tests/docs committed locally in aros-core; no push. The tests
include ASan/UBSan, retained byte/permission/identity checks, late missing-chunk
attachment through an offset view, hole reuse and peer lifetime. HOST only.
Core baseline before this was20193d830a. FIFO experiment source/build remains
separate; do not base the slicing candidate on the unproven FIFO revert.

Next integration details investigated (NOT implemented):
- RestrictedAllocation needs shared chunk-storage ownership. Initial reservation
  owns arrays/chunk allocations. A split adds a small descriptor sharing them.
  r_backing must add region.mapping.chunk_offset, as service backing_at does now.
- Keep root chunk_count/chunk_bytes/chunks_attached immutable/global even when
  its own view count shrinks. Count chunks attached through ANY slice at root.
- Separate live-view accounting under coordinator from storage-free references:
  detach subtracts per-view descriptor metadata; subtract root/chunk metadata
  only on last linked view. Physical frees outside coordinator can overlap,
  so an atomic final-storage reference must survive until all detached views
  finish freeing their own backing. A root view may retire before its peers.
  Domain teardown must obey the same lifetime without double-free.
- Preallocate right descriptor before publication; refuse without mutations on
  failure. RegionCut currently expects an ALREADY decommitted hole. LinuxHost
  must preallocate its own left/right state, decommit only the removed interval,
  then cut and retain neighbour bytes/protections. Handle failure explicitly.
- Expose a new versioned restricted API field only after ownership tests, then
  replace split_private copying for supported private reservations. Shared file
  overlays must retain current coherence; no eager private-copy substitution.
- Retained native fault/code identity must stay unchanged; the service helper
  now preserves it. New reservations in the removed hole get fresh identities.

VM17285/control17284/watchdog17286 still owned and confirmed alive this turn;
no Wine application or observer active, prior slowmap-job1 fully retired.
VM deadline22:32UTC, proxy9226 deadline21:22UTC. Kernel remainsFIFO249857c2
slot1seq34 with rollback44c0b2 slot0seq33. Do not infer source changes are deployed.
No active tool sessions left. Active goal incomplete. No Diablo download.

## Continuation — 20:49 UTC: clean warm retirement and measured mapping copies

Supersedes all live-state text below. VM17285/watchdog17286/control17284 are
still owned, profile/lab Build/w-bnet-tdstate, but Wine session slowmap-job1 has
fully retired:153 native workers joined, sockets0, NTSync all0 after QUIT2.
VM deadline22:32UTC; old proxy slots8 guest9226/host19224 deadline21:22UTC.
Kernel remains FIFO249857c2, slot1seq34 (unproven scheduler experiment), rollback
44c0b2 slot0seq33. No observer or diagnostic tool session left running.

New LinuxHost-slowmap1 built against wake-fifo API38, guest installed, build
receipt/source hashes in Build/w-linux-host-slowmap1. Four preexisting net.c
brace warnings only. Default build-linux-host.sh API37 is stale: explicitly
set API_INCLUDE. New bounded slow-map traces prove actual client Linux193
shared overlays copy large retained neighbours:4KiB overlay ->9728pages,
396581us,51 peers held;128KiB ->8906pages,385808us,41 peers. Full captures and
slow-mapping-evidence.json in slowmap-job1. This establishes copy amplification,
not a causal proof of the CEF timeout. Shared-file coherence must be preserved.

New agent-ipc-job32.exe starts Agent/client under an owned Windows job. Fixture
PASS descendants2/unrelated_alive1; actual client shutdown PASS job_stop1/error0
and clean153-worker retirement. helper-result.json and raw logs retained.
Default bnet-lab.py client still uses old helper; use explicit runner request
with new filename for further diagnostic runs. All helpers remain forced-stop
diagnostic launchers, unsuitable for a Diablo installation.

Next substantive performance work: chunked reservation slicing retaining backing
instead of split_private page-copy/re-reserve. Dense KrnMappingCut cannot handle
current chunked mappings. Need generic metadata operation, restricted-domain
API, LinuxHost use and actual protected-neighbour/shared/lease/failure tests.
Investigated possible shared metadata slices: page-index offset with refcounted
chunk storage could preserve page records/physical backing; but this is only
a design candidate. Must handle per-view teardown and global metadata accounting,
retained native fault/code identities, empty-chunk attachment at slice edges,
preallocation/rollback and concurrent leases. No slicing code changed yet.

Prior step5ef62c4 integrates only bounded mapping diagnostic + evidence. The
helper integration follows; inspect current HEAD/status. Existing unrelated
host/net tracing and AROS/window/docs changes remain untouched and uncommitted.
No download, no publication, active goal still not achieved.

## Continuation — 20:44 UTC: actual CEF timeout reproduced on FIFO

Supersedes the live-state paragraphs below. Owned VM17285/watchdog17286/control17284
is still running session wake-fifo1, profile/lab Build/w-bnet-tdstate. Kernel
FIFO249857c2, slot1 seq34; rollback diagnostic44c0b2 slot0 seq33. Vendor Qt,
LinuxHost-savepages1, NTSyncON. Main client job1 remains; renderer already fatal.
No process stop or QUIT issued in this continuation. Main Windows PID not yet
verified. Do not reuse a prior session PID. VM/client/runner/proxy deadlines are
in lab/state.json (client21:18UTC, VM22:32UTC). Proxy slots8 guest9226.

Observer and auth probe have FINISHED, no tool session to resume. Observer
CAPTURED_CEF_FATAL305.803s; probe NO_CONTENT_TARGET. Connection retry fatal
20:38:16.039; screenshot fatal-current.png viewed, full-window spinner. Crash
records refreshed. FIFO does not fix it. Browser/renderer handshake timeout is
established; its underlying stall and relationship to earlier auth1500ms timeout
remain unresolved. See newest NOTES entry.

Aux slot1 job-rundown32.exe PASS descendants2/unrelated_alive1, runner exit0.
Uncommitted tests/linux/win-agent-ipc.c job-tree change is compiled, not deployed.
New win-job-rundown.c/doc/README change remain uncommitted. Full helper launch
and worker/socket/NTSync retirement still need qualification; fixture alone is
not enough. Keep runner available to deal with orphan WineDbg before QUIT.
Previous session proved QUIT can strand WineDbg/controller after main-only stop.
No Diablo download. Preserve other preexisting source changes.

## Continuation — auth bridge diagnosis, 20:17 UTC

Goal remains active: stable/fast Battle.net before Diablo download. No download.
wincompat HEAD7937948 adds tools/probe-bnet-auth.py (HOST checks pass; actual
probe NO_CONTENT_TARGET). Prior fd27874 records twice-reproduced1500ms
getAuthToken timeout. Full protocol/source observations are in the newest NOTES.
Static vendor JS lives only in private run artifacts, never committed.

Live session is authbridge1, not ipi-client1. Same QEMU13408, control13407,
watchdog13409, profile/lab w-bnet-tdstate. Kernel44c0b2f0ea diagnostic slot0seq33,
LinuxHost-savepages1, vendor Qt, NTSyncON, message tracesOFF. Runner job1.
Proxy slots8 moved to guest9227 ->host19224. No observer process left running.
The app is loading an account challenge; screenshot auth-continuation.png.
Do not assume an email code is required until the actual page is readable.
Do not infer a hang from a DevTools timeout: independent QMP capture works.

ipi-client1 job1 ended at its bound EXIT23. Job2 failed CEF frame retry at
20:10:02.439. Crash evidence captured before exact verified WinPID1380 stop.
Runner job2 EXIT24, QUIT3;174workers joined, zero sockets and NTSync.
Fresh Wine authbridge1 launched in the SAME VM after verified retirement.
Current WinPID has NOT been identified; do not reuse1380.

Timing bounds (UTC):
- deadline: 2026-11-11T20:24:52.582670+00:00
- client_deadline: 2026-11-11T20:20:56.273493+00:00
- proxy_deadline: 2026-11-11T20:21:28.808342+00:00
- runner_deadline: 2026-11-11T21:11:41.640428+00:00

Next: inspect current login target/framebuffer. Once an authenticated content
webview exists, run probe-bnet-auth.py with a discovery bound fitting remaining
client/proxy/VM time. It sends one genuine auth request, never stores token,
and does NOT alter app timeout. Results distinguish connect/send/reply; source/
target only correlation (no vendor request ID). If login needs human input,
ask only once with actual evidence and continue independent core work.
Before VM watchdog deadline, close client/runner and verify retirement, then
flush/down. Current runner next primary job2 for QUIT after job1 EXIT. Prior
helper force-kills Agent on exit; warm cleanup remains an unresolved risk.

# Mise à jour — 11 novembre, diagnostic noyau et IPI

John demande explicitement d'évaluer la gestion des pages ET la communication
entre CPU. Autorisation autonome maintenue ; aucun téléchargement Diablo.

## Résultats nouveaux vérifiés

- Core69420dc82a : même benchmark AROS à froid, munmap64Mio5,886s →0,206s,
  mmap0,336s. Neuf mesures +4 overlays protégés +35 contrôles memfd passent.
  Avec admissionbbb1, opérations map/unmap~0,54s contre~12s sur52f2439.
- retirement-client1 :25 échantillons jusqu'à720,119s, zéro fatal CEF/protocole
  capturé ; navigation Diablo shell/Install visible à5,043s, puis contenu Oops
  persistant malgré Reload. **APPLICATION_NOT_READY**, pas30min qualifiées.
  Arrêt volontaire observer (son KeyboardInterrupt n'est pas un crash client).
  Fenêtre disparue mais processus non retiré après attente bornée ; capture
  indépendante puis TERMINATE348, EXIT24, QUIT2,191workers rejoints, zéro
  socket/NTSync. Ne pas confondre fenêtre fermée et processus terminé.
- L'API temps CPU par tâche renvoie explicitement zéro en SMP : confirmé source
  +219 tâches à delta0. Pas preuve d'inactivité. Outil LabTaskSnapshot enrichi,
  `time_fields_valid` vérifie format seulement et support annoncé non vérifié.
  Build/w-lab-task-time3 a tourné ; il évite les queries UP sous verrou.
- Noyau diagnostic44c0b2f0ea +testsHOST20193d830a, buildw-linux-kernel-ipistats2,
  démarré slot0seq33 sans fallback, SHA45631e24b6c2417cfe17a30295bf1926abd1f1424134cce4f8b3ffa85c05d4bb.
  Rollback69420dc slot1seq32 intact. Compteurs à0x17e000640 (marqueur série).
- IPI mesurées via QMP indépendant : repos10s=10timer ; fixtures mémoire15s=
  147067 total/147043mémoire ; vrai client15s=254431total/149696mémoire/
  104727autres/8timer ; autre fenêtre15s=44929total/40710mémoire/4217autres.
  Sources brutes Build/w-ipi-{idle1,memory1,client-start1,client-load1}.
  Les classes peuvent se chevaucher ; pas de verdict perte d'IPI, pas de temps
  CPU déduit de ces compteurs. `other` n'est pas encore détaillé par signal/hook.
- Tests mémoire passent aussi sur noyau instrumenté (logs ipistats-* dans
  Build/w-mapping-admission-aros1). Les barrières/livraison IPI sont inchangées.

## Travail restant ciblé

1. Le bénéfice d'une vraie découpe mémoire est étayé : split_private recopie
   encore des milliers de pages ; KrnMappingCut refuse m->chunks et l'API
   native n'expose aucun split. **Pas encore implémenté**. Exigences dans
   docs/BATTLENET.md : garder identité physique/protections, préparer métadonnées
   avant publication, échec non destructif, fautes anciennes/refcounts testés.
   Une primitive split-à-la-frontière, purement métadonnées, pourrait simplifier
   l'intégration : deux splits isolent le morceau à libérer normalement.
   Ne pas copier de code Linux/XNU ; références d'architecture seulement.
2. Le trafic mémoire domine les deux fenêtres mesurées (59%,91%). Examiner
   regroupement des protections/libérations et restaurations RW déjà correctes
   dans freepages.c/setprotection.c, sans casser les alias des autres domaines.
   Les doublons déjà en attente ne justifient pas à eux seuls une coalescence.
3. Détailler les autres notifications si nécessaire. CPU accounting SMP manque,
   mais ne pas transformer le travail en audit général sans lien Battle.net.
4. Toujours statfs/fstatfs factices à remplacer avant installation100Go.

## VM / essai courant

Session `ipi-client1`, LinuxHost-savepages1, Qt fournisseur, message6 tracesOFF,
proxyCefDebugProxy-slots8 port9226→19224. Observer1800s sessionexec46039 en cours,
à consulter (démarrage ~19:26UTC). Client2100s, VM3600s, aucune installation.
Le lecteur `tools/measure-kernel-ipi.py --kernel-build Build/w-linux-kernel-ipistats2
--out ABS_FRESH --seconds 15` valide receipt/boot et lit les compteurs.
État exact à cette mise à jour :

```json
{
  "qemu": 13408,
  "watchdog": 13409,
  "control_pid": 13407,
  "control": "/Volumes/AROSWORK/aros-project/Build/w-bnet-tdstate/lab/control-1794425092/control.sock",
  "deadline": 1794428692.58267,
  "session": "ipi-client1",
  "job": 1,
  "proxy": true,
  "aux": 0,
  "runner_deadline": 1794428763.741042,
  "client_deadline": 1794427267.9594,
  "proxy_deadline": 1794427533.811938,
  "controller": "LinuxHost-savepages1",
  "expected_mode": {
    "served": 1,
    "smp": 1,
    "native_io": 1,
    "audit": 0
  },
  "expected_ntsync": 1,
  "proxy_port": 9226,
  "trace_denied": false,
  "trace_messages": false,
  "proxy_binary": "CefDebugProxy-slots8"
}
```

Toutes modifications de ce lot intégrées localement ; pas de push. Dirty ancien
préservé. Les sections ci-dessous sont historiques, leurs VM sont arrêtées.

---

# Mise à jour — 11 novembre, 19:09 UTC

Priorité : Battle.net stable/rapide ; aucune installation de Diablo IV.

- `bbb1faa34b` a démarré et passé les mesures mémoire AROS à froid. Même ELF,
  même LinuxHost-savepages1 : mmap64Mio médian6,205s →0,334s ; munmap reste5,9s.
  Résultats Build/w-mapping-admission-aros1, neuf mesures correctes sur chaque
  noyau, quatre overlays protégés et35 contrôles memfd réussis. Comparaison
  runtime inclut d910065f0c ; benchmark HOST isole l'index d'admission.
- **Le vrai client admission-client1 échoue** : FATAL frame_impl.cc666 après
  250,298s (frame25769803783 connection retry failed). L'observation30min s'est
  arrêtée sur cet échec. Qt fournisseur vérifié dans WinPID324, donc cet échec
  ne dépend pas du patch Qt. Rapports crash1–3, captures et profils CPU sauvés.
  Les erreurs socket0x273f existent aussi sur savepages1 ; pas une preuve de
  nouvelle cause. Le captureur réseau n'a reçu que4 événements de ressources
  locales avant les timeouts : insuffisant pour exclure un problème HTTP.
- Fermeture normale sans réponse, puis arrêt ciblé WinPID324, clientexit24,
  QUIT2,176 workers rejoints et zéro socket/NTSync, puis arrêt VM propre.
- `aros-core 69420dc82a` retire deux scans de liste lors du détachement mémoire,
  avec liens entrants maintenus pour allocations natives et régions d'espace.
  Tests HOST extraction/adapter passent (retrait arbitraire, doublon, survivants,
  réutilisation). Build/w-linux-kernel-retirement1 compilé et installé slot1
  séquence32, SHA3cd45dfca51fab9f12311a4c523a0bafeba69674b675c62852742dfd6936e8a1.
  **Démarrage/mesure en cours**, non qualifié. Rollbackbbb slot0 séquence31 intact.
  La référence52 est conservée dans install/before-GEN1.BND du build admission1.
- `wincompat-aros HEAD 0dc9306`, `aros-core HEAD69420dc82a`; aucun push.
  Dirty préexistant inchangé, Qt fournisseur restauré. Anciennes VM/proxys arrêtés.

Reprise immédiate : consulter lab/state.json pour la VM qui démarre ; session
exec89982 attend up. Ensuite, avec BNET_PROFILE et BNET_LAB habituels :
`python3 /Volumes/AROSWORK/aros-project/Build/w-mapping-admission-aros1/run-retirement.py`
exécute le même benchmark et les deux régressions, enregistre les entrées.
Puis décider d'un nouvel essai client d'après les mesures. Ne pas comparer un
noyau froid à l'ancien noyau chargé comme si seul le patch expliquait le gain.

Les sections suivantes sont historiques et leurs VM ne sont plus actives.

---

# Reprise — 11 novembre, 18:42 UTC

Priorité inchangée : Battle.net stable et rapide, aucune installation de Diablo IV.
Aucun push. Les modifications préexistantes de traces HTTP/fichiers restent non commitées.

## Résultats vérifiés

- `wincompat-aros 3d3b919` ferme explicitement les workers et bibliothèques du
  contrôleur. Après le vrai client (`queue-hook1`), 177 workers rejoints,
  zéro socket suivi et zéro objet/contexte/attente NTSync ; tâches natives
  217 → 38, compteurs graphiques 33/22/10 → 32/21/9. `hook-stages1` rejoint
  182 workers. Les clients se ferment normalement, code0. Ce correctif ne
  démontre pas un gain de vitesse.
- `wincompat-aros 1a480a8` corrige une perte de données des pages anonymes
  conservées autour d'un remplacement MAP_FIXED par un fichier mémoire.
  Le même ELF `anon-overlay` perdait32640 octets avec PROT_NONE et avec
  write-only sous LinuxHost-cleanexit2 ; LinuxHost-savepages1 passe les4 cas.
  Régression memfd-private35/35 et16 échecs de sauvegarde injectés sur HOST
  passent. Aucune erreur précise de Battle.net n'est encore attribuée à ce bug.
  Preuves : Build/w-anon-overlay1, w-anon-overlay-host2, w-linux-host-savepages1.
- Les hooks ne désignent pas Qt comme coupable : Wine effectue3 RPC dans le
  hook (start, next, finish). Le diagnostic message6 les sépare : ils dominent
  plusieurs intervalles. Source Wine2069fce0, queue wine-aros f64642a/0012,
  binaire SHA a7fb854b094f3eb206c110936fe97663b6bab39a7358fcb172501127a16318bc.
- Le contrôleur recopie290070 pages (~1,1Go) sur un intervalle de10s pour
  reconstruire des réservations partiellement remplacées,2848ms dans ce chemin.
  Les34,371s d'attente cumulée du verrou concernent plusieurs appelants et
  ne s'additionnent pas au temps mural. Une découpe de réservation préservant
  les pages physiques serait préférable. KrnMappingCut existe mais refuse
  les objets chunked employés ici. Aucune modification de cette API commencée.
- L'optimisation noyau d910065f0c (TLBI par VA) est testée mais ne démontre
  aucun gain : le redémarrage du noyau de référence récupère les mêmes temps.
  Ne pas attribuer l'amélioration après reboot à cette modification.

## VM active

Profil Build/w-bnet-tdstate/profile, labo Build/w-bnet-tdstate/lab.
QEMU80974, watchdog80975, contrôleur hôte80973, arrêt automatique19:19:38UTC.
Noyau référence52f2439f63, slot1 séquence30, SHA a1fba8aa63e959297099794cc5cb3795b62aff2c81217eb82ba788c65b12bb20.
Proxy9225 vers19224 expire vers19:06:53UTC. Ne pas appeler proxy() par défaut9224.
Session `savepages1`, contrôleur LinuxHost-savepages1, NTSync actif, musl sigmask
corrigé, Qt fournisseur conservé. message6 installé mais traces désactivées.
Client demandé1200s ; observer600s en cours (session exec51762). Consulter
state.json pour les bornes exactes. Ne pas qualifier ce lancement avant son résultat.
Aucune installation/download Diablo déclenchée.

## Suite ciblée

1. Contrôler le vrai client savepages1 et son observation ; garder preuves de
   tout fatal/protocole/timeout avant fermeture.
2. Concevoir la découpe de réservations chunked sans recopier les pages, avec
   propriété des pages, générations des fautes et reprise sur erreur testées.
   Le correctif1a480a8 préserve la sauvegarde ; les échecs APRÈS destruction
   de la réservation ne sont pas transactionnels et demandent ce travail.
3. Avant installation : remplacer statfs/fstatfs factices (64Go/32Go) par la
   capacité réelle, vérifier reprise et diagnostic stockage. Pas encore modifié.
4. Agent2123, stabilité30min, FPS et clavier français restent non qualifiés.

---

# Passation Battle.net sur AROS — 11 novembre 2026, midi (Claude)

Objectif : fenêtre principale connectée en moins de 2 min depuis la VM éteinte, 30 min de stabilité à 30 images/s ou plus, clavier français correct, boucle d'essai de moins de 3 min, rapport automatique de plantage. Méthode : comparer avec D4Mac sur le Mac.

## Où on en est

| Mesure | Avant la nuit | Maintenant |
|---|---|---|
| DevTools (VM éteinte → Chromium prêt) | ~31-38 s | 33-45 s |
| Page de connexion | 220-270 s | **72-86 s** les bons lancements, 205 s quand l'Agent recharge |
| Fenêtre principale connectée | non mesurée | non mesurée (la connexion demande un code e-mail) |
| 30 min, 30 images/s, clavier FR | non fait | non fait |
| Boucle d'essai | 4-5 min | 4-5 min |
| Appel système vide au banc | 1,35 µs | 1,35 µs |

Configuration de mesure : `LinuxHost-http1 --no-audit --smp --served --native-io` (ou `-trace1`, sans traces = même code que mode5) et le noyau de labo `w-linux-kernel-wake1`, installé en slot 0, séquence 21.

## Commits locaux (rien n'est poussé)

- wincompat-aros
  - `e8e82f6` : epoll round-robin.
  - `0ecadf5` : fichiers servis sur le thread appelant (`--native-io`, dosio.c).
  - `632b262` : EINTR quand un signal est en attente avant de dormir (corrige le blocage ntsync de l'Agent).
  - `9bd61d6` : modes chmod conservés, removexattr/fadvise comme Linux.
  - `021a4f6` : trace µs avec codes de requête du serveur Wine, réveils tardifs (`[LXEND]`), `--trace-exe2`, `--trace-pid`.
- aros-core
  - `152fb9ba5b` : `IDLE_POLL_US` 2000.
  - `022ec3e163` : une tâche restreinte réveillée passe devant les tâches prêtes de sa priorité. **Effet pas encore prouvé**, voir plus bas.

Non commité dans wincompat-aros (mes modifications) :
- `src/linux/host.c` : budget de trace porté à 3 M, chemins affichés pour unlink et rename.
- `src/linux/net.c` : `--trace-http` couvre toutes les adresses (première ligne de la requête seulement) ; les envois partiels et les EAGAIN sont journalisés.

`docs/*`, `src/aros/*` et `when john is back.md` contiennent aussi des modifications d'autres sessions : commiter par chemin.

## Ce qui a fait progresser

1. **Magasin CASC de l'Agent abîmé**, cause du HTTP 408 et de la mise à jour à chaque démarrage.
   - Les anciens bugs chmod et xattr l'avaient corrompu.
   - Je l'ai remplacé par la copie du Mac (même build, 5,4 Mo). La page de connexion est passée de ~250 s à 72-86 s.
   - Script : `scratchpad/reseed.sh NOM`. L'ancien magasin part dans `VMWORK0:bnet-agent-backups/NOM`.
2. **Régression de ma part, corrigée** : le lanceur `cef-session-root15` reconstruit pour `CEF_SESSION_WINEDEBUG` empêchait le client de démarrer. L'ancien est remis en place ; le cassé est gardé sous `cef-session-root15-wdbg`.
3. **Copies d'expérience hors du dossier de l'Agent.** Les `data-before-*` sont dans `VMWORK0:bnet-agent-backups/`. L'Agent les parcourait à chaque démarrage.

## Diagnostics établis

- **Coût des requêtes au serveur Wine.**
  - Le vérificateur de droits de l'Agent envoie environ 30 000 requêtes au serveur Wine : `create_file`, `get_security_object`, `close_handle`, `set_security_object` et `get_object_name`.
  - Le serveur traite chacune en quelques µs.
  - Il reprend pourtant la main en moyenne **261 µs** après son réveil epoll, et **349 µs** sur un seul CPU. Cela fait environ 9-10 s par lancement.
- **Cause : l'ordonnanceur.** Une tâche réveillée à priorité égale se range derrière toutes les tâches prêtes. Pendant les trous, un processus non tracé garde le CPU jusqu'à la fin de son quantum, probablement le client en calcul FEX.
- **Trois essais de priorité ratés.**
  - Le serveur Wine à +1 en permanence.
  - Le serveur à +1 seulement du réveil jusqu'au prochain epoll.
  - Ces deux réglages via `SetTaskPri` gèlent la VM, avec ou sans SMP. Le code est retiré.
  - Troisième essai : la file « réveillé en tête », dans le noyau (`022ec3e163`). Elle démarre bien, mais son gain n'est pas encore mesuré, parce que les essais ont été pollués par le magasin de nouveau abîmé.
- **Le magasin se ré-abîme et l'Agent redemande l'archive**, une plage de `.../c8/56/c856402f...` de 254 Mo, de façon intermittente.
  - Certains lancements la demandent, d'autres non (httpA1 : aucune demande, page à 78 s).
  - Quand l'Agent la demande, le téléchargement dure environ 45 s et finit souvent en 408.
  - Après l'extraction, l'Agent laisse ses 6 fichiers dans `data/.extract/`. Sur le Mac, ce dossier disparaît.
  - Correction : cette trace de 740 000 appels ne suivait que l'Agent. Wine délègue les renommages à wineserver ; leur absence ne permet donc pas de conclure à un abandon de l'Agent ni d'exclure un refus d'AROS. La trace tous processus `fsdiag-nosync1` montre des remplacements réussis de product.db.
  - Lien probable avec « Permissions check failure (2123) ».

## Erreurs et pièges à connaître

- `tools/launch-loop.sh` fait `pkill -f qemu-system-aarch64` et tue **toute** VM QEMU. La VM du labo s'appelle `product-check`.
- Les gels et les arrêts forcés de la VM pendant que l'Agent écrit abîment son magasin. Après un gel, relancer `reseed.sh`.
- `build-linux-host.sh` doit recevoir `API_INCLUDE=Build/w-linux-kernel-served4/api-include`, sinon la compilation échoue sur `run_served`.
- `build-restricted-domain-kernel.py` exige des arbres git propres. Il ne recompile que `kernel.resource` : une modification d'exec n'y entre pas.
- Ajouter un champ en tête de `struct thread` gèle la VM : le code suppose que `next` est le premier champ.
- `bnet-lab.py run` ne renvoie pas la sortie standard. Rediriger vers `VMWORK0:fichier`, puis faire `get`.

## En cours au moment de la passation

Trois lancements tracés `httpB1-3` (tâche de fond `b3svvwizv`). Ils mesurent la variance de la page de connexion et comptent, pour chaque lancement, les demandes de l'archive `c856` et les envois bloqués.

## Pistes, par ordre

1. **Pourquoi l'Agent n'installe pas ses fichiers extraits.**
   - Comparer son journal avec celui du Mac après « Patch Results ».
   - Chercher, dans la trace `trF1` (`Build/w-bnet-lab/trF1/host.log`), les appels qui suivent l'écriture de `.extract`. Ce sont probablement des vérifications par stat, droits ou hachage qui échouent, à rapprocher de l'erreur 2123.
   - Tant que ce n'est pas réglé, l'Agent garde un état instable.
2. **Gain du noyau `022ec3e163`.** Avec un magasin propre, mesurer la latence de réveil du serveur (`--trace-exe Agent.exe --trace-pid 103`, script awk dans `when john is back.md`). La comparer aux 261 µs d'avant. Garder le noyau s'il gagne, sinon le retirer.
3. **Si le 408 réapparaît**, lire les lignes `[LXHTTP]` : envoi partiel ou EAGAIN sur la requête `c856`.
4. **Boucle d'essai sous 3 min.** Ne pas éteindre la VM entre deux essais. Relancer seulement la session Wine, ou partir d'un instantané, en restaurant le magasin à chaque fois.
5. **Fenêtre principale connectée.** Il faut que tu fasses la vérification du code e-mail une fois. Ensuite : la séance de 30 min, la mesure des images par seconde et le clavier français (`KEYMAP`).
6. **Leviers plus lourds**, déjà notés : cache de code FEX, TSO matériel, rendez-vous sans IPI sur protect, ASID.


## Suite du 11 novembre : connexion et installation Diablo IV

- John a saisi le code e-mail dans la VM de diagnostic. Battle.net a affiché la page principale connectée et le bouton Installer de Diablo IV. L’Agent a terminé sa propre mise à jour ; le scénario ancien « six fichiers extraits, jamais installés » ne se reproduit pas dans cette séance.
- Profil isolé : `Build/w-bnet-agent-diff/profile`, labo `Build/w-bnet-agent-diff/lab`. Toutes les commandes utilisent `BNET_PROFILE` et `BNET_LAB`. Le profil original `w-linux-launch` est conservé.
- Les tests du même PE i386 `file-permissions32-v2.exe` sur Wine D4Mac et AROS passent : ACL explicite, lecture seule, écriture, flush, renommage, relecture et suppression. L’héritage Everyone est identique sur les deux (001200a9, umask) ; ce n’est pas une preuve d’échec AROS. Résultats dans `w-bnet-agent-diff/permissions/mac32-v2.log` et `lab/baseline/permissions-v2.log`.
- Le contenu Chromium a rencontré un FATAL `frame_impl.cc(666) connection retry failed` après trois timeouts. `crash-1.txt` à `crash-3.txt` représentent le même crash relayé, pas trois incidents indépendants. Le processus principal et l’installateur sont restés utilisables.
- L’installateur demandait 181,00 Go avec High-Resolution Assets. En décochant cette option, il demande 97,40 Go. Le disque externe AROSWORK est en APFS ; pas de pilote APFS dans cette configuration AROS.
- Battle.net quitté via son menu Exit, résultat 0 ; runner quitté par QUIT. Volume vidé par le protocole WineDev avant arrêt QEMU. Image authentifiée de 32 Gio conservée sous `profile/runtime/System-32g-authenticated.img`.
- Nouveau WORK de 128 Gio créé dans un fichier sparse sur le disque externe : 17 791 chemins copiés, fichiers .reg/.config/.db comparés par SHA-256, préfixe de démarrage préservé. Première tentative de boot refusée car le WORK.mount du ramdisk de boot bornait encore à 32 Gio. La géométrie du ramdisk a été mise à jour avec `install-lab-kernel.py w-bnet-storage128 --work-gib 128 --keep-kernel` (slot 1, séquence 22). Le noyau est resté identique pour isoler cette validation stockage. AROS démarre et Info voit 128,0 Gio dont 123,7 libres.
- Relance en cours : séance `storage128`, contrôleur `LinuxHost-http1 --no-audit --smp --served --native-io --trace-http`, client 3600 s, VM 14400 s. Attention : le runner termine ses enfants après une heure ; ne pas laisser une installation longue sans traitement de cette borne.
- Mesure CPU en page principale : 72–75 % des échantillons au noyau, notamment parcours des listes dans r_memory et AROSRestrictedSpaceFaultIdentity. Correctif core local `e468e47af0` réutilise l’index de mappings existant. Tests hôte allocation et espace passent, noyau `Build/w-linux-kernel-index1` lié avec équivalence de baseline vérifiée, PAS ENCORE EXÉCUTÉ. Ne pas annoncer un gain runtime.
- Mémoire annoncée à Battle.net : 4 Go, car `/proc/meminfo` et sysinfo sont codés en dur dans LinuxHost ; la configuration QEMU réserve 15 Gio. Ne pas simplement remplacer par 15 : vérifier le budget réellement accessible aux domaines restreints.
- Autre limite à vérifier avant gros fichiers : dosio.c utilise Seek/SetFileSize avec LONG signé et refuse les offsets >= 2 Gio ; le volume FAT32 limite aussi la taille par fichier. Ne pas en déduire un échec Diablo sans vérifier les fichiers CASC réels.
- Commit wincompat local `0fcfc20` : isolation/verrouillage des outils, aucune terminaison globale de QEMU, agrandissement offline du WORK, géométrie de boot, comparaison Win32 des permissions. Les modifications initiales host.c/net.c et autres fichiers restent non commitées, préservées. Rien poussé.

### Relance sur 128 Gio

La session `storage128` retrouve le compte connecté mais l’interface reste très lente. Le même FATAL Chromium connection retry failed est survenu (renderer Windows 752, Linux 302). Le POST initial /install fenris répond 201 après ~6 s ; la préparation du dialogue reste incomplète, aucun téléchargement Diablo n’a commencé. L’erreur 2123 est revenue pour la mise à jour de Battle.net, distincte de la demande Diablo. Après WM_CLOSE sans terminaison, le PID Windows 356 du client a été terminé via le runner (chemin exact confirmé dans runner-final.log), le wrapper a terminé avec code 24, puis le runner a confirmé QUIT. Volume flushé avant arrêt QEMU. Le noyau index1 va maintenant être testé ; l’installation n’est pas validée.

### Noyau index1 démarré

Le noyau `e468e47af0` est maintenant installé dans le slot 0 séquence 23 et effectivement sélectionné au boot (sans fallback), avec rollback slot 1 séquence 22. Séance active `kernel-index1`, QEMU PID 80370, mêmes profil/labo/contrôleur que ci-dessus. Wine, Agent et Battle.net se lancent ; le chargement automatique de connexion puis de la page principale a commencé. La mesure `cpu-loading.txt` (200 échantillons, 25 ms) ne retrouve plus les parcours r_memory/identity parmi les points chauds ; CPU 0 noyau 55 %, CPU 1 noyau 66 %, mais ce n’est PAS une comparaison temporelle à état identique et ne prouve pas encore un gain de lancement. Dernier DOM : interactive, texte vide, pas encore Installer. Aucun téléchargement Diablo commencé. Nouvelles preuves `lab/kernel-index1/`; ne pas confondre le démarrage du noyau avec la validation de l’installation. Commits locaux wincompat supplémentaires : `0fcfc20` outils/probe et `39073f2` documentation.

### Priorité stabilité avant installation (demande de John)

John demande de fiabiliser Battle.net avant le téléchargement. Sur `kernel-index1`, l’accueil puis la page Diablo affichent maintenant leurs images et textes. Une mesure unique de 5 secondes donne 303 callbacks requestAnimationFrame et 50 ticks de 100 ms ; lecture DevTools 0,08 s. Ceci mesure les callbacks du navigateur, PAS les images réellement présentées. Un timeout CEF à 12:17:42 UTC, aucun FATAL au démarrage de l’observation. La frappe physique de `azerty éèçàù` est relue exactement dans le filtre local des amis, puis effacée ; aucun message envoyé. `SetKeyboard f` avait renvoyé 20 (nom absent), la disposition était déjà française ; `SetKeyboard pc105_f` renvoie 0. Touches mortes, AltGr et raccourcis AZERTY restent à vérifier.

Surveillance de 30 minutes lancée par `Build/w-bnet-agent-diff/observe-stability.py` (session exec 93263), résultats sous `lab/kernel-index1/stability-30min/`. Premier échantillon : réponse 0,042 s, ready complete, visible, 0 FATAL, 1 timeout historique. Arrête l’observation si nouveau FATAL, deux lectures sans réponse ou changement de séance. Ne lance jamais d’installation. Vérifier `result.json` avant d’annoncer la stabilité validée ; à ce stade IN_PROGRESS. La borne d’une heure du runner reste en place.

### Résultat de la surveillance et contrôle après échec

`stability-30min/result.json` = FAIL_REPEATED_UNRESPONSIVE, 455,45 s, 16 échantillons. Dernières fréquences de callbacks : 55,71 Hz à 360 s puis 17,72 Hz à 390 s ; lectures expirées à 420 et 450 s, aucun nouveau FATAL enregistré. Le suivi s’est arrêté, il n’a pas couvert les 30 minutes. Le relais CefDebugProxy2 est lui-même borné à 1200 s : le protocole de surveillance de 30 minutes est mal dimensionné et doit être corrigé. Les premières expirations précèdent cette borne (observateur démarré à 12:22:21 UTC, client/proxy vers 12:12:56 UTC). Le runner a ensuite atteint sa borne d’une heure et quitté ; des processus enfants Battle.net/Agent et leur écran restent présents.

Relais relancé seul pour discriminer le problème actuel : /json/version répond en 18 ms et /json/list en 10 ms (4 cibles), tandis que Runtime.evaluate sur la première page dépasse 5 s. Le clic Accueil n’a pas changé la capture. L’Agent répond toujours à ses requêtes HTTP et le contrôle natif reste accessible. Cela situe le symptôme actuel côté interface/rendu ou communication avec cette page, pas un gel complet de la VM ; la cause précise reste non établie. Aucun téléchargement Diablo lancé. Ne pas annoncer la stabilité ni 60 FPS affichés.
