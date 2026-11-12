<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 John Knipper -->

# Handover Battle.net / AROS — 10 novembre 2026

## Objectif et verdict

**Objectif demandé : afficher un Battle.net fonctionnel sous AROS/QEMU et permettre à John de se connecter lui-même à son compte.** Le mot de passe et les codes MFA restent saisis par John. Le lancement de Diablo IV est un objectif ultérieur, pas un résultat obtenu.

**Objectif non atteint.** L'installation a été franchie et le vrai formulaire de connexion a été affiché. Une session précédente a accepté une saisie de test par le clavier QEMU. La dernière session présente toutefois un blocage réel : John ne peut rien saisir dans le formulaire. Ce blocage a été reproduit et investigué ; aucun correctif de cette dernière panne n'a encore été validé.

L'avancement est substantiel sur l'infrastructure et le démarrage, mais la session de connexion n'est pas suffisamment fiable pour être déclarée utilisable. Les contrôles structurels du formulaire ne suffisent pas à valider son fonctionnement.

## État vérifié au moment de ce handover

Contrôle effectué le 10 novembre, vers 00 h 07, heure de Berlin :

- `/Volumes/AROSWORK` n'est pas monté. Le lien `/Users/jkn/Source/aros-project/Build` pointe vers ce volume absent.
- Les artefacts mentionnés ci-dessous sont donc **inaccessibles à cet instant**, et non considérés comme supprimés. Les résultats détaillés sont rapportés d'après les observations conservées dans la conversation ; ils devront être relus sur disque après remontage.
- QEMU **PID 16062** existe encore, avec **PPID 1**, depuis environ 22 heures. Il référence l'image et les sockets situés sur AROSWORK. L'existence de ce processus ne prouve ni la santé de l'invité ni l'accessibilité du disque.
- Le courtier de contrôle hôte **PID 1122** existe encore. Son socket est également sous `Build` et n'est pas accessible par son chemin actuel.
- Le lancement QEMU avait une borne prévue de 12 heures. Cette borne n'est manifestement pas une garantie de fermeture effective : le parent superviseur a disparu et QEMU est resté vivant. C'est un problème de supervision à corriger.
- Aucun redémarrage, arrêt de QEMU, remontage ou accès en écriture à l'image n'a été effectué pour rédiger ce document.

**La première action de reprise est une vérification du stockage et de la session existante, pas un nouveau lancement.** Ne pas démarrer une seconde VM sur cette image ni utiliser mtools en écriture tant que son propriétaire est encore vivant.

## Architecture utilisée

La pile réutilise Wine Linux AArch64 et musl, exécutés dans les domaines restreints d'AROS. Le contrôleur natif `LinuxHost` fournit la personnalité Linux : mémoire, fichiers, sockets, synchronisation et autres appels système. Les exécutables Windows x86 passent par WoW64 et FEX. Un pilote Wine dans win32u relie les fenêtres et les entrées à Intuition.

Cela permet de réutiliser les bibliothèques Windows de Wine et le véritable CEF livré avec Battle.net, plutôt que réimplémenter toute l'API Windows méthode par méthode. Les difficultés se situent surtout aux frontières : mémoire partagée, synchronisation, IPC, fichiers ouverts, démarrage des services et rendu.

Sources canoniques :

- `wincompat-aros` : contrôleur LinuxHost, intégration et contrôles indépendants.
- `aros-core` : noyau commun et API des domaines restreints.
- `wine-aros` : file de correctifs privée de Wine.
- `qt-aros` : correctif Qt et outil de diagnostic pour le binaire fournisseur.
- `pomaros-native/CLAUDE.md` : règles communes et routage. `aros-apple-silicon` est un checkout retiré, pas un lieu de développement.

## Résultats obtenus avant le dernier blocage

Les réparations ont permis de dépasser l'ancien échec de l'installeur à 25 %, de lancer le client installé Battle.net 17986 et d'afficher son formulaire réel de connexion.

Les travaux récents comprennent notamment :

| Domaine | Résultat et limite |
| --- | --- |
| Mémoire | Correction d'une course de faute de page sur mémoire anonyme déjà engagée par un autre thread. Contrôles de copie de section ARM64 et x86 : 16 vérifications chacun, sans échec dans le démarrage Root15. Ce n'est pas une qualification générale de toute la mémoire partagée CEF. |
| Fichiers | Stat d'un fichier ouvert et conservation du backing d'une cible remplacée encore ouverte, y compris ses projections mémoire. Contrôles ciblés passés ; toutes les variantes de remplacement atomique ne sont pas qualifiées. |
| IPC | Petit contrôle Windows de pipe nommé entre processus passé, avec complétions asynchrones et vérification des données. Contrôle RPC local ARM64 avec marshalling généré passé. Cela ne prouve pas tous les protocoles internes de CEF. |
| Services | Contrôle isolé de création, interrogation et suppression d'un service passé, avec lancement explicite du gestionnaire. Le démarrage normal d'un préfixe Wine neuf reste problématique. |
| Noyau | Correction de l'admission de l'opération de rafraîchissement de l'indice de nettoyage des domaines orphelins. Noyau réellement démarré à froid et octets chargés vérifiés dans Root15. |
| Qt | Une boucle de traitement de minuteries empêchait la progression des événements Qt. Correctif source conservé ; diagnostic binaire correspondant appliqué au Qt5Core.dll fournisseur exact. Ce n'est pas une distribution Qt reconstruite depuis les sources. |

La session **Root14** avait accepté le texte de test `arosa` via QMP, puis son effacement. Un clic sur Continuer avec le champ vide avait produit `USERNAME_REQUIRED`. Preuve : `Build/w-lazyretry-qt1/login-evidence.json`. Cela valide ce parcours précis dans cette ancienne session ; **cela ne valide pas Root15 ni une authentification réelle**.

## Dernier blocage : ce qui est réellement établi

Dernière session connue : **Root15**, vrai client Windows **PID 352 / thread principal 356**, processus Linux **201**, renderer Linux **329**. Ces identités sont historiques et devront être revérifiées.

Le signalement de John — « je ne peux rien saisir dans le champ » — a été confirmé par les contrôles suivants :

1. Le champ est présent, modifiable, activé, avec des dimensions valides. Son centre n'est pas recouvert par un autre élément selon le hit-test DOM. Les métriques de polices testées sont valides.
2. Les événements souris/clavier QMP arrivent à AROS, puis sont lus par le pilote Wine.
3. Wine remet les messages de flèche droite `WM_KEYDOWN` et `WM_KEYUP` au thread principal de Battle.net, avec la fenêtre Chromium comme destination. Le hook clavier observé renvoie zéro. Qt n'exclut pas les entrées utilisateur dans les drapeaux observés (`0x24`) ; sa file d'entrées différées est vide.
4. Les messages passent aussi par le dispatch WoW64 `NtUserMessageCall`. Une première trace ne regardait que `NtUserDispatchMessage`, ce qui avait donné une localisation trop précoce de la perte. Cette interprétation a été corrigée.
5. Les événements clavier/souris n'atteignent pas les observateurs de la page, même lorsqu'ils sont envoyés directement par le protocole DevTools. Un événement JavaScript synthétique vérifie que l'observateur fonctionne.
6. Dans un **champ temporaire vide créé pour le diagnostic**, le clavier QEMU n'insère pas la lettre de test `a`. La commande Chromium `Input.insertText` y insère bien cette lettre. Le champ temporaire a ensuite été supprimé. Aucun champ de compte ou de mot de passe n'a été lu.
7. Une minuterie JavaScript fonctionne, mais un callback `requestAnimationFrame` reste en attente pendant plus d'une minute, malgré `document.visibilityState === 'visible'`.
8. `cef_do_message_loop_work` continue d'être appelé : 100 lectures de son import ont été observées en environ 7,6 secondes sous débogueur. C'est une preuve de progression, pas une mesure de performance sans instrumentation.

**Interprétation actuelle :** le blocage dépasse la simple livraison des touches par AROS/Wine. Le chemin des événements CEF et la progression des images sont affectés. Un problème de composition/rendu ou de notifications entre threads est une piste sérieuse, **pas une cause démontrée**. Les piles observées montrent des attentes ; elles ne prouvent pas à elles seules un deadlock.

Essais sans rétablissement constaté : changement de fenêtre puis retour, focus DOM, retour au premier plan, `window.focus()`, activation des entrées DevTools, redimensionnement temporaire puis restauration, émulation du focus maintenue pendant un contrôle d'animation, rechargement de la page avec cache. Les modifications temporaires de métriques et de focus ont été annulées.

Un outil natif a exporté uniquement les catégories d'erreurs Chromium, sans leur corps : 41 erreurs, limitées à `network_change_notifier_win.cc(143)` et `tcp_socket_win.cc(282)`. Aucune erreur graphique fatale n'a été trouvée par ce filtre. Cela n'exclut pas un défaut graphique silencieux.

## Petit navigateur de test : état exact à la coupure

Pour isoler CEF du réseau, de l'Agent et de Qt, un contrôle local a été préparé avec le même CEF installé. Sa page vérifie la saisie connue `aros`, les clics et la progression de 32 images d'animation.

Le contrôle utilise un LinuxHost distinct et un registre Wine privé. Son lecteur C: donne accès aux ressources Windows déjà installées ; ses sorties sont des journaux de test dédiés. Aucun formulaire de compte n'est ouvert par ce contrôle. Le superviseur possède une borne de 600 secondes et retire les processus de son propre espace de PID. CEF possède également une borne après initialisation.

| Essai | Résultat connu |
| --- | --- |
| Component1, lanceur Windows x86 avec mode bootstrap Wine | Échec pendant l'initialisation Wine, avant CEF ; débordement de pile rapporté. Nettoyage terminé. |
| Component2, parent Windows ARM64 puis enfant CEF x86, même mode bootstrap | Les 12 polices sont chargées et le parent ARM64 fonctionne. L'enfant x86 échoue encore avant CEF. Nettoyage et synchronisations vidées vérifiés. Le code de sortie enfant zéro observé **ne constitue pas un succès** : les marqueurs CEF manquent et une erreur d'initialisation est présente. |
| Component3, parent ARM64 et recherche normale des DLL installées, sans `WINEBOOTSTRAPMODE` | **Lancement envoyé juste avant l'interruption. Résultat non récupéré.** Il faut lire ses journaux avant toute répétition. |

La comparaison avec un mode de composition simplifié, par exemple sans composition sur un thread séparé, a été envisagée mais **n'a pas été exécutée**. Aucun résultat favorable ne doit lui être attribué.

## Lenteur : acquis et incertitudes

- La copie de mémoire lors des créations de processus Wine/FEX a été un coût majeur, parfois de l'ordre d'une à deux minutes. Des travaux de copie sur écriture existent, mais il ne faut pas supposer que tous les chemins coûteux sont corrigés.
- Le défaut de nettoyage des domaines provoquait des parcours inutiles. Le microcontrôle sans travail est passé d'environ une seconde à 3–4 ms pour 16 000 opérations. Un contrôle concurrent de 65 000 appels getpid est passé d'environ 47 à 20 secondes. **Ce ne sont pas des facteurs d'accélération mesurés de Battle.net.**
- Wine et LinuxHost sont volontairement limités à un CPU dans cette configuration ; le fonctionnement SMP de cette pile n'est pas qualifié. QEMU dispose néanmoins de deux CPU et de 15 Gio de mémoire.
- Le démarrage normal des services Wine et des préfixes neufs reste lent ou défaillant.
- Des erreurs réseau existent, mais la panne de saisie et d'animation se reproduit dans des contrôles locaux de la page. Attendre le réseau ne suffit donc pas à expliquer la situation.
- Une interface dont les animations ne progressent plus est un blocage à diagnostiquer, pas seulement un chargement auquel accorder davantage de temps.

## Références de reprise

Commits relus sur les checkouts lors de ce handover :

- `wincompat-aros` HEAD **0c5d8be** ; travaux récents **4a75879**, **dbe3fda**, **1925a3a**, **89d2b4a**.
- `aros-core` HEAD **5ba7617161**.
- `wine-aros` HEAD **7c77b76**.

Identités de la dernière cohorte qualifiée au démarrage, à revérifier avant réutilisation :

- LinuxHost : `Build/w-linux-host-heldstat3/LinuxHost`, SHA256 `a79d55f94419f917d0e80b2394118fa8a41dab6b44c2ad0832194eef77c26d99`.
- Noyau froid : `Build/w-linux-kernel-reapgate1/kernel-candidate.resource`, SHA256 `287170802f0fb4f1899d88b4a7a9572d49351eacb1911622cd44e1fbb02d8bc6`.
- Qt5Core fournisseur corrigé : SHA256 `397f45420b92471b1a19aa51aa5a9be813c8fe7838949f63ca54e18ee59685ee`. L'updater a déjà restauré le fichier fournisseur sur disque tout en laissant le module corrigé chargé. Vérifier le fichier avant chaque nouveau lancement ; ne pas remplacer un DLL chargé.
- Profil : `Build/w-linux-launch`, image `runtime/System.img`, QMP `qmp.sock`, GDB TCP **60463**.
- Courtier : `Build/w-linux-profile/control-recovery-20261107/control.sock`.

Artefacts principaux à relire une fois AROSWORK disponible :

- `Build/w-bnet-root15/result.json`, `kernel-cold-boot.json`, `client-modules1.json` : démarrage, modules et présence de la fenêtre.
- `Build/w-bnet-input1/result.json` : synthèse de la panne d'entrée et de rendu.
- Dans ce même dossier : `peek-success-arrow1.json`, `routing-arrow1.json`, `routing-mouse1.json`, `qt-flags-arrow2.json`, `probe-native-a.json`, `probe-cef-insert-a.json`, `frame-probe-read2.json`, `cef-work-rate.json`, `error-metadata1.log`.
- Les premières traces `peek-arrow1.json` et `peek-arrow-target1.json` sont marquées **INVALID_RETURN_TRACKING_DO_NOT_USE** : leur point de retour générique pouvait intercepter d'autres appels. Utiliser la trace du site de résultat positif.
- `Build/w-cef-input-component1/normal-launch.json`, `Session3.script`, sources des lanceurs et reçus de compilation.
- **Dans l'invité**, résultat encore à récupérer : `VMWORK0:cef-input-component3.log` et `VMWORK0:cef-input-component3-host.log`.
- `Build/w-bnet-memfdcow1/continuation.json` a été amendé pour signaler que John ne peut pas saisir son compte et que l'investigation a repris.

Les scripts historiques `lxsym.py` et plusieurs lecteurs GDB utilisent des chemins, adresses ou ancres de sessions anciennes. Les contrôleurs partagent le même ELF mais possèdent des relocations distinctes. **Ne pas attacher un lecteur au dernier symbole trouvé dans le journal sans identifier la cohorte visée.** Toujours retirer les points d'arrêt et reprendre l'invité en sortie, y compris sur erreur.

## Travail non commité et précautions

La dernière investigation a ajouté des diagnostics sous `Build`, sans correctif de production validé pour cette panne. Aucun push n'a été effectué pendant cette investigation.

Le checkout contient déjà ces modifications, qui ne doivent pas être absorbées ou écrasées par la reprise : `docs/DEVELOPMENT.md`, `docs/ROADMAP.md`, `src/aros/WineProcess.c`, `src/aros/native-surface.h`, `src/aros/native-window.h`, `tools/inspect-call-stack.py`, `when john is back.md`, et le fichier non suivi `tools/rsp-watch.py`. Ce handover est un nouveau fichier séparé.

## Priorités recommandées

1. Rétablir l'accès à AROSWORK ; vérifier QEMU, l'image, les transports et les propriétaires. Préserver les journaux avant récupération ou arrêt. Réparer la supervision qui a laissé survivre QEMU à sa borne.
2. Récupérer le résultat **Component3**. S'il échoue avant CEF, corriger une fois son environnement Windows/WoW64 et conserver un contrôle local reproductible. Ne pas confondre une panne du harnais avec celle du client.
3. Avec ce contrôle, comparer explicitement progression des images, saisie physique et fermetures propres. Localiser le défaut de composition/notifications, puis choisir une modification fondée sur la reproduction. Éviter une collection de drapeaux sans comparaison.
4. Revenir au vrai Battle.net avec les dépendances et le Qt vérifiés. Exiger une saisie réelle fonctionnelle, une réponse visible du formulaire et une session stable ; les booléens DOM seuls ne suffisent pas.
5. Demander ensuite à John de saisir son compte et son MFA, sans observer ces valeurs. Valider la connexion réelle avant de déclarer le goal atteint.

**Bilan honnête :** l'architecture réutilisée démarre désormais une application beaucoup plus complexe et plusieurs mécanismes critiques ont des contrôles indépendants. Le dernier travail a surtout amélioré la localisation de la panne, pas encore son comportement. Le défi immédiat est de transformer cette localisation en une reproduction CEF courte, puis en un correctif ou une configuration validée qui rende la connexion réellement utilisable.
