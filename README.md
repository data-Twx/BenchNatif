# BenchNatif

**Le benchmarker 100 % natif pour PC sous Linux.** Pas de Geekbench, pas de framework, pas de dépendance lourde : soit on utilise un outil système natif, soit on écrit le test nous-mêmes en **C** et on le compile localement.

## Philosophie : natif d'abord, code maison ensuite

Le principe est simple : **rien ne s'installe, rien ne s'embarque**.

- Si le système fournit déjà un outil natif fiable pour mesurer ce qu'on veut, on l'utilise tel quel :
  - `dd` (coreutils) pour le débit séquentiel du disque,
  - `7z` (p7zip) pour un score CPU de compression/décompression,
  - `glxgears` (Mesa) et `vkcube` (Vulkan) pour l'iGPU,
  - `sensors` (lm-sensors) pour les températures.
- Pour tout ce que ces outils ne couvrent pas — ou couvrent mal — **on code le benchmark nous-mêmes en C**, compilé avec `gcc` et optimisé pour la machine :
  - `src/bench.c` : hash entier (mono/multi-thread), FMA AVX2 FP64 (GFLOPS), crible de nombres premiers, bande passante mémoire (copie, triad),
  - `src/randio.c` : IOPS 4K aléatoires en lecture/écriture `O_DIRECT` sur le disque.
- Le tout est orchestré par un simple script bash (`run_all.sh`) qui compile si besoin, vérifie que la machine est au repos, lance les tests, garde le meilleur score sur 3 passes et produit un rapport texte lisible.

Pourquoi ce choix ? Pour la **transparence** (chaque chiffre vient d'une commande ou d'un source lisible), la **légèreté** (aucun runtime, aucun téléchargement, aucun service), la **reproductibilité** (même script sur n'importe quel PC Linux) et le **contrôle** (on sait exactement quoi et comment c'est mesuré). Les chiffres ne sont donc pas comparables aux scores Geekbench publics, mais ils sont parfaits pour suivre l'évolution d'une machine, comparer deux configurations ou diagnostiquer un goulot d'étranglement.

## Ce que ça mesure

| Domaine | Test | Outil |
|---|---|---|
| CPU | Hash entier (Gops/s) mono-thread et tous les cœurs | `bin/bench` (C maison) |
| CPU | FP64 AVX2 FMA (GFLOPS) mono-thread et tous les cœurs | `bin/bench` (C maison) |
| CPU | Crible d'Eratosthène : nombres premiers < 100 M | `bin/bench` (C maison) |
| CPU | Compression / décompression 7-Zip (MIPS) | `7z b` (natif) |
| RAM | Copie et triad STREAM-like (GB/s) | `bin/bench` (C maison) |
| SSD NVMe | Séquentiel lecture/écriture 1 Gio `O_DIRECT` | `dd` (natif) |
| SSD NVMe | IOPS 4K aléatoires lecture/écriture QD1 | `bin/randio` (C maison) |
| GPU | OpenGL (glxgears) et Vulkan (vkcube) | `glxgears`, `vkcube` (natif) |
| Machine | Température CPU/GPU et conso (PPT) | `sensors` (natif) |

## Contenu du dépôt

- `src/bench.c` — benchmarks CPU + RAM écrits en C (AVX2/FMA, OpenMP).
- `src/randio.c` — IOPS 4K aléatoires `O_DIRECT` écrits en C.
- `build.sh` — compile les deux binaires dans `bin/`.
- `run_all.sh` — lance la passe complète « PC au repos » et génère le rapport.
- `results/` — résultats texte (`resultats_repos.txt`) et sorties brutes (`results/raw/`).
- `AGENTS.md` — notes pour les futures sessions d'agents sur ce dépôt.

## Prérequis

- Linux x86-64 avec **AVX2 + FMA** (pour `bench.c`), `gcc` et `python3` (agrégation des scores).
- Facultatif mais recommandé : `7z`, `glxgears`, `vkcube`, `sensors` — s'ils manquent, l'étape correspondante est simplement ignorée.
- Session graphique active pour les tests GPU (`DISPLAY=:0` par défaut).
- Aucun `sudo`, aucun compte, aucun accès réseau nécessaire pour bencher.

## Utilisation

```bash
./build.sh            # compile (fait automatiquement par run_all.sh si besoin)
./run_all.sh          # passe "PC au repos" (refuse si load 1 min > 0.8)
FORCE=1 ./run_all.sh  # passe même si la machine est chargée
```

Avant une passe propre : fermer navigateur, musique/vidéo, applications de chat, etc. Le script affiche la charge et les processus > 3 % CPU, puis s'arrête si la machine n'est pas assez au repos.

Les résultats sont écrits dans `results/resultats_repos.txt` (et les 3 passes CPU/RAM brutes dans `results/raw/_run*.txt`).

## Notes et limites

- Le fichier de test disque (~1 Gio) est créé dans `$HOME/.cache/benchnatif_test_1g.bin` (modifiable via `BENCH_TESTFILE`) puis supprimé à la fin — jamais dans `/tmp` (tmpfs). Il mesure donc le disque qui héberge `$HOME`.
- Chaque score CPU/RAM retenu est le **meilleur des 3 passes** (le minimum pour le crible, où plus bas est mieux).
- Les tests GPU (`glxgears`, `vkcube`) sont des indicateurs ludiques de fluidité, pas des benchmarks 3D complets.
- `randio` travaille en QD1 (une requête à la fois, 4 K) : les IOPS reflètent surtout la latence du disque.
- Une interface d'affichage des résultats est prévue (parsing du rapport texte ou d'un JSON généré).
