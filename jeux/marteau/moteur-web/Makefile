# Compile la simulation et le son de l'établi pour le navigateur.
# JOLT désigne un dossier qui contient Jolt/Jolt.h, version 5 de Jolt Physics.
CXX=em++
JOLT?=JoltPhysics
COMMUN=-std=c++20 -O3 -DNDEBUG -msimd128 -msse4.2 -fno-rtti -I$(JOLT)
NOUS=$(COMMUN) -fno-exceptions -Inoyau/include -Inoyau/etabli -Inoyau -Ison -Ison/include -Ison/etabli -MMD -MP
S=$(wildcard noyau/etabli/*.cpp son/etabli/*.cpp) noyau/Json.cpp son/Tete.cpp pont.cpp
O=$(S:%.cpp=.sortie/%.o)
J=$(shell find $(JOLT)/Jolt -name '*.cpp')
JO=$(J:$(JOLT)/%.cpp=.sortie/jolt/%.o)
all: ../marteau/etabli.wasm
.sortie/jolt/%.o: $(JOLT)/%.cpp
	@mkdir -p $(@D)
	$(CXX) $(COMMUN) -fno-exceptions -w -c $< -o $@
.sortie/%.o: %.cpp
	@mkdir -p $(@D)
	$(CXX) $(NOUS) -c $< -o $@
-include $(O:.o=.d)
../marteau/etabli.wasm: $(O) $(JO)
	$(CXX) $(COMMUN) $^ --no-entry -sMODULARIZE -sEXPORT_ES6 -sEXPORT_NAME=etabli -sENVIRONMENT=worker -sALLOW_MEMORY_GROWTH -sINITIAL_MEMORY=268435456 -sMAXIMUM_MEMORY=2147483648 -sSTACK_SIZE=4194304 -sFILESYSTEM=1 -sEXPORTED_RUNTIME_METHODS=FS,UTF8ToString,stringToUTF8,HEAPU8,HEAPF32,HEAPU32 -sEXPORTED_FUNCTIONS=_malloc,_free -sDYNAMIC_EXECUTION=0 -o ../marteau/etabli.mjs
