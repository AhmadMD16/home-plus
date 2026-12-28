.PHONY: perfhost
perfhost: build/host/.assets $(GLYPH)
	$(CC) $(CFLAGS) $(BAKED) -Isrc -Wl,--wrap=render,--wrap=time,--wrap=SDL_GetTicks,--wrap=r_tex -o build/host/ab-run $(WORK)/frame.c $(SRC) $(HOST_SDL) -lm -lpthread -ldl

