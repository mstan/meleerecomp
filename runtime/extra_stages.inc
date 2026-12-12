/* SPDX-License-Identifier: MIT */
/* Melee 1.02, VS only. Use mnStageSel's own icon joints, hit boxes, cursor,
 * animation and loading code. The normal stage IDs and random mask stay intact. */
#include <stdlib.h>
#include <string.h>

extern int gcnllr_title_mod_enabled(const char*);
enum {
    STAGE_LIST = 0x803f06d0, STAGE_SSS = 0x804d6c90,
    STAGE_TRIGGER = 0x804d6ca0, STAGE_HOVER = 0x804d6cae,
    STAGE_LOADING = 0x804d6caf, STAGE_MARKERS = 0x8049e6c8 + 0x280,
    STAGE_ICON_SIZE = 64 * 56, STAGE_NAME_SIZE = 224 * 56 / 2,
    EXTRA_NAME_WIDTH = 216, EXTRA_NAME_SIZE = EXTRA_NAME_WIDTH * 56 / 2,
    STAGE_RACE = 82, STAGE_SNAG = 83,
};

/* StKind, in CSS icon order. Zelda and Sheik share a fighter slot. */
static const struct { u8 id; const char* name; } stage_choices[] = {
    {37,"DR MARIO"}, {33,"MARIO"}, {44,"LUIGI"}, {42,"BOWSER"},
    {48,"PEACH"}, {54,"YOSHI"}, {36,"DONKEY KONG"}, {34,"CAPTAIN FALCON"},
    {58,"GANONDORF"}, {38,"FALCO"}, {39,"FOX"}, {47,"NESS"},
    {40,"ICE CLIMBERS"}, {41,"KIRBY"}, {52,"SAMUS"}, {55,"ZELDA"},
    {43,"LINK"}, {35,"YOUNG LINK"}, {49,"PICHU"}, {50,"PIKACHU"},
    {51,"JIGGLYPUFF"}, {46,"MEWTWO"}, {56,"GAME AND WATCH"},
    {45,"MARTH"}, {57,"ROY"}, {STAGE_RACE,"THE FINISH"}, {STAGE_SNAG,"THE TROPHIES"},
};
/* The first 22 menu joints are column pairs. The large flanking tiles
 * carry Race and Snag. The final three target tests use the smaller row. */
static const u8 stage_slots[] = {
    0,6, 1,7, 2,8, 3,9, 4,10, 5,11, 12,17, 13,18, 14,19, 15,20, 16,21,
    25,26, 22,23,24
};
enum { STAGE_COUNT = sizeof stage_slots / sizeof stage_slots[0] };

typedef struct {
    u8 ci8[STAGE_ICON_SIZE];
    u8 palette[512];
} StagePixels;

static StagePixels stage_portraits[25];
static struct {
    int active, reset_preview;
    struct {
        u8 state, hidden, child_hidden, tlut_no, frame;
        u32 texture, image, icon_data, palette_data, format;
        StagePixels original;
        u32 name_image, name_data;
        u8 name[EXTRA_NAME_SIZE];
    } slots[30];
} stage_page;

static u8 stage_byte(DrNativeCpu* cpu, u32 p) {
    return valid(cpu,p,1) ? dr_native_load8(cpu,p,cpu->work) : 0;
}

static void stage_read(DrNativeCpu* cpu, u32 p, u8* dst, u32 n) {
    for (u32 i=0;i<n;++i) dst[i]=dr_native_load8(cpu,p+i,cpu->work);
}

static void stage_write(DrNativeCpu* cpu, u32 p, const u8* src, u32 n) {
    for (u32 i=0;i<n;i+=4) {
        u32 v=((u32)src[i]<<24) | ((u32)src[i+1]<<16) | (src[i+2]<<8) | src[i+3];
        dr_native_store32(cpu,p+i,v,cpu->work);
    }
}

static void stage_set_float(DrNativeCpu* cpu, u32 p, float f) {
    u32 bits;
    memcpy(&bits,&f,sizeof bits);
    dr_native_store32(cpu,p,bits,cpu->work);
}

static u32 stage_texture(DrNativeCpu* cpu, u32 joint, int second) {
    u32 dobj=word(cpu,joint+0x18);
    if (second) dobj=word(cpu,dobj+4);
    return word(cpu,word(cpu,dobj+8)+8);
}

static int stage_icon_valid(DrNativeCpu* cpu, u32 image, u32 tlut, u32 size) {
    return word(cpu,image+4)==(size==STAGE_ICON_SIZE ? 0x00400038 : 0x00300030) &&
        word(cpu,image+8)==9 && valid(cpu,word(cpu,image),size) &&
        (word(cpu,tlut+12)>>16)==256 && valid(cpu,word(cpu,tlut),512);
}

/* Preserve the game's 64x56 CI8 portraits before mnCharSel frees its scene.
 * Animation frame zero supplies the portrait even if a question mark is shown. */
static void stage_capture_css(DrNativeCpu* cpu, u32 root) {
    if (!gcnllr_title_mod_enabled("title.extra-stages") || stage_byte(cpu,0x80479d30)!=2) return;
    for (u32 i=0;i<25;++i) {
        const u32 id=stage_byte(cpu,0x803f0b24+i*28+4);
        const u32 t=stage_texture(cpu,melee_joint(cpu,root,id),1);
        u32 image=word(cpu,word(cpu,t+0x68)), tlut=word(cpu,word(cpu,t+0x6c));
        if (!stage_icon_valid(cpu,image,tlut,STAGE_ICON_SIZE)) {
            image=word(cpu,t+0x58);
            tlut=word(cpu,t+0x5c);
        }
        if (!stage_icon_valid(cpu,image,tlut,STAGE_ICON_SIZE) || word(cpu,tlut+4)!=2) continue;
        StagePixels* portrait=&stage_portraits[i];
        stage_read(cpu,word(cpu,image),portrait->ci8,STAGE_ICON_SIZE);
        stage_read(cpu,word(cpu,tlut),portrait->palette,512);
        /* Reserve the least-used RGB5A3 entries, so adding the bullseye
         * doesn't turn a fighter's background or lettering red. */
        const u8 ring[]={0x80,0x00,0xff,0xff,0xf8,0x21};
        u32 count[256]={0};
        u8 ink[3];
        for (u32 k=0;k<STAGE_ICON_SIZE;++k) ++count[portrait->ci8[k]];
        for (u32 k=0;k<3;++k) {
            u32 color=0;
            for (u32 c=1;c<256;++c) if (count[c]<count[color]) color=c;
            count[color]=STAGE_ICON_SIZE+1;
            ink[k]=(u8)color;
            memcpy(portrait->palette+color*2,ring+k*2,2);
        }
        for (int y=30;y<=52;++y) for (int x=39;x<=61;++x) {
            int r=(x-50)*(x-50)+(y-41)*(y-41);
            if (r<=121)
                portrait->ci8[((y/4)*8+x/8)*32+(y%4)*8+x%8]=
                    ink[r>100 ? 0 : r>81 ? 1 : r>36 ? 2 : r>9 ? 1 : 2];
        }
    }
}

static void stage_thumbnail(StagePixels* out, u32 choice) {
    const unsigned char* rgb=melee_media(choice==25 ? 5 : 6);
    /* The two captures arrive from the player's disc as 160x150 RGB.
     * Map to the original tiled CI8 layout without allocating guest memory. */
    for (int i=0;i<256;++i) {
        u32 c=0x8000 | (((i>>5)*31/7)<<10) | ((((i>>2)&7)*31/7)<<5) | ((i&3)*31/3);
        out->palette[i*2]=(u8)(c>>8);
        out->palette[i*2+1]=(u8)c;
    }
    for (int y=0;y<56;++y) for (int x=0;x<64;++x) {
        u8 color=0;
        if (rgb) {
            const u8* p=rgb+3*((5+y*5/2)*160+x*5/2);
            color=(p[0]&224) | ((p[1]>>3)&28) | (p[2]>>6);
        } else {
            const char* tag=choice==25 ? "RACE" : "SNAG";
            color=y>=18 && y<38 && melee_letter(tag[x/16],x%16,y-18)>80 ? 255 : 6;
        }
        out->ci8[((y/4)*8+x/8)*32+(y%4)*8+x%8]=color;
    }
}

static void stage_visibility(DrNativeCpu* cpu, u32 j, int hide) {
    if (!valid(cpu,j,0x18)) return;
    u32 flags=word(cpu,j+0x14);
    dr_native_store32(cpu,j+0x14,hide ? flags|16u : flags&~16u,cpu->work);
}

static u32 stage_icon_size(u32 i) {
    return i<26 ? STAGE_ICON_SIZE : 48*48;
}

static void stage_toggle(DrNativeCpu* cpu) {
    const int show=!stage_page.active;
    if (show) {
        /* Resolve the actual texture slot for every joint before changing any
         * of them. Locked slots share a single question-mark bitmap. */
        for (u32 i=0;i<30;++i) {
            const u32 row=STAGE_LIST+28*i, j=word(cpu,row), child=word(cpu,j+16);
            if (!valid(cpu,j,0x1c)) return;
            stage_page.slots[i].state=stage_byte(cpu,row+8);
            stage_page.slots[i].hidden=word(cpu,j+20)&16;
            stage_page.slots[i].child_hidden=word(cpu,child+20)&16;
            if (i>=STAGE_COUNT) continue;
            const u32 t=stage_texture(cpu,i<22 ? j : child,1);
            const u32 tile=stage_byte(cpu,row+9);
            const u32 frame=i<22 ? (tile/2)+2 : i<24 ? tile-20 : tile-22;
            const u32 image=word(cpu,word(cpu,t+0x68)+4*frame);
            const u32 tlut=word(cpu,word(cpu,t+0x6c)+4*frame);
            if (!stage_icon_valid(cpu,image,tlut,stage_icon_size(i))) return;
            stage_page.slots[i].texture=t;
            stage_page.slots[i].image=word(cpu,t+0x58);
            stage_page.slots[i].tlut_no=stage_byte(cpu,t+0x70);
            stage_page.slots[i].frame=(u8)frame;
            stage_page.slots[i].icon_data=image;
            stage_page.slots[i].palette_data=tlut;
            stage_page.slots[i].format=word(cpu,tlut+4);
            stage_page.slots[i].name_data=0;
        }
    }
    for (u32 i=0;i<30;++i) {
        const u32 row=STAGE_LIST+28*i, j=word(cpu,row);
        dr_native_store8(cpu,row+8,show ? (i<STAGE_COUNT ? 2 : 0) : stage_page.slots[i].state,cpu->work);
        stage_visibility(cpu,j,show ? i>=STAGE_COUNT : stage_page.slots[i].hidden);
        if (i>=22 && i<29)
            stage_visibility(cpu,word(cpu,j+16),show ? i>=STAGE_COUNT : stage_page.slots[i].child_hidden);
        if (i>=STAGE_COUNT) continue;
        const u32 t=stage_page.slots[i].texture;
        const u32 image=stage_page.slots[i].icon_data, tlut=stage_page.slots[i].palette_data;
        StagePixels* original=&stage_page.slots[i].original;
        StagePixels picture;
        const StagePixels* data=original;
        if (show) {
            stage_read(cpu,word(cpu,image),original->ci8,stage_icon_size(i));
            stage_read(cpu,word(cpu,tlut),original->palette,512);
            const u32 choice=stage_slots[i];
            if (i==26) {
                /* Old Dream Land is a smaller 48x48 texture. */
                const StagePixels* src=&stage_portraits[choice];
                memcpy(picture.palette,src->palette,sizeof picture.palette);
                for (int y=0;y<48;++y) for (int x=0;x<48;++x) {
                    const int u=x*64/48,v=y*56/48;
                    picture.ci8[((y/4)*6+x/8)*32+(y%4)*8+x%8]=
                        src->ci8[((v/4)*8+u/8)*32+(v%4)*8+u%8];
                }
                data=&picture;
            } else if (choice<25) data=&stage_portraits[choice];
            else { stage_thumbnail(&picture,choice); data=&picture; }
        } else if (stage_page.slots[i].name_data) {
            const u32 desc=stage_page.slots[i].name_image, data=stage_page.slots[i].name_data;
            stage_write(cpu,data+STAGE_NAME_SIZE-EXTRA_NAME_SIZE,stage_page.slots[i].name,EXTRA_NAME_SIZE);
            dr_native_store32(cpu,desc,data,cpu->work);
            dr_native_store16(cpu,desc+4,224,cpu->work);
        }
        stage_write(cpu,word(cpu,image),data->ci8,stage_icon_size(i));
        stage_write(cpu,word(cpu,tlut),data->palette,512);
        dr_native_store32(cpu,tlut+4,show ? 2 : stage_page.slots[i].format,cpu->work);
        dr_native_store32(cpu,t+0x58,show ? image : stage_page.slots[i].image,cpu->work);
        dr_native_store8(cpu,t+0x70,show ? stage_page.slots[i].frame : stage_page.slots[i].tlut_no,cpu->work);
    }
    stage_page.active=show;
    stage_page.reset_preview=!show;
    const u32 hover=stage_byte(cpu,STAGE_HOVER);
    if (hover>=30 || !stage_byte(cpu,STAGE_LIST+28*hover+8))
        dr_native_store8(cpu,STAGE_HOVER,30,cpu->work);
}

void melee_stage_enter(DrNativeCpu* cpu) {
    (void)cpu;
    stage_page.active=stage_page.reset_preview=0;
}

void melee_stage_frame(DrNativeCpu* cpu) {
    if (stage_byte(cpu,0x80479d30)!=2) return;
    u32 sss=word(cpu,STAGE_SSS);
    if (!valid(cpu,sss,0x20) || stage_byte(cpu,sss+3)<128) return;
    const char* prepare=getenv("GCNLLR_PREPARE_MEDIA");
    if (prepare && !strcmp(prepare,"title.extra-stages")) {
        const char* variant=getenv("GCNLLR_MEDIA_VARIANT");
        if (variant && (!strcmp(variant,"82") || !strcmp(variant,"83")))
            dr_native_store8(cpu,sss+3,variant[1]=='2' ? STAGE_RACE : STAGE_SNAG,cpu->work);
    }
}

void melee_stage_confirm(DrNativeCpu* cpu) {
    if (stage_byte(cpu,0x80479d30)!=2 || !gcnllr_title_mod_enabled("title.extra-stages")) return;
    u32 buttons=word(cpu,STAGE_TRIGGER);
    if (buttons&0x10) {
        stage_toggle(cpu);
        buttons&=~0x1110u;
    }
    if (stage_page.active && stage_byte(cpu,STAGE_HOVER)>=STAGE_COUNT) buttons&=~0x1100u;
    dr_native_store32(cpu,STAGE_TRIGGER,buttons,cpu->work);
}

void melee_stage_exit(DrNativeCpu* cpu) {
    if (!stage_page.active) return;
    const u32 slot=stage_byte(cpu,STAGE_HOVER), sss=word(cpu,STAGE_SSS);
    if (slot<STAGE_COUNT && stage_byte(cpu,STAGE_LOADING)==2 && valid(cpu,sss,0x20))
        dr_native_store16(cpu,sss+0x1e,stage_choices[stage_slots[slot]].id,cpu->work);
    stage_toggle(cpu);
}

void melee_stage_name(DrNativeCpu* cpu, u32 gobj) {
    const u32 user=word(cpu,gobj+GOBJ_USER_DATA);
    /* The stock callback rebuilds its label only on a change of slot.
     * Retire the old label even when Z leaves the cursor on the same
     * index. Keep the cursor itself so the next confirmation agrees. */
    if (stage_byte(cpu,0x80479d30)==2 && !stage_byte(cpu,STAGE_LOADING) &&
        (word(cpu,STAGE_TRIGGER)&0x10) && valid(cpu,user,8) &&
        (word(cpu,user)&0xffff)<2 && gcnllr_title_mod_enabled("title.extra-stages")) {
        stage_visibility(cpu,camera(cpu,gobj),1);
        dr_native_store16(cpu,user,31,cpu->work);
        dr_native_store16(cpu,user+2,1,cpu->work);
        return;
    }
    if (!stage_page.active) return;
    const u32 slot=word(cpu,user)>>16;
    if (slot>=STAGE_COUNT || stage_page.slots[slot].name_data || slot!=stage_byte(cpu,STAGE_HOVER)) return;
    const u32 j=word(cpu,word(cpu,camera(cpu,gobj)+16)+16);
    const u32 image=word(cpu,stage_texture(cpu,j,0)+0x58), data=word(cpu,image);
    if (word(cpu,image+4)!=0x00e00038 || word(cpu,image+8)!=0 || !valid(cpu,data,STAGE_NAME_SIZE)) return;
    const u32 choice=stage_slots[slot];
    const char* lines[]={choice==25 ? "RACE TO" : choice==26 ? "SNAG" : "TARGET TEST",stage_choices[choice].name};
    /* The game caches the I4 name at its original address. Use a distinct
     * aligned view one tile narrower inside the same allocation so switching
     * pages can never bind the other page's cached name at the same slot. */
    const u32 extra=data+STAGE_NAME_SIZE-EXTRA_NAME_SIZE;
    stage_page.slots[slot].name_image=image;
    stage_page.slots[slot].name_data=data;
    stage_read(cpu,extra,stage_page.slots[slot].name,EXTRA_NAME_SIZE);
    u8 pixels[EXTRA_NAME_SIZE]={0};
    for (int line=0;line<2;++line) {
        const int n=(int)strlen(lines[line]);
        const int pitch=n>12 ? 13 : 15;
        for (int x=0;x<pitch*n;++x) for (int y=0;y<18;++y) {
            int u=x+(EXTRA_NAME_WIDTH-pitch*n)/2, v=10+y+line*23;
            int a=melee_letter(lines[line][x/pitch],(x%pitch)*16/(pitch-2),y*20/18)>>4;
            pixels[((v/8)*(EXTRA_NAME_WIDTH/8)+u/8)*32+(v%8)*4+(u%8)/2]|=(u8)(a<<(u%2 ? 0 : 4));
        }
    }
    stage_write(cpu,extra,pixels,EXTRA_NAME_SIZE);
    dr_native_store32(cpu,image,extra,cpu->work);
    dr_native_store16(cpu,image+4,EXTRA_NAME_WIDTH,cpu->work);
}

void melee_stage_preview(DrNativeCpu* cpu, u32 gobj) {
    if (!stage_page.active && !stage_page.reset_preview) return;
    u32 user=word(cpu,gobj+GOBJ_USER_DATA), root=camera(cpu,gobj);
    if (!valid(cpu,user,8) || !valid(cpu,root,0x40)) return;
    if (stage_page.reset_preview) {
        stage_page.reset_preview=0;
        dr_native_store32(cpu,user,31,cpu->work);
        return;
    }
    /* Keep the menu's loading timer, suppress the underlying stock stage movie. */
    u32 hover=stage_byte(cpu,STAGE_HOVER);
    if (word(cpu,user)!=hover) {
        dr_native_store32(cpu,user,hover,cpu->work);
        dr_native_store32(cpu,user+4,0,cpu->work);
    }
    if (word(cpu,user+4)==19) dr_native_store32(cpu,user+4,20,cpu->work);
    stage_set_float(cpu,root+JOBJ_TRANSLATE,100.f);
    dr_native_store32(cpu,root+20,word(cpu,root+20)|64u,cpu->work);
}

int melee_stage_vs_snag(DrNativeCpu* cpu) {
    /* Ground_801C0754 sets stage_info.grkind before loading trophies. */
    return stage_byte(cpu,0x80479d30)==2 && word(cpu,0x8049e6c8+0x88)==0x26 &&
           gcnllr_title_mod_enabled("title.extra-stages");
}

/* These single-player maps generally have just marker 0. Let the game
 * compute its world position (including moving joints), then spread the
 * four VS slots around it. Honor separate native spawns where present. */
u32 melee_stage_marker(DrNativeCpu* cpu, int rebirth) {
    const u32 kind=word(cpu,0x804d49e8), slot=cpu->gpr[rebirth ? 4 : 3];
    if (slot>=4 || stage_byte(cpu,0x80479d30)!=2 ||
        !(kind==STAGE_RACE || kind==STAGE_SNAG || (kind>=33 && kind<=58 && kind!=53)) ||
        !gcnllr_title_mod_enabled("title.extra-stages") || !word(cpu,STAGE_MARKERS)) return 0;
    if (rebirth) {
        if (word(cpu,STAGE_MARKERS+16)) return 0;
        cpu->gpr[4]=(u32)-4; /* Stage_80224E38 adds four for the rebirth set. */
    } else if (word(cpu,STAGE_MARKERS+4)) return 0;
    return 1+slot+4*rebirth;
}

void melee_stage_position(DrNativeCpu* cpu, u32 vec, u32 marker) {
    static const float offset[]={-1.f,1.f,-2.f,2.f};
    if (!valid(cpu,vec,12)) return;
    const float space=word(cpu,0x804d49e8)>=STAGE_RACE ? 8.f : 4.f;
    stage_set_float(cpu,vec,number(cpu,vec)+offset[(marker-1)%4]*space);
    if (marker>4) stage_set_float(cpu,vec+4,number(cpu,vec+4)+12.f);
}
