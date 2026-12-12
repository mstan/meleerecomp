/* SPDX-License-Identifier: MIT */
/* Melee USA v1.02 VS menus. The title's normal selection code handles cursors,
 * coins, teams and slots. Change the committed fighter before DVD preloading. */
#include "roster_letters.inc"
extern int gcnllr_title_mod_enabled(const char*);
static const char roster_id[] = "title.extra-fighters";
enum { R_ICONS=0x803f0b24, R_DOORS=0x803f0dfc, R_CSS=0x804807b0,
       R_SCENE=0x80479d30, R_COINS=0x804a0bd0, R_PAD=0x804c20bc };
static const u8 roster_ids[] = {27,28,26,30,29};
static const char* const roster_names[] = {"MALE","FEMALE","MASTER HAND","CRAZY HAND","GIGA BOWSER"};

static int melee_letter(char c,int x,int y) {
    if(c<'A'||c>'Z'||(unsigned)x>=16||(unsigned)y>=20)return 0;
    return (roster_alphabet[c-'A'][y]>>x)&1 ? 255 : 0;
}
static const unsigned char* melee_media(unsigned index) {
    static u8 data[10][160*150*3],loaded[10];
    if(index>=10)return NULL;
    if(!loaded[index]){
        char name[32];snprintf(name,sizeof name,"portrait-%u.rgb",index);
        FILE* f=fopen(name,"rb");
        loaded[index]=f && fread(data[index],1,sizeof data[index],f)==sizeof data[index] ? 1 : 2;
        if(f)fclose(f);
    }
    return loaded[index]==1 ? data[index] : NULL;
}
static u32 melee_joint(DrNativeCpu* cpu,u32 root,u32 index) {
    u32 j=root;
    for(u32 n=0;j && n<index;n++){
        u32 child=word(cpu,j+16);
        if(child && !(word(cpu,j+20)&4096)){ j=child;continue; }
        for(int level=0;j && j!=root && !word(cpu,j+8);level++){
            if(level>64)return 0;
            j=word(cpu,j+12);
        }
        if(!j || j==root)return 0;
        j=word(cpu,j+8);
    }
    return j;
}
#include "extra_stages.inc"

static u8 roster_byte(DrNativeCpu* cpu,u32 p) {
    return valid(cpu,p,1)?dr_native_load8(cpu,p,cpu->work):0;
}
static void roster_set(DrNativeCpu* cpu,u32 p,u8 v) {
    if(valid(cpu,p,1))dr_native_store8(cpu,p,v,cpu->work);
}
static void roster_put(DrNativeCpu* cpu,u32 p,u32 v) {
    if(valid(cpu,p,4))dr_native_store32(cpu,p,v,cpu->work);
}
static int roster_vs(DrNativeCpu* cpu) {
    return roster_byte(cpu,R_SCENE)==2 && word(cpu,0x804d6cb0)==R_CSS;
}
static int roster_on(void) {
    static int enabled=-1;
    if(enabled<0)enabled=gcnllr_title_mod_enabled(roster_id);
    return enabled;
}
/* A separate cardless media pass has its own RAM and never sees a save. */
void melee_roster_gallery(DrNativeCpu* cpu) {
    const char* preparing=getenv("GCNLLR_PREPARE_MEDIA");
    if(!preparing || strcmp(preparing,roster_id))return;
    u32 base=word(cpu,0x804d3ee0)+0x1cd0;
    if(!valid(cpu,base,590) || roster_byte(cpu,base+1)==5)return;
    dr_native_store16(cpu,base,5,cpu->work);
    for(unsigned i=0;i<293;i++)
        dr_native_store16(cpu,base+4+i*2,(i==78||i==79||i==81||i==82||i==83)?1:0,cpu->work);
}

/* The original command routines read fixed P3/P4 master buttons. Supply just
 * this fighter's pad during the routine, restoring the original on every exit. */
u32 melee_hand_input(DrNativeCpu* cpu,u32 obj,u32 fixed) {
    if(!roster_on() || roster_byte(cpu,R_SCENE)!=2)return 0;
    u32 fighter=word(cpu,obj+44);
    if(!valid(cpu,fighter,0x620))return 0;
    u32 port=roster_byte(cpu,fighter+0x618);
    if(port>=4 || port==fixed)return 0;
    u32 dst=0x804c1fac+fixed*0x44, src=0x804c1fac+port*0x44;
    u32 old=word(cpu,dst);
    roster_put(cpu,dst,word(cpu,src));
    return old|0x80000000u;
}
void melee_hand_restore(DrNativeCpu* cpu,u32 old,u32 fixed) {
    roster_put(cpu,0x804c1fac+fixed*0x44,old&0x7fffffffu);
}

enum { TILE_BYTES=64*56, DOOR_BYTES=136*188 };
typedef struct {
    u32 image,palette;
    unsigned size;
    u8 pixels[DOOR_BYTES], colors[512];
    int pick;
} RosterTexture;
static struct {
    u32 root, joint[25];
    u8 state[25],hidden[25],slot[5],active;
    u32 sound[5], first_x;
    int page;
    RosterTexture grid[5], panel[4];
    u8 selected[4], returning[4], previous[4], entry[4];
} roster;
static void roster_hide(DrNativeCpu* cpu,u32 j,int hide) {
    if(!j)return;
    u32 flags=word(cpu,j+20), changed=hide?flags|16:flags&~16u;
    if(flags!=changed)roster_put(cpu,j+20,changed);
}
static void roster_transfer(DrNativeCpu* cpu,u32 address,u8* bytes,unsigned size,int write) {
    for(unsigned i=0;i<size;i+=4){
        u8* b=bytes+i;
        if(write)roster_put(cpu,address+i,(u32)b[0]<<24|(u32)b[1]<<16|(u32)b[2]<<8|b[3]);
        else {u32 v=word(cpu,address+i);b[0]=v>>24;b[1]=v>>16;b[2]=v>>8;b[3]=v;}
    }
}
static void roster_restore(DrNativeCpu* cpu,RosterTexture* t) {
    if(t->image){
        roster_transfer(cpu,t->image,t->pixels,t->size,1);
        roster_transfer(cpu,t->palette,t->colors,512,1);
        t->image=0;
    }
}
static int roster_text(const char* name,int x,int y,int width,int height) {
    if(x<0||x>=width||y<0||y>=height)return 0;
    int cell=x*(int)strlen(name)*20/width;
    return melee_letter(name[cell/20],cell%20,y*20/height);
}
static u32 roster_rgb(int pick,int x,int y,int w,int h,int door) {
    /* The gallery puts Giga Bowser before the Hands. Both Hands fill
     * the wider frame without an additional zoom. */
    static const u8 gallery[2][5]={{0,1,3,4,2},{7,8,3,4,9}};
    const u8* src=melee_media(gallery[door][pick]);
    unsigned row=door?y:y*150/56;
    if(row>=150)row=149;
    unsigned col=x*160/w;
    unsigned color=0x040414;
    if(src){const u8* p=src+3*(row*160+col);color=((u32)p[0]<<16)|(p[1]<<8)|p[2];}
    int sy=pick<2?33:42;
    if(!door && y>=sy){
        color=0x210505;
        const int height=9, top=sy+1;
        const char* name=roster_names[pick];
        int length=w-8;
        if(pick<2){
            if(y<top+height)length=length*(pick==0?6:8)/10;
            else {name="WIRE FRAME";sy+=height;}
        }
        if(roster_text(name,x-(w-length)/2,y-sy-1,length,height))color=0xe9e2df;
    }
    if(door && y>=150)color=0x060716;
    return color;
}

/* CI8 texture storage belongs to the active VS archive. Keep the original
 * image and RGB5A3 palette together, and put both back on every page change. */
static void roster_paint(DrNativeCpu* cpu,u32 j,int pick,int door,RosterTexture* t) {
    u32 obj=word(cpu,j+24);
    if(!door)obj=word(cpu,obj+4);
    u32 tex=word(cpu,word(cpu,obj+8)+8), desc=word(cpu,tex+88),lut=word(cpu,tex+92);
    u32 palettes=word(cpu,tex+0x6c);
    if(palettes)lut=word(cpu,palettes+4*roster_byte(cpu,tex+0x70));
    u32 image=word(cpu,desc), palette=word(cpu,lut);
    unsigned w=door?136:64,h=door?188:56;
    if(t->image && (t->image!=image || t->pick!=pick || t->palette!=palette))roster_restore(cpu,t);
    if(t->image || pick<0 || !melee_media((unsigned)pick))return;
    if(word(cpu,desc+4)!=(w<<16|h)||word(cpu,desc+8)!=9||word(cpu,lut+4)!=2||
       !valid(cpu,image,w*h)||!valid(cpu,palette,512))return;
    t->image=image;t->palette=palette;t->size=w*h;t->pick=pick;
    roster_transfer(cpu,image,t->pixels,t->size,0);
    roster_transfer(cpu,palette,t->colors,512,0);
    u8 colors[512],pixels[DOOR_BYTES];
    /* Leave eight entries for the original frame's RGB5A3 coverage at
     * the rounded corners. Player panels keep their full palette. */
    const unsigned shades=door?39:31;
    for(unsigned i=0;i<256;i++){
        unsigned r=i/36*31/5,g=i/6%6*31/5,b=i%6*31/5;
        if(i>=216)r=g=b=(i-216)*31/shades;
        unsigned v=0x8000|(r<<10)|(g<<5)|b;
        if(!door && i>=248)v=((i-248)<<12)|0xbbb;
        colors[2*i]=v>>8;colors[2*i+1]=v;
    }
    for(unsigned y=0;y<h;y++)for(unsigned x=0;x<w;x++){
        const unsigned at=((y/4)*(w/8)+(x/8))*32+(y%4)*8+x%8;
        unsigned dx=x<w/2?x:w-1-x,dy=y<h/2?y:h-1-y;
        if(!door && (dx<2 || dy<2 || dx+dy<6)){
            const u8* rgb=t->colors+2*t->pixels[at];
            const unsigned v=(rgb[0]<<8)|rgb[1];
            pixels[at]=(u8)((v&0x8000)?216+((v>>5)&31):248+(v>>12));
            continue;
        }
        int c=roster_rgb(pick,x,y,w,h,door),r=c>>16,g=(c>>8)&255,b=c&255;
        int value=(abs(r-g)+abs(g-b)<30) ? 216+(r+g+b)*shades/765 :
            (r+25)/51*36+(g+25)/51*6+(b+25)/51;
        pixels[at]=(u8)value;
    }
    roster_transfer(cpu,image,pixels,t->size,1);
    roster_transfer(cpu,palette,colors,512,1);
}
static int roster_index(int icon) {
    for(int k=0;k<5;k++)if(roster.slot[k]==icon)return k;
    return -1;
}
static void roster_page(DrNativeCpu* cpu,int enabled) {
    roster.page=enabled;
    /* Unavailable Dr. Mario is folded behind Mario by the stock animation. */
    if(!roster.state[0]){
        u32 child=roster.joint[0], parent=word(cpu,child+12);
        if(enabled){
            roster.first_x=word(cpu,parent+0x38);
            stage_set_float(cpu,parent+0x38,-31.55f);
        }else roster_put(cpu,parent+0x38,roster.first_x);
        roster_put(cpu,parent+20,word(cpu,parent+20)|64);
        roster_put(cpu,child+20,word(cpu,child+20)|64);
    }
    for(unsigned i=0;i<25;i++){
        u32 icon=R_ICONS+28*i;
        int k=roster_index(i);
        roster_set(cpu,icon+2,enabled?(k>=0?2:0):roster.state[i]);
        roster_hide(cpu,roster.joint[i],enabled?k<0:roster.hidden[i]);
        if(k>=0){
            roster_put(cpu,icon+8,enabled?0xb8:roster.sound[k]);
            roster_paint(cpu,roster.joint[i],enabled?k:-1,0,&roster.grid[k]);
        }
    }
}
void melee_roster_reset(DrNativeCpu* cpu) {
    (void)cpu;
    memset(&roster,0,sizeof roster);
}
void melee_roster_return(DrNativeCpu* cpu) {
    if(!roster_on() || roster_byte(cpu,R_SCENE)!=2)return;
    /* The CSS initializer indexes only the regular roster. Clear bonus
     * picks on a fresh round before it runs. */
    for(unsigned i=0;i<4;i++){
        u32 player=word(cpu,0x804d3ee0)+0x590+8+0x60+i*36;
        if(roster.selected[i] && roster_byte(cpu,player)==roster_ids[roster.selected[i]-1]){
            roster_set(cpu,player,33);
            roster_set(cpu,player+3,0);
            roster_set(cpu,player+12,(roster_byte(cpu,player+12)&~0x40)|roster.entry[i]);
        }
        roster.selected[i]=0;
    }
}
void melee_roster_enter(DrNativeCpu* cpu) {
    (void)cpu;
    roster.active=0;
    roster.page=0;
}
static void roster_start(DrNativeCpu* cpu,u32 root) {
    roster.root=root;
    roster.active=1;
    stage_capture_css(cpu,root);
    if(!roster_on())return;
    for(unsigned i=0;i<25;i++){
        u32 icon=R_ICONS+28*i;
        roster.joint[i]=melee_joint(cpu,root,roster_byte(cpu,icon+4));
        roster.state[i]=roster_byte(cpu,icon+2);
        roster.hidden[i]=!!(word(cpu,roster.joint[i]+20)&16);
    }
    /* Keep fighter and gallery IDs stable. Giga Bowser leads the row,
     * followed by the two Wire Frames and the two Hands. */
    static const u8 cell_by_pick[]={1,2,3,4,0};
    for(unsigned i=0;i<5;i++){
        const u8 cell=cell_by_pick[i];
        /* Before Luigi is earned, Pikachu occupies the third cell. */
        roster.slot[i]=(cell==2 && !roster.state[2])?19:cell;
        roster.sound[i]=word(cpu,R_ICONS+28*roster.slot[i]+8);
    }
}
void melee_roster_frame(DrNativeCpu* cpu) {
    if(!roster_vs(cpu))return;
    u32 root=word(cpu,0x804d6cc0);
    if(!root)return;
    if(!roster.active)roster_start(cpu,root);
    if(!roster_on() || root!=roster.root)return;
    unsigned trigger=0;
    for(unsigned p=0;p<4;p++)trigger|=word(cpu,R_PAD+68*p+8);
    if((trigger&16) && !roster_byte(cpu,0x804d6cf6) && melee_media(0))
        roster_page(cpu,!roster.page);
    for(unsigned p=0;p<4;p++){
        u32 door=R_DOORS+36*p,coin=word(cpu,R_COINS+p*4);
        if(!valid(cpu,coin,24))continue;
        u32 player=R_CSS+0x70+p*36;
        int icon=roster_byte(cpu,door+14);
        int held=roster_byte(cpu,coin+5)!=0;
        int picked=!held && icon<25 && roster_byte(cpu,door+11)<2;
        int hover=roster.page?roster_index(icon):-1;
        if(!picked)roster.selected[p]=0;
        else if(!roster.previous[p] && hover>=0)roster.selected[p]=(u8)(hover+1);
        roster.previous[p]=picked;
        int k=picked?(int)roster.selected[p]-1:hover;
        if(picked && k>=0){
            roster_set(cpu,player,roster_ids[k]);
            roster_set(cpu,player+3,0);
        }
        if(picked || roster.returning[p]){
            u32 token=word(cpu,word(cpu,coin)+40);
            int invisible=picked && (roster.page!=(k>=0));
            roster_hide(cpu,token,invisible);
            roster.returning[p]=invisible;
        }
        if(k>=0 || roster.panel[p].image){
            roster_paint(cpu,melee_joint(cpu,root,51+p),k,1,&roster.panel[p]);
        }
    }
}
void melee_roster_leave(DrNativeCpu* cpu) {
    if(!roster.active)return;
    if(roster.page)roster_page(cpu,0);
    for(unsigned p=0;p<4;p++){
        /* PlayerInitData.xC_b1 requests the regular VS entrance animation.
         * Use Multi-Man Melee's direct spawn for the bonus models. Only
         * change the outgoing VS copy after selection is committed. */
        if(roster.selected[p] && roster_byte(cpu,0x804d6cf6)==1){
            u32 flags=R_CSS+0x70+p*36+12;
            u8 original=roster_byte(cpu,flags);
            roster.entry[p]=original&0x40;
            roster_set(cpu,flags,original&~0x40);
        }
        roster_restore(cpu,&roster.panel[p]);
        roster.previous[p]=roster.returning[p]=0;
    }
    roster.active=0;
}
int melee_roster_result(DrNativeCpu* cpu) {
    if(!roster_on() || roster_byte(cpu,R_SCENE)!=2)return 0;
    for(unsigned p=0;p<4;p++)if(roster.selected[p]){
        /* Same routing field as gm_SetNextGameModeStateId(0). */
        roster_set(cpu,R_SCENE+5,1);
        return 1;
    }
    return 0;
}


int melee_roster_bonus_sound(void) {
    return roster.active && roster.page;
}

/* Keep the native player strip, text position, font, color and alignment.
 * A VS name has one SIS entry with a 14-byte position/color/scale prefix.
 * Only substitute it while its own HSD_Text is drawn. */
static u8 saved_label[64];
u32 melee_roster_label(DrNativeCpu* cpu,u32 entity) {
    static const char* const names[5]={"Male Wire Frame","Female Wire Frame",
        "Master Hand","Crazy Hand","Giga Bowser"};
    if(!roster.active || !roster_on() || !entity)return 0;
    for(unsigned p=0;p<4;p++){
        u32 tag=word(cpu,0x803f0e8c+p*12),text=word(cpu,tag);
        if(word(cpu,text+0x54)!=entity || roster_byte(cpu,tag+0x1b) || roster_byte(cpu,text+0x4d))continue;
        int k=roster.selected[p]?(int)roster.selected[p]-1:
            (roster.page?roster_index(roster_byte(cpu,R_DOORS+36*p+14)):-1);
        if(k<0)return 0;
        u32 buf=word(cpu,text+0x5c),alloc=word(cpu,text+0x64);
        if(!valid(cpu,buf,74) || word(cpu,alloc+4)!=buf || word(cpu,alloc+8)<74 ||
           roster_byte(cpu,buf+9)!=14)return 0;
        roster_transfer(cpu,buf+8,saved_label,sizeof saved_label,0);
        const char* s=names[k];
        unsigned length=(unsigned)strlen(s);
        dr_native_store16(cpu,buf+10,length>12?164:length>9?212:256,cpu->work);
        u32 out=buf+14;
        for(;*s;s++){
            unsigned glyph=(*s==' ')?0xe3:(*s>='a'?*s-'a'+0x24:*s-'A'+10);
            roster_set(cpu,out++,11);
            roster_set(cpu,out++,32);
            roster_set(cpu,out++,glyph);
        }
        roster_set(cpu,out++,15);
        roster_set(cpu,out++,13);
        roster_set(cpu,out,0);
        return buf+8;
    }
    return 0;
}
void melee_label_restore(DrNativeCpu* cpu,u32 address) {
    roster_transfer(cpu,address,saved_label,sizeof saved_label,1);
}
