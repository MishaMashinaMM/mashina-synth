/* SPDX-License-Identifier: GPL-3.0-only */
static const char *ms_macro_short(const uint8_t *r)
{
    unsigned type=r[2],id=r[3];ms_control_cell c;
    if(ms_macro_get(r[1]>>4,type,id,&c))return c.label;
    static const char *const names[]={"?","HOME","ENV","LFO","OSC","TABLE","GRAIN","PATCH","FX","FX","MIX","EQ"};
    return type<sizeof names/sizeof names[0]?names[type]:"?";
}
static void ms_macro_destination(const uint8_t *r,char *b,unsigned n)
{
    unsigned type=r[2],id=r[3],page=id>>6,target=(id>>2)&15u,k=id&3u;
    b[0]='T';b[1]=(char)('1'+(r[1]>>4));b[2]=' ';b[3]=0;
    char unit[12]="";
    if(type==MS_MC_OSC||type==MS_MC_TABLE||type==MS_MC_GRAIN){
        str_cpy(unit,"OSC1 ",sizeof unit);unit[3]=(char)('1'+target);
    }else if(type==MS_MC_ENV){
        if(id>=4){str_cpy(unit,"ENV1 ",sizeof unit);unit[3]=(char)('0'+id/4);}else str_cpy(unit,"AMP ",sizeof unit);
    }else if(type==MS_MC_LFO){
        if(page==2){str_cpy(unit,"MOD ",sizeof unit);fmt_int(unit+4,target+1);str_cpy(unit+str_len(unit)," ",sizeof unit-str_len(unit));}
        else {str_cpy(unit,"LFO1 ",sizeof unit);unit[3]=(char)('1'+page*2+k/2);}
    }else if(type==MS_MC_PATCH)str_cpy(unit,"PATCH ",sizeof unit);
    else if(type==MS_MC_GLOBAL_FX||type==MS_MC_EQ){str_cpy(b,"GLOBAL ",n);}
    else if(type==MS_MC_TRACK_FX)str_cpy(unit,"FX ",sizeof unit);
    str_cpy(b+str_len(b),unit,n-str_len(b));str_cpy(b+str_len(b),ms_macro_short(r),n-str_len(b));
    if(!ms_macro_enabled(r))str_cpy(b+str_len(b)," SUSP",n-str_len(b));
}
