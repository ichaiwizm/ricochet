CXX=em++
CXXFLAGS=-std=c++20 -Imoteur -Inoyau/include -Iombres -Ison/include -fexceptions -O3 -msimd128 -MMD -MP
S=$(wildcard moteur/*.cpp moteur/escales/*.cpp noyau/*.cpp) visite.cpp
OBJ=$(S:.cpp=.o)
lecteur: $(OBJ)
	$(CXX) $(CXXFLAGS) $^ --no-entry -sMODULARIZE -sEXPORT_ES6 -sEXPORT_NAME=lieu -sENVIRONMENT=web,node -sALLOW_MEMORY_GROWTH -sINITIAL_MEMORY=64MB -sMAXIMUM_MEMORY=2GB -sSTACK_SIZE=1MB -sFILESYSTEM=1 -sEXPORTED_RUNTIME_METHODS=FS,UTF8ToString,HEAPU8,HEAPF32,HEAPF64 -sEXPORTED_FUNCTIONS=_malloc,_free -sDYNAMIC_EXECUTION=0 -o lecteur.mjs
	cp lecteur.mjs lecteur.wasm ../scene/
-include $(S:.cpp=.d)
