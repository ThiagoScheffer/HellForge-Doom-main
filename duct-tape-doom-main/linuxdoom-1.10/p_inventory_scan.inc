/* Independent HUD ray. P_PathTraverse uses synchronous blockmap scratch, but
 * this callback never touches native targeting state, RNG, or actor state.
 * Masked midtextures are conservative blockers; no through-wall scanning. */
static struct {
    const mobj_t *viewer;
    sector_t *sector;
    fixed_t eyeZ,dz,limit;
    equipment_target_t result;
} eqScan;
static int eqInside(sector_t *s,fixed_t z) {
    return s && z>s->floorheight && z<s->ceilingheight;
}
static boolean eqScanTraverse(intercept_t *in) {
    int64_t zz=(int64_t)eqScan.eyeZ+FixedMul(eqScan.dz,in->frac);
    if(zz<INT32_MIN||zz>INT32_MAX)return false;
    fixed_t z=(fixed_t)zz;
    if(in->frac>=eqScan.limit||!eqInside(eqScan.sector,z))return false;
    if(in->isaline){
        line_t *line=in->d.line;sector_t *next;int side;
        if(!line->frontsector||!line->backsector||!(line->flags&ML_TWOSIDED))return false;
        side=eqScan.sector==line->frontsector?0:eqScan.sector==line->backsector?1:-1;
        if(side<0||line->sidenum[side]<0||line->sidenum[1-side]<0)return false;
        if(sides[line->sidenum[side]].midtexture||sides[line->sidenum[1-side]].midtexture)return false;
        next=side?line->frontsector:line->backsector;
        if(!eqInside(next,z))return false;
        eqScan.sector=next;return true;
    }else{
        mobj_t *mo=in->d.thing;
        if(P_DropItemsScannerEnabled()&&mo!=eqScan.viewer&&(mo->flags&MF_SPECIAL)&&z>=mo->z&&(int64_t)z<=(int64_t)mo->z+mo->height){
            int origin=P_DropItemsOrigin(mo);
            if(origin){eqScan.result.type=mo->type;eqScan.result.rewardOrigin=origin;eqScan.result.rewardHellfire=P_DropItemsHellfire(mo);return false;}
        }
        if(mo==eqScan.viewer||!(mo->flags&(MF_SOLID|MF_SHOOTABLE))||z<mo->z||(int64_t)z>(int64_t)mo->z+mo->height)return true;
        if(!mo->player&&(mo->flags&MF_SHOOTABLE)&&mo->health>0&&((mo->flags&MF_COUNTKILL)||mo->type==MT_SKULL||mo->type==MT_SHADOWS||P_AbyssalId(mo))&&(!(mo->flags&MF_SHADOW)||mo->type==MT_SHADOWS)&&mo->info){
            eqScan.result.type=mo->type;eqScan.result.health=mo->health;eqScan.result.maxHealth=mo->info->spawnhealth;
            eqScan.result.hellfireBurn=P_HellfireRemaining(mo);eqScan.result.hellfireBlind=P_HellfireBlind(mo);
            eqScan.result.abyssalId=P_AbyssalId(mo);
            eqScan.result.abyssalAbilities=P_AbyssalAbilities(mo);
            const abyssal_definition_t *def=P_AbyssalDefinition(eqScan.result.abyssalId);
            if(def)eqScan.result.maxHealth=P_AbyssalMaxHealth(mo);
        }
        return false;
    }
}
int P_InventoryScan(const player_t *p,float yaw,float pitch,equipment_target_t *out){
    fixed_t x,y,z,x2,y2;float dx,dy,dz;subsector_t *sub;
    if(!out)return 0;
    memset(out,0,sizeof(*out));
    if(!p||!p->mo||P_InventoryMode(p)!=2||!isfinite(yaw)||!isfinite(pitch))return 0;
    /* A bounded short ray is enough for the HUD, not a weapon trace. */
    dx=1024.f*cosf(pitch)*cosf(yaw);dy=1024.f*cosf(pitch)*sinf(yaw);dz=1024.f*sinf(pitch);
    if(hypotf(dx,dy)<1.f)return 0;
    x=p->mo->x;y=p->mo->y;z=p->viewz;P_PeekShotOrigin(p->mo,&x,&y,&z);
    if((double)x+dx*FRACUNIT>INT32_MAX||(double)x+dx*FRACUNIT<INT32_MIN||
       (double)y+dy*FRACUNIT>INT32_MAX||(double)y+dy*FRACUNIT<INT32_MIN)return 0;
    x2=x+(fixed_t)(dx*FRACUNIT);y2=y+(fixed_t)(dy*FRACUNIT);
    memset(&eqScan,0,sizeof(eqScan));sub=R_PointInSubsector(x,y);if(!sub||!sub->sector)return 0;
    eqScan.viewer=p->mo;eqScan.sector=sub->sector;
    eqScan.eyeZ=z;eqScan.dz=(fixed_t)(dz*FRACUNIT);eqScan.limit=FRACUNIT;
    if(SV_Active()){
        float f=SV_Trace(x/(float)FRACUNIT,y/(float)FRACUNIT,z/(float)FRACUNIT,dx,dy,dz,NULL,NULL);
        if(!isfinite(f)||f<0){memset(&eqScan,0,sizeof(eqScan));return 0;}
        if(f<1.f)eqScan.limit=(fixed_t)(f*FRACUNIT);
    }
    P_PathTraverse(x,y,x2,y2,PT_ADDLINES|PT_ADDTHINGS,eqScanTraverse);
    *out=eqScan.result;memset(&eqScan,0,sizeof(eqScan));return out->health>0||out->rewardOrigin!=0;
}
