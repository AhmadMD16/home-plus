COMPILE_DIR = build/bench
OBJECTS = $(patsubst %.c,$(COMPILE_DIR)/%.o,$(SRC)) $(COMPILE_DIR)/frame.o
-include $(OBJECTS:.o=.d)
.PHONY: fast
fast: build/host/.assets $(OBJECTS)
	$(CC) $(CFLAGS) $(BAKED) -Isrc -Wl,--wrap=r_present,--wrap=render,--wrap=time,--wrap=SDL_GetTicks,--wrap=r_tex,--wrap=r_tex_alpha -o build/host/ab-run $(OBJECTS) $(HOST_SDL) -lm -lpthread -ldl
$(COMPILE_DIR)/%.o: %.c
	@mkdir -p $(@D)
	@$(CC) $(CFLAGS) $(BAKED) -Isrc -MMD -MP -o $@ -c $<
$(COMPILE_DIR)/frame.o: $(WORK)/frame.c
	@mkdir -p $(@D)
	@$(CC) $(CFLAGS) $(BAKED) -Isrc -MMD -MP -o $@ -c $<
