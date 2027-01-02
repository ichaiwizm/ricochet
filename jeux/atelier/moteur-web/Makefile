# Le moteur est celui du Convoi : simulation, lieu et son se compilent là-bas, une seule fois. Ici s'ajoute le pont de L'atelier.
CXX=em++
M=../../convoi/moteur-web
COMMUN=-O3 -DNDEBUG -msimd128 -msse4.2 -fwasm-exceptions -MMD -MP
CHEMINS=-I$(M) -I$(M)/calcul -I$(M)/noyau/include -I$(M)/son/include -I$(M)/episode/include -I$(M)/JoltPhysics
all: ../atelier/atelier.wasm
moteur:
	$(MAKE) -C $(M) CXX="$(CXX)"
.sortie/pont.o: pont.cpp | moteur
	@mkdir -p $(@D)
	$(CXX) -std=c++20 $(COMMUN) $(CHEMINS) -c $< -o $@
-include .sortie/pont.d
../atelier/atelier.wasm: .sortie/pont.o | moteur
	$(CXX) -O3 -fwasm-exceptions $< $$(find $(M)/.sortie -name '*.o' ! -path '$(M)/.sortie/pont.o' ! -path '$(M)/.sortie/calcul/Convoi.o') --no-entry -sMODULARIZE -sEXPORT_ES6 -sEXPORT_NAME=atelier -sENVIRONMENT=web,worker,node -sALLOW_MEMORY_GROWTH -sINITIAL_MEMORY=134217728 -sMAXIMUM_MEMORY=2147483648 -sSTACK_SIZE=8388608 -sFORCE_FILESYSTEM -sEXPORTED_RUNTIME_METHODS=FS,UTF8ToString,HEAPU8,HEAPF32,HEAPU32 -sEXPORTED_FUNCTIONS=_malloc,_free -sDYNAMIC_EXECUTION=0 -o ../atelier/atelier.mjs
.PHONY: all moteur
