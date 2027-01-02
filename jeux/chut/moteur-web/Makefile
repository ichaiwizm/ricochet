# Compile les règles, la préparation de l'image et le son pour le navigateur.
CXX=em++
COMMUN=-std=c++20 -O3 -DNDEBUG -msimd128 -fwasm-exceptions -I. -Inoyau/include -Itraque -Itraque/include -Ison -Ison/include -Imoteur -MMD -MP
S=$(wildcard traque/*.cpp son/*.cpp) noyau/Json.cpp pont.cpp
O=$(S:%.cpp=.sortie/%.o)
all: ../chut/chut.wasm
.sortie/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) $(COMMUN) -c $< -o $@
-include $(O:.o=.d)
../chut/chut.wasm: $(O)
	$(CXX) -O3 -fwasm-exceptions $^ --no-entry -sMODULARIZE -sEXPORT_ES6 -sEXPORT_NAME=chut -sENVIRONMENT=web,worker,node -sALLOW_MEMORY_GROWTH -sINITIAL_MEMORY=33554432 -sSTACK_SIZE=2097152 -sFILESYSTEM=0 -sEXPORTED_RUNTIME_METHODS=UTF8ToString,stringToUTF8,lengthBytesUTF8,HEAPU8,HEAPF32,HEAPU32 -sEXPORTED_FUNCTIONS=_malloc,_free -sDYNAMIC_EXECUTION=0 -o ../chut/chut.mjs
