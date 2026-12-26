#!/bin/sh
# build.sh OUT : builds compare_forge in OUT from a copy of the engine whose shuffled libraries are put in
# alphabetical order, as ForgeTraces.java does, so that both engines draw the same cards afterwards.
set -e
here=$(cd "$(dirname "$0")" && pwd)
engine=$(cd "$here/../.." && pwd)
mkdir -p "$1/src" "$1/obj"
cd "$1"
for f in "$engine"/*.cpp "$engine"/*.h; do
    n=$(basename "$f")
    [ "$n" = main.cpp ] && continue
    if [ "$n" = zones.cpp ]; then
        sed 's|^    engine_rng::shuffle(library, b.rng);|&\n    std::sort(library.begin(), library.end(), [](const card_instance\& x, const card_instance\& y) { return x.source->card_name > y.source->card_name; });|' "$f" > src/$n.new
        grep -q 'x.source->card_name > y' src/$n.new
    elif [ "$n" = game_actions.h ]; then   # list more of the ways to pay, choose and arrange
        sed 's/cost_card_sets = 16;/cost_card_sets = 300;/; s/ card_sets = 64;/ card_sets = 500;/; s/look_sets = 64;/look_sets = 1500;/; s/cost_variants = 96;/cost_variants = 400;/; s/target_sets = 96;/target_sets = 400;/; s/divisions = 128;/divisions = 400;/; s/damage_sets = 96;/damage_sets = 400;/; s/ordered_card_sets = 128;/ordered_card_sets = 800;/' "$f" > src/$n.new
    else cp "$f" src/$n.new; fi
    if cmp -s src/$n.new src/$n; then rm src/$n.new; else mv src/$n.new src/$n; changed=1; case $n in *.h) rm -f obj/*.o;; esac; rm -f obj/$n.o; fi
done
cp "$here/compare_forge.cpp" src/
[ -f sqlite3.o ] || gcc -O2 -c "$engine/sqlite3.c" -o sqlite3.o
for f in src/*.cpp; do n=$(basename $f); [ -f obj/$n.o ] && [ "$n" != compare_forge.cpp ] || echo $f; done |
    xargs -P 20 -I{} sh -c 'g++ -std=c++17 -O2 -Isrc -c {} -o obj/$(basename {}).o'
g++ -O2 -Wl,--stack,268435456 -o compare_forge.exe obj/*.o sqlite3.o
