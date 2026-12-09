/* SPDX-License-Identifier: GPL-3.0-only */
/* Included by the SYNTH bridge in MIDI control after CM rows exist.
 * MIDI application runs on the serialized audio event path; it does not
 * write flash, allocate memory, change samples or retrigger existing notes. */
static const uint8_t ms_track_fx_ids[]={P_DIST,P_CHOR,P_DLY,P_REV,P_DTYPE,P_DTONE,P_APDEP,P_APRATE,P_APSYNC,P_APWAVE};
static const uint8_t ms_global_ids[]={G_BPM,G_TUNE,G_ROUTE,G_DJF,G_DTIME,G_DFDBK,G_DCOLOR,G_DMIX,G_RSIZE,G_RDAMP,G_CRATE,G_CDEPTH,G_CLIP,G_RTYPE,G_CSTER,G_WIDTH,G_DTYPE,G_DPING,G_DMOD,G_RMOD,G_RRATE,G_RPRE,G_RFILT,G_RWIDE,G_DPIT,G_DSPRY,G_PUNCH,G_DUCK,G_DREL,G_SLMODE,G_SLPAT,G_SLRATE,G_SLDEP,G_SLT1,G_SLT1+1,G_SLT1+2,G_SLT1+3,G_SLFX,G_SLPLEN,G_SLPQ,G_SLP0+0,G_SLP0+1,G_SLP0+2,G_SLP0+3,G_SLP0+4,G_SLP0+5,G_SLP0+6,G_SLP0+7,G_SLP0+8,G_SLP0+9,G_SLP0+10,G_SLP0+11,G_SLP0+12,G_SLP0+13,G_SLP0+14,G_SLP0+15};

static int ms_macro_get(unsigned t,unsigned type,unsigned id,ms_control_cell *c)
{
    if(t>=MS_TRACKS||!ms_macro_address_valid(type,id))return 0;
    if(type<MS_MC_TRACK_FX)return ms_macro_control_get(&ms_fm1_pool,t,type,id,c);
    const param_desc_t *d=0;int32_t x=0;
    if(type==MS_MC_TRACK_FX){unsigned k=ms_track_fx_ids[id];d=&TP[k];x=trk[t].p[k];}
    else if(type==MS_MC_GLOBAL_FX){unsigned k=ms_global_ids[id];d=&GP[k];x=song.g[k];}
    else if(type==MS_MC_MIX){unsigned k=id?P_PAN:P_LEVEL;d=&TP[k];x=trk[t].p[k];}
    else if(type==MS_MC_EQ){static const char *const n[]={"LOW","MID","HIGH"};
        *c=(ms_control_cell){n[id],"dB",0,global_eq_gain[id],-15,15,MS_BAR_BIPOLAR,1};return 1;}
    if(!d||!d->label||d->max<=d->min)return 0;
    *c=(ms_control_cell){d->label,"",0,x,d->min,d->max,MS_BAR_UNIPOLAR,1};return 1;
}
static unsigned ms_macro_enabled(const uint8_t *r)
{
    ms_control_cell c;return ms_macro_row_valid(r)&&ms_macro_get(r[1]>>4,r[2],r[3],&c);
}
static int ms_macro_set(unsigned t,unsigned type,unsigned id,unsigned v)
{
    ms_control_cell c;if(!ms_macro_get(t,type,id,&c))return 0;
    if(type<MS_MC_TRACK_FX)return ms_macro_control_set(&ms_fm1_pool,t,type,id,v);
    int16_t x=(int16_t)(c.min+((int32_t)v*(c.max-c.min)+63)/127);
    if(type==MS_MC_TRACK_FX)trk[t].p[ms_track_fx_ids[id]]=x;
    else if(type==MS_MC_GLOBAL_FX)song.g[ms_global_ids[id]]=x;
    else if(type==MS_MC_MIX)trk[t].p[id?P_PAN:P_LEVEL]=x;
    else if(type==MS_MC_EQ)global_eq_gain[id]=x;
    return 1;
}
static int ms_macro_apply_midi(unsigned ch,unsigned cc,unsigned value)
{
    unsigned hit=0;
    if(!ms_fm1_ready||ms_sample_changing)return 0;
    for(unsigned i=0;i<cm_count&&i<MS_MACROS;++i){
        const uint8_t *r=cm_rows[i];
        if(r[0]!=cc||(r[1]&15)!=ch||!(r[4]&MS_MC_ON)||!ms_macro_row_valid(r))continue;
        hit=1; /* suspended destinations consume their learned CC too */
        ms_macro_set(r[1]>>4,r[2],r[3],ms_macro_value(r,value));
    }
    return hit;
}
