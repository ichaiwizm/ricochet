# Compile la partie, la simulation et le son pour le navigateur.
CXX=em++
COMMUN=-O3 -DNDEBUG -msimd128 -msse4.2 -fwasm-exceptions -MMD -MP
CHEMINS=-I. -Icalcul -Inoyau/include -Ison/include -Iepisode/include -IJoltPhysics
S=$(wildcard noyau/*.cpp son/*.cpp episode/*.cpp calcul/*.cpp) $(wildcard *.cpp)
JOLT=$(shell find JoltPhysics/Jolt -name '*.cpp')
O=$(S:%.cpp=.sortie/%.o) $(JOLT:%.cpp=.sortie/%.o)
all: ../convoi/convoi.wasm
.sortie/JoltPhysics/%.o: JoltPhysics/%.cpp
	@mkdir -p $(@D)
	$(CXX) -std=c++17 $(COMMUN) -fno-rtti -w -IJoltPhysics -c $< -o $@
.sortie/noyau/%.o: noyau/%.cpp
	@mkdir -p $(@D)
	$(CXX) -std=c++20 $(COMMUN) -fno-rtti $(CHEMINS) -c $< -o $@
.sortie/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) -std=c++20 $(COMMUN) $(CHEMINS) -c $< -o $@
-include $(O:.o=.d)
../convoi/convoi.wasm: $(O)
	@mkdir -p $(@D)
	$(CXX) -O3 -fwasm-exceptions $^ --no-entry -sMODULARIZE -sEXPORT_ES6 -sEXPORT_NAME=convoi -sENVIRONMENT=web,worker,node -sALLOW_MEMORY_GROWTH -sINITIAL_MEMORY=134217728 -sMAXIMUM_MEMORY=2147483648 -sSTACK_SIZE=8388608 -sFORCE_FILESYSTEM -sEXPORTED_RUNTIME_METHODS=FS,UTF8ToString,HEAPU8,HEAPF32,HEAPU32 -sEXPORTED_FUNCTIONS=_malloc,_free -sDYNAMIC_EXECUTION=0 -o ../convoi/convoi.mjs
