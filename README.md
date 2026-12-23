# BenchNatif

Suite de benchmarks **100 % natifs** (sans Geekbench, sans dépendance lourde) pour évaluer un PC sous Linux : CPU, RAM, SSD NVMe, 7-Zip, iGPU (OpenGL/Vulkan).

## Contenu

- `src/bench.c` — CPU (hash entier, FMA AVX2 FP64, crible de 100 M) + bande passante mémoire (copie, triad)
- `src/randio.c` — IOPS 4K aléatoires en lecture/écriture `O_DIRECT` sur le disque
- `build.sh` — compile les binaires dans `bin/`
- `run_all.sh` — lance la passe complète, vérifie d'abord que la machine est au repos
- `results/` — résultats texte (`resultats_repos.txt`) et sorties brutes (`results/raw/`)

## Utilisation

```bash
./build.sh          # compile (fait automatiquement par run_all.sh si besoin)

./run_all.sh        # passe "PC au repos" (refuse si load > 0.8)
FORCE=1 ./run_all.sh  # passe même si la machine est chargée
```

Avant une passe propre : fermer navigateur, musique/vidéo, applications de chat, etc.

## Notes

- Le fichier de test disque (~1 Gio) est créé dans `$HOME/.cache/benchnatif_test_1g.bin` (modifiable via `BENCH_TESTFILE`) puis supprimé à la fin.
- `glxgears` / `vkcube` nécessitent une session graphique active (`DISPLAY=:0` par défaut).
- Les benchs `dd` et `randio` mesurent le disque qui héberge `$HOME` (NVMe en général).
- Résultats à venir : interface d'affichage (parsing de `resultats_repos.txt` / JSON).
