CXX=em++
CXXFLAGS=-std=c++20 -Imoteur -Inoyau/include -fexceptions -O3 -msimd128
S=visite.cpp noyau/Json.cpp
lecteur: $(S)
	$(CXX) $(CXXFLAGS) $^ --no-entry -sMODULARIZE -sEXPORT_ES6 -sEXPORT_NAME=lieu -sENVIRONMENT=web,node -sALLOW_MEMORY_GROWTH -sINITIAL_MEMORY=64MB -sMAXIMUM_MEMORY=2GB -sSTACK_SIZE=1MB -sFILESYSTEM=1 -sEXPORTED_FUNCTIONS=_malloc,_free -sEXPORTED_RUNTIME_METHODS=FS,UTF8ToString,stringToNewUTF8,HEAPU8,HEAPF32,HEAPU32 -sDYNAMIC_EXECUTION=0 -o lecteur.mjs
	cp lecteur.mjs lecteur.wasm ../scene/
