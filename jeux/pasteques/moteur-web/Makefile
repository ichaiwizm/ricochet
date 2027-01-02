# Le camion se calcule avec Jolt seul. La copie de Jolt est celle du Convoi, avec sa retouche.
CXX=em++
J=../../convoi/moteur-web/JoltPhysics
COMMUN=-std=c++17 -O3 -DNDEBUG -msimd128 -msse4.2 -fno-rtti -fno-exceptions -MMD -MP -I$(J)
S=$(shell find $(J)/Jolt -name '*.cpp')
O=.sortie/conduite.o $(S:$(J)/%.cpp=.sortie/%.o)
../pasteques/pasteques.mjs: $(O) Makefile
	$(CXX) -O3 $(O) --no-entry -sMODULARIZE -sEXPORT_ES6 -sEXPORT_NAME=pasteques -sENVIRONMENT=web,worker,node -sALLOW_MEMORY_GROWTH -sINITIAL_MEMORY=134217728 -sSTACK_SIZE=2097152 -sFILESYSTEM=0 -sEXPORTED_FUNCTIONS=_malloc,_free -sEXPORTED_RUNTIME_METHODS=HEAPF32,HEAPU32 -sDYNAMIC_EXECUTION=0 -o $@
.sortie/conduite.o: conduite.cpp
	@mkdir -p $(@D)
	$(CXX) $(COMMUN) -c $< -o $@
.sortie/%.o: $(J)/%.cpp
	@mkdir -p $(@D)
	$(CXX) $(COMMUN) -w -c $< -o $@
-include $(O:.o=.d)
