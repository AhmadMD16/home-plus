.PHONY: demo
demo: build/host/.assets $(GLYPH)
	$(CC) $(CFLAGS) $(BAKED) -Isrc -Wl,--wrap=render,--wrap=time,--wrap=SDL_GetTicks,--wrap=r_tex,--wrap=r_tex_alpha -o build/host/demo $(WORK)/demo.c $(SRC) $(HOST_SDL) -lm -lpthread -ldl
