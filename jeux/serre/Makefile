# Le lecteur des maquettes serrées, sans aucune bibliothèque. Chaque jeu en garde une copie.
all: serre.wasm
	for j in renard village; do cp serre.js serre.wasm ../$$j/scene/; done
serre.wasm: serre.c
	clang --target=wasm32 -O3 -nostdlib -fno-builtin -Wl,--no-entry -Wl,-z,stack-size=8192 -Wl,--strip-all -o $@ $<
