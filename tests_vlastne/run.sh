#!/bin/bash
cd "$(dirname "$0")/.." || exit 1
mkdir -p build
for f in src/*.c; do
    gcc -fPIC -Werror -Wall -Wextra -O2 -Isrc -Dmalloc=__forbidden_malloc -Dcalloc=__forbidden_calloc \
        -Drealloc=__forbidden_realloc -Dfree=__forbidden_free -c "$f" -o "build/$(basename "$f" .c).o" || exit 1
done
gcc -shared -o build/libos.so build/*.o || exit 1
gcc -Wall -Wextra -Isrc tests_vlastne/test.c -Lbuild -los -o build/moje_testy || exit 1
LD_LIBRARY_PATH=build ./build/moje_testy
