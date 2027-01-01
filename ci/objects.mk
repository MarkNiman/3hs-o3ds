.PHONY: objects prep
CFLAGS += -I3rd/nblib -I3rd/nnc/include
CXXFLAGS += -I3rd/nblib -I3rd/nnc/include
prep: $(PREDEPS) $(GRAPHICS) $(DATA_OBJECTS)
objects: $(OBJECT_FILES)
	@echo "ARM compile OK: $(words $(OBJECT_FILES)) objects"
