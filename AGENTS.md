# AGENTS.md — BenchNatif

Suite de benchmarks **100 % natifs** (C + bash, outils système : `dd`, `7z`, Mesa/Vulkan), sans framework ni dépendance lourde. Pas de tests automatisés. Commentaires, docs et sorties en **français**.

## Commandes

- `./build.sh` — compile `src/bench.c` → `bin/bench` (`gcc -O3 -march=native -ffast-math -fopenmp`) et `src/randio.c` → `bin/randio` (`gcc -O2`).
- `./run_all.sh` — passe complète « PC au repos » ; recompile seulement si un binaire manque ou que la source est plus récente. **Refuse de lancer si load 1 min > 0,8** → `FORCE=1 ./run_all.sh` pour outrepasser.
- Vérif rapide : `bash -n build.sh run_all.sh` puis `./build.sh`. Pas de lint/typecheck/formatter.
- `run_all.sh` lance `bin/bench` avec `OMP_NUM_THREADS=$(nproc)` (multi = tous les cœurs).

## Flux de `run_all.sh`

- Écrit la synthèse dans `results/resultats_repos.txt` et les passes brutes dans `results/raw/_run{1,2,3}.txt` (les deux sont gitignorés, comme `bin/`).
- CPU/RAM : 3 passes de `bin/bench`, garde le **meilleur** score (max, sauf `sieve_100M` = min), agrégé par un bloc Python3 embarqué.
- Disque : `dd` direct 1 Gio ×3 + `bin/randio` (5 s lecture / 5 s écriture, QD1, 4 K `O_DIRECT`).
- `7z`, `glxgears`, `vkcube`, `sensors` sont optionnels (skippés si absents) ; `python3` est requis.
- GPU : nécessite une session graphique active (`DISPLAY` par défaut `:0`), `vblank_mode=0` pour glxgears, `vkcube --present_mode 0`.
- Le contrôle « au repos » lit `/proc/loadavg` et `ps` (exclut `ps`/`awk`) ; `set -u` mais pas `set -e`.

## Pièges spécifiques

- **Fichier test disque** : jamais dans `/tmp` (tmpfs). Défaut `$HOME/.cache/benchnatif_test_1g.bin`, modifiable via `BENCH_TESTFILE`, supprimé par `trap EXIT`. Il mesure le disque qui héberge `$HOME`, pas forcément `/`.
- **Format de sortie de `bench.c`** : lignes `clé: nombre unité`. `run_all.sh` parse les préfixes `int_mix_`, `fp64_fma_`, `mem_copy_`, `mem_triad_` (suffixe `1t` = mono, sinon multi) et la clé exacte `sieve_100M`. Renommer une clé casse l'agrégation.
- **Chaînes FMA** : dans `fma_work`, chaque accumulateur a une valeur initiale distincte (`a+1`…`a+8`) pour empêcher GCC de fusionner les chaînes identiques (CSE) — sinon les GFLOPS multi-thread sont faux. Après modif, vérifier 8 `vfmadd` dans la boucle désassemblée.
- `bench.c` utilise des intrinsics AVX2/FMA (`immintrin.h`, `_mm256_fmadd_pd`) : **x86-64 AVX2+FMA uniquement**.
- `randio.c` exige `O_DIRECT` (buffer/offsets alignés 4 K) et appelle `fallocate` : pas de chemin tmpfs/overlay sans support.
- Contrainte utilisateur : **pas de Geekbench ni d'outil externe lourd**, tout doit rester natif ; ne pas supposer `sudo`.
- Interface d'affichage des résultats **pas encore développée** (prévue : parsing du texte ou JSON généré).
- Git : branche par défaut **`master`**, remote `origin` = `git@github.com:data-Twx/BenchNatif.git`, auth SSH via `~/.ssh/id_ed25519_github`.
