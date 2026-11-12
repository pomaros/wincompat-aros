# Battle.net sur AROS — handover du 12 novembre 2026

## Situation en une phrase

**Battle.net atteint la fenêtre connectée, mais il reste trop lent et produit
encore un timeout d’authentification de 1 500 ms. Il n’est pas prêt pour
l’installation de Diablo IV.** Les corrections CEF et Qt sont désormais
confirmées dans les processus exécutés. Une amélioration de `Signal()` dans
AROS vient de passer son contrôle SMP, mais son effet sur Battle.net n’a pas
encore été mesuré.

## État laissé à John

- VM du labo **arrêtée proprement**, serveur de contrôle arrêté.
- Aucun client Wine, observateur ou test du labo laissé en tâche de fond.
- **Aucun téléchargement de Diablo IV lancé.**
- Image, préfixe et futures données du jeu sur le disque externe
  `/Volumes/AROSWORK`. Les dernières traces sont sur le Mac interne.
- L’image conserve la génération **43, slot 0**, avec le nouvel `exec.library`.
  La génération **42, slot 1**, est le retour arrière conservé.
- Rien de poussé, aucune publication upstream. L’objectif global reste ouvert.

Le travail se fait dans `wincompat-aros`, `wine-aros` et `aros-core`.
`aros-apple-silicon` est un ancien dépôt d’intégration : ne pas y construire.
Le M1 physique reste hors de ce travail ; les essais concernent QEMU.

## Ce qui a réellement avancé

### 1. Arrêter de confondre les fichiers copiés avec le code exécuté

Après redémarrage, les DLL Qt et CEF étaient revenues aux originaux.
La cause de leur remplacement n’est pas établie. Une ancienne copie corrigée
sur disque ne prouve donc pas quel code tournait au moment du problème.
Certains essais précédents ne peuvent pas servir à qualifier ces corrections.

Wine applique maintenant les diagnostics **en mémoire, avant les initialisations
TLS et DLL**, après reconnaissance de la version et des instructions attendues.
Les fichiers fournisseurs restent d’origine. Des marqueurs du processus
indiquent explicitement la sélection ou le refus du correctif.

### 2. Dépendance circulaire entre l’allocateur CEF et le chargeur

Les piles EBP et le propriétaire du verrou ont montré une dépendance concrète :
le fil principal attendait le chargeur pendant un `GetModuleHandleW`, et le
propriétaire du chargeur attendait un verrou de l’allocateur CEF.
Le chemin Chromium108 résout paresseusement `DiscardVirtualMemory` sous ce
verrou d’allocateur.

Le diagnostic sélectionne avant initialisation le repli **MEM_RESET déjà présent
dans CEF**. Wine implémente lui-même `DiscardVirtualMemory` avec MEM_RESET.
On ne désactive ni les notifications DLL ni les verrous.

- Source/pin Chromium et correction source : dépôt local privé `cef-aros`.
- Adaptation de chargement : Wine Linux **0013**.
- Opt-in : `WINE_AROS_CEF_MEM_RESET=1`.
- Preuve dans les vrais processus : `[AROS_CEF] MEM_RESET selected ...`.
- Le contrôle HOST exécute le véritable sélecteur sur deux images relogées,
  vérifie les refus et la modification de quatre octets.

Cela prouve la sélection du repli. Cela ne prouve pas que tous les « Oops »
venaient de ce verrou ni que Battle.net est devenu stable.

### 3. Qt peut monopoliser le fil principal avec les minuteries

Avec Qt d’origine, des périodes de dix secondes passaient presque entièrement
dans `PeekMessage`, avec pratiquement uniquement des messages WM_TIMER.
Le correctif source dans `qt-aros` rend la main à la boucle externe lorsque
Qt retrouve une minuterie déjà traitée ou réservée à une boucle étrangère.

- Adaptation de chargement : Wine Linux **0014**.
- Opt-in : `WINE_AROS_QT_TIMER_YIELD=1`.
- Deux branchements reconnus ; huit octets de déplacement modifiés.
- Protection de page rétablie et cache d’instructions invalidé via Wine.
- Les erreurs de protection/invalidation font échouer l’initialisation.
- Preuve dans le vrai processus : `[AROS_QT] timer yield selected ...`.

Les contrôles HOST du sélecteur passent, y compris les erreurs NT injectées.
Dans le client, la boucle finit par traiter aussi des messages applicatifs et
des retours sans message : par exemple 911 appels, 469 vides, 127 minuteries et
315 messages applicatifs en 10,064 s. Elle passe encore **6,798 s** dans
PeekMessage, dont une part importante dans les hooks et les appels serveur.
Le changement de comportement est mesuré ; la rapidité recherchée n’est pas là.

## Dernier lancement Battle.net : échec, pas validation

Session `qt-cef-loader1`, QEMU74393, LinuxHost-frame2, NTSync activé,
noyau avec optimisation des protections de données, deux opt-ins activés.
Fil principal identifié : Windows PID336/TID340, CrBrowserMain.

- Les deux marqueurs de chargement sont présents.
- La capture initiale de 180 s ne compte que 14 changements de pixels et
  18 enregistrements Native. Le plus long intervalle inchangé, 136,881 s,
  comprend l’écran vide avant la fenêtre : **ce n’est pas la preuve d’un
  spinner figé pendant toute cette durée**.
- La fenêtre connectée finit par apparaître, avec son contenu encore en charge.
- Une capture ultérieure retrouve un **timeout auth/token de 1 500 ms** dans
  l’historique console. Une image CDN répond aussi 200 : la connectivité
  partielle n’annule pas l’erreur fonctionnelle.
- Aucun essai d’installation, aucun PASS de stabilité ou de rapidité.
- Arrêt vérifié : wrapper220 exit24, QUIT2, **179 travailleurs rejoints**,
  bibliothèques fermées, sockets et NTSync à zéro.

L’essai CEF seul précédent avait déjà échoué : spinner inchangé 56,316 s.
Il n’y a aucune raison d’attendre 35 minutes lorsqu’une telle erreur apparaît.
Pour ce diagnostic, dix minutes suffisent ; le test de longue durée viendra
après la correction des défauts visibles.

## Noyau / communication entre CPU

### Protections de pages

Le noyau installé conserve d999b350fd. Une lecture des compteurs, avec leur
adresse BSS réellement relogée, montre sur 45,103 s : **98 868 vérifications,
98 863 rendez-vous évités**. Le mécanisme s’exécute réellement.
Cela n’est pas une mesure A/B de gain pour Battle.net.

Il reste beaucoup d’interruptions hors rendez-vous mémoire : dans cette même
fenêtre, le CPU1 demande 97 289 notifications « other ». Le profil indépendant
voit beaucoup de GIC/noyau et peu de temps dans le code invité. La classe
« other » ne suffit pas à attribuer toutes ces interruptions à une fonction.

Attention : kernel.resource est un ELF **relogeable**. La BSS n’a pas la même
base de chargement que le texte. Une première lecture « base texte + symbole
BSS » était invalide et a été classée comme telle. Les compteurs valides ont
été retrouvés en décodant les instructions MOVZ/MOVK relogées.

### `Signal()` : correction testée juste avant ce handover

AROS envoyait un callback par IPI à une tâche distante déjà RUN même lorsqu’elle
n’avait aucune exception à traiter. Le commit **aros-core ff1c712c14** publie
toujours les bits sous le verrou de la tâche, puis abandonne l’entrée IPI inutile
dans ce cas. `Wait()` vérifie ces bits et publie son état sous le même verrou.
Les vrais réveils et les exceptions conservent leur chemin distant.

Résultats :

- Fonction Signal et callback réels sous ASan/UBSan : PASS ; les trois variantes
  volontairement fautives échouent.
- Recompilation isolée : le signal.o de référence et exec.library reconstruit
  reproduisent les sections/relocations de la référence SDK. Seul signal.o est
  remplacé dans la version candidate.
- `smpsigrace` sur la référence : **137 PASS, 0 FAIL, 0 INVALID** ; son CLI a
  disparu après la fin. Le wrapper asynchrone n’a pas conservé son code retour.
- Même binaire sur la version candidate : **137 PASS, 0 FAIL, 0 INVALID**,
  **command_rc=0**, commande terminée en 29,798 s.
- Deux CPU : réveils distants, Signal contre RemTask distant, et rafales de
  signaux pendant la sortie autonome des tâches. La phase d’épuisement des
  pools qui exige trois CPU n’est pas exercée.
- Boot candidat sans fallback ; contrôles SMP, x18/FPSIMD, W^X et récupération
  des pages passent aussi.

**Pas encore de lancement Battle.net avec ce nouvel exec.library.** On ne sait
donc pas encore quelle fraction des interruptions il supprime dans le client,
ni son gain de vitesse. Les durées des deux contrôles ne sont pas un benchmark
contrôlé de performance.

## Où je galère et ce qui reste incertain

- Plusieurs défauts se superposent : Qt, CEF, hooks Wine, coût des services
  et du noyau, puis délais d’authentification des pages. Corriger un mécanisme
  ne valide pas le produit entier.
- Les anciennes modifications de DLL sur disque pouvaient disparaître.
  Les marqueurs de chargement corrigent ce défaut de méthode.
- DevTools peut répondre très tard ou réinitialiser sa connexion. Une erreur
  d’observation ne prouve ni un gel de la VM ni la fin d’un processus.
- Une trace antérieure suggère une arrivée tardive du message auth dans le
  navigateur racine, mais sans identifiant de requête et sans horloges calibrées
  elle ne prouve pas une latence exacte. L’observateur dispose désormais de
  paires de timestamps pour cette calibration ; il reste à exploiter une
  capture réussie sur la bonne transition.
- Des piles initiales montrent des lectures de fichiers. Le contrôle suivant
  n’en a capturé aucune sur 16 échantillons. **Pas de preuve que l’I/O fichier
  domine le blocage**, donc pas de cache négatif ajouté au hasard.
- Les diagnostics perturbent aussi l’exécution. Une requête de recette de
  compilation a régénéré des dépendances SDK ; aucun binaire SDK n’a changé.
  Ne pas faire de compilation pendant une mesure A/B de rapidité.
- Les imports/réparations de l’Agent et son ancien « Permissions check failure
  (2123) » ne sont pas expliqués définitivement. La disparition de certains
  symptômes après import du magasin Mac n’en est pas une résolution complète.

## Identités et preuves à conserver

Profil : `/Volumes/AROSWORK/aros-project/Build/w-bnet-tdstate/profile`.
Labo : `/Volumes/AROSWORK/aros-project/Build/w-bnet-tdstate/lab`.
Disque : `profile/runtime/System.img` ; ne pas le modifier pendant son utilisation.

| Élément | Identité |
|---|---|
| Génération sélectionnée au dernier boot | 43, slot0, aucun fallback |
| Bundle43 | d9f279a0d9bb7cf60593121e7dc0a7693e4335f1cda768496886940ab93024b0 |
| Retour arrière | génération42, slot1, bundle444132c17022f23217315b5187f2d72aecb50f4f1d17c7656a0f46690714dda4 |
| Kernel conservé | 9450d09999fe78d879d96592f58311b93dfe37179b5caf0f4a1279b84b44a092 |
| Exec candidat | 7dc0109efd7ebbc591ae5d490855e79d6aba7eae9a1833ded2d0b434df86c638 |
| Exec de référence | a63312e147d1e1f518d404250b8c6c5d25790d721dfe340f741f483316009c01 |
| ntdll i386 combiné, présent dans WORK | c947dc1220c5061b84924cd2c6961acd7e1df0ad77b6ecf032cbb01fb43fb800 |

Les journaux internes du Mac sont sous
`/Users/jkn/Library/Logs/AROS/BattleNet/` :

- `qt-cef-loader1/` : chargement, affichage, piles, captures réseau, verdict
  fonctionnel en échec et arrêt propre.
- `signal-running-ipi1/` : référence, boot candidat, verdict SMP, code retour
  et `closed.json` prouvant l’arrêt de QEMU63790 et du contrôle63789.
- `auth-route-reload2/` : éléments de l’ancienne corrélation auth, à interpréter
  avec les limites d’horloge et d’identité indiquées plus haut.

Recettes et reçus sous `Build/` : `w-wine-cef-reset1`, `w-wine-qt-cef1`,
`w-signal-running-ipi1`, `w-bnet-signal-running1` et `w-bnet-noop-restored1`.
Le worktree Wine `Build/w-wine-cef-reset-src` conserve la source37b511e1
utilisée pour construire ; ses deux modifications sont exportées dans la queue.

Commits de cette reprise :

- wincompat-aros : 9a26657, e06b3c6, puis le présent handover/journal.
- wine-aros : 79df8af, 7bd4f4d ; patches Linux0013/0014.
- aros-core : ff1c712c14.
- cef-aros : 2f96d1d et d3968c4, dépôt local privé sans origin.

Les modifications anciennes non commitées de `host.c`, `net.c`, IPv6,
WineProcess, surfaces/fenêtres et de certains documents ont été conservées.
**Ne pas faire `git add -A` ni les attribuer à cette reprise.**

## Prochaine étape recommandée

1. Faire un lancement Battle.net avec exec candidat43, le même contrôleur,
   NTSync et les deux sélecteurs. Capturer le premier chargement et l’erreur,
   pas seulement un reload réussi. Arrêter le diagnostic dès qu’il explique
   le défaut ; aucune attente de 35 minutes.
2. Mesurer les deltas IPI et les temps serveur/hooks. Comparer au même état
   logiciel avec exec de référence si nécessaire. Garder l’optimisation de pages
   constante pour isoler ce changement.
3. Si le délai auth subsiste, capturer le routage racine/produit avec horloges
   calibrées. Identifier la portion réellement en retard avant de modifier
   les délais ou de développer un autre mécanisme.
4. Une fois démarrage, navigation Home/Diablo et rechargements fiables et rapides,
   préparer l’installation externe avec traces de reprise/erreur et durées de
   supervision réellement suffisantes. Le test FAT a validé une écriture de
   3 GiB+1 MiB ; la limite FAT par fichier de 4 GiB−1 reste à intégrer au plan.

Variables de reprise, depuis `wincompat-aros` :

```sh
export BNET_PROFILE=/Volumes/AROSWORK/aros-project/Build/w-bnet-tdstate/profile
export BNET_LAB=/Volumes/AROSWORK/aros-project/Build/w-bnet-tdstate/lab
python3 tools/bnet-lab.py up 21600
```

L’API Python `session` doit recevoir `controller='LinuxHost-frame2'`,
`cef_mem_reset=True`, `qt_timer_yield=True`, et éventuellement
`trace_messages=True`. Vérifier READY avant de juger le lancement ; demander
le client et le relais dans leurs vraies bornes. L’API accepte par exemple
`client(2700)` et `proxy(2700, 'CefDebugProxy-slots8', 9238)` sur cette VM neuve.
Les bornes du runner restent 3 600 s : changer un timestamp d’état ne les étend pas.

Ne pas répéter les hausses de priorité qui avaient gelé la VM. Ne pas tuer tous
les QEMU du Mac. En cas de gel, conserver les registres/piles et les identités
exactes par QMP/RSP avant tout redémarrage. Ne pas installer Diablo tant que
le client et l’observation ne sont pas prêts.
