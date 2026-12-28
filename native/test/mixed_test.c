/* Exercise the same RGBA and PNG code as the launcher without a GPU. */
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include "stb_image.h"
#include "gfx.h"
#include <assert.h>
#include <stdio.h>
static FILE *preview;
static int colour, ink;
Tex *r_tex(const unsigned char *p,int w,int h)
{
    if (preview) fprintf(preview,"P6\n%d %d\n255\n",w,h);
    for (int i=0;i<w*h;i++,p+=4) {
        if (p[3]>80) {
            if (abs(p[0]-p[2])>30) ++colour;
            else ++ink;
        }
        if (preview) for(int j=0;j<3;j++) fputc(p[j]*p[3]/255,preview);
    }
    return NULL;
}
Tex *r_tex_alpha(const unsigned char *alpha,int w,int h){return NULL;}
Tex *r_tex_share(Tex *t){return t;}
void r_tex_free(Tex **t){*t=NULL;}
int main(int argc,char **argv)
{
    int w,h;
    Font *f=font_load("assets/fonts/Inter-Medium.ttf");
    assert(f);
    if (argc>1) preview=fopen(argv[1],"wb");
    text_render(f,44,"فيديو عربي 2026 · YouTube 🔥 🇸🇪 🚀 ❤️ 👨‍👩‍👧‍👦",0,&w,&h);
    assert(colour>800 && ink>1300);
    if(preview) fclose(preview);
    preview=NULL;
    for(int i=1;i<950;i+=11) text_render(f,33,"YouTube البث المباشر 🥳👍🏽 🇸🇪 ❤️ 🌙",i,&w,&h);
    font_free(f);
    puts("mixed: passed");
}
