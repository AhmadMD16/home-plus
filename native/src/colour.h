/* Included by gfx.c. Decode only requested Noto glyphs; never upload an atlas. */
#include "emoji_index.h"
#define FIRST_ICON 0x110000
#define NSYM ((int)(sizeof symbols / sizeof *symbols))
static char colour_path[1100], arabic_path[1100];
static Font *arabic;
static void sibling_fonts(const char *path)
{
    const char *end = strrchr(path,'/');
    int n = end ? (int)(end-path+1) : 0;
    snprintf(colour_path,sizeof colour_path,"%.*semoji.dat",n,path);
    snprintf(arabic_path,sizeof arabic_path,"%.*sArabic.ttf",n,path);
}

static int emoji_key(int c,const char **rest)
{
    if (c < 8252 && !(c >= '0' && c <= '9') && c != '#' && c != '*') return c;
    int lo=0, hi=NSYM;
    while (lo<hi) {
        int mid=(lo+hi)/2;
        if (symbols[mid].key[0] < (unsigned)c) lo=mid+1; else hi=mid;
    }
    for (int i=lo;i<NSYM && symbols[i].key[0]==(unsigned)c;i++) {
        const char *s=*rest;
        int j=1;
        while (j<12 && symbols[i].key[j] && *s) {
            int cp=utf8_next(&s);
            if (cp==0xfe0f) continue;
            if ((unsigned)cp!=symbols[i].key[j]) break;
            j++;
        }
        if (j==12 || !symbols[i].key[j]) { *rest=s; return FIRST_ICON+i; }
    }
    return c;
}

extern unsigned char *stbi_load_from_memory(const unsigned char *,int,int*,int*,int*,int) __attribute__((weak));
static void paint_symbol(int key,unsigned char *out,int w,int h,int left,int side)
{
    static FILE *fp;
    static struct GlyphCache { int id,w,h; unsigned char *px; } cache[8];
    if (key<0 || key>=NSYM || !stbi_load_from_memory || side<=0) return;
    struct GlyphCache *g=&cache[key%8];
    if (!g->px || g->id!=key) {
        if (!fp) fp=fopen(colour_path,"rb");
        if (!fp || fseek(fp,symbols[key].off,SEEK_SET)) return;
        size_t n=symbols[key].len;
        unsigned char *raw=malloc(n);
        if (!raw) return;
        free(g->px);
        g->px=fread(raw,1,n,fp)==n ? stbi_load_from_memory(raw,n,&g->w,&g->h,NULL,4) : NULL;
        free(raw);
        g->id=key;
    }
    if (!g->px) return;
    int height=side*g->h/g->w;
    for (int y=0;y<height;y++) {
        int dy=(h-height)/2+y;
        if (dy<0 || dy>=h) continue;
        for (int x=0;x<side && x+left<w;x++) {
            if (x+left<0) continue;
            const unsigned char *p=g->px+4*((y*g->h/height)*g->w+x*g->w/side);
            if (p[3]) memcpy(out+4*(dy*w+x+left),p,4);
        }
    }
}
