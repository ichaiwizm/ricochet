CXX=em++
CXXFLAGS=-std=c++20 -Imoteur -Inoyau/include -Iombres -fexceptions -O2 -MMD -MP
S=$(wildcard moteur/*.cpp moteur/escales/*.cpp noyau/*.cpp)
OBJ=$(S:.cpp=.o)
all: lecture
-include $(S:.cpp=.d) visite.d
lecture: $(OBJ) visite.o
	$(CXX) $(CXXFLAGS) $^ --no-entry -sMODULARIZE -sEXPORT_ES6 -sEXPORT_NAME=promenade -sENVIRONMENT=web -sALLOW_MEMORY_GROWTH -sFILESYSTEM=1 -sEXPORTED_RUNTIME_METHODS=FS,UTF8ToString,HEAPU8 -sDYNAMIC_EXECUTION=0 -o lecteur.mjs
	cp lecteur.mjs lecteur.wasm ../scene/
