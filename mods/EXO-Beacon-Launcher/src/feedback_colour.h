/* Original native trail category selection, MIT licensed. */
#ifndef EXO_FEEDBACK_COLOUR_H
#define EXO_FEEDBACK_COLOUR_H
typedef struct {
    uint64_t resource;uint32_t hud,beam;int hud_known,beam_known;const char *name;
} FbTrailColour;
static int fb_colour_read(uint32_t kind,const HfField *field,uint32_t *out) {
    HfLiveValue value={0};
    if(!hf->get_live || !hf->get_live(self,kind,field,&value) || value.now.type!=HF_TYPE_U32 ||
       !isfinite(value.now.number) || value.now.number<0 || value.now.number>UINT32_MAX ||
       floor(value.now.number)!=value.now.number)return 0;
    *out=(uint32_t)value.now.number;return 1;
}
static FbTrailColour fb_trail_colour(uint32_t kind) {
    FbTrailColour choice={.resource=FB_TRAIL_BLUE,.name="blue"};
    const HfField hud=HF_FIELD(StratagemSettings,hud_type),beam=HF_FIELD(StratagemSettings,beam);
    choice.hud_known=fb_colour_read(kind,&hud,&choice.hud) && choice.hud<=4;
    choice.beam_known=fb_colour_read(kind,&beam,&choice.beam) && choice.beam>=1 && choice.beam<=3;
    if(choice.hud_known && choice.hud==3) {
        uint64_t green=hf->resource_hash?hf->resource_hash("local/exo_beacon_launcher/trail/green/particles"):0;
        if(green){choice.resource=green;choice.name="green";}
        return choice;
    }
    if(choice.hud_known && choice.hud==2)return choice;
    if((choice.hud_known && choice.hud==0) || (choice.beam_known && choice.beam==1)) {
        choice.resource=FB_TRAIL_RED;choice.name="red";
    }
    return choice;
}
#endif
