/* ArcWire-specific native thermal contact records. Included in the WCF
   controller after its fixed-point helpers. No gameplay damage over time. */
#define WE_BODIES 256
#define WE_WALLS 128
#define WE_BODY_LIFE (12*TICRATE)
#define WE_WALL_AGE (7*TICRATE)
typedef struct {line_t *line;we_point from,at;} we_block;
typedef struct {mobj_t *actor;int age,gib;fixed_t x,y,z;} we_body;
typedef struct {int used;wcf_arc_wall mark;} we_wall;
static we_body weBodies[WE_BODIES];
static we_wall weWalls[WE_WALLS];
static int weBodyCount, weBodyCursor, weWallCursor;
static mobj_t *weArcVictim,*weArcSource;
static int weArcGibEligible;
void (*R_ArcWireGib)(const mobj_t *,fixed_t,fixed_t,fixed_t)=NULL;
static double weClamp(double x,double lo,double hi){return x<lo?lo:x>hi?hi:x;}
static int weLowTier(const mobj_t *a){
    return a&&!a->player&&!P_AbyssalId(a)&&!P_AbyssalSummoned(a)&&a->info->xdeathstate&&
        (a->type==MT_POSSESSED||a->type==MT_SHOTGUY||a->type==MT_CHAINGUY||a->type==MT_TROOP);
}
int P_WcfArcThermalContact(const mobj_t *source,const mobj_t *target){return target&&target==weArcVictim&&source&&source==weArcSource;}
int P_WcfArcGibDeath(const mobj_t *source,const mobj_t *target){return P_WcfArcThermalContact(source,target)&&weArcGibEligible;}
static we_body *weBodyFind(const mobj_t *a){int i;if(!a||!weBodyCount)return NULL;for(i=0;i<WE_BODIES;i++)if(weBodies[i].actor==a)return weBodies+i;return NULL;}
static we_body *weBodySlot(mobj_t *a){int k,i,oldest=weBodyCursor;we_body*r=weBodyFind(a);if(r)return r;
    for(k=0;k<WE_BODIES;k++){i=(weBodyCursor+k)%WE_BODIES;if(!weBodies[i].actor){++weBodyCount;weBodyCursor=(i+1)%WE_BODIES;return weBodies+i;}if(weBodies[i].age>weBodies[oldest].age)oldest=i;}
    weBodyCursor=(oldest+1)%WE_BODIES;return weBodies+oldest;}
static void weBodyErase(we_body*r){if(r->actor){--weBodyCount;memset(r,0,sizeof *r);}}
static void weBodyOut(const we_body*r,wcf_arc_body*out){out->localX=(float)weU(r->x);out->localY=(float)weU(r->y);out->height=(float)weU(r->z);out->age=r->age;out->gib=r->gib;}
int P_WcfArcBody(const mobj_t*a,wcf_arc_body*out){we_body*r=weBodyFind(a);if(!r)return 0;if(out)weBodyOut(r,out);return 1;}
void P_WcfArcForgetBody(const mobj_t*a){we_body*r=weBodyFind(a);if(r)weBodyErase(r);if(weArcVictim==a)weArcVictim=NULL;if(weArcSource==a)weArcSource=NULL;}
static void weArcDamage(mobj_t*m,mobj_t*owner,we_point contact,int damage){
    int before=m->health,fine=(int)(m->angle>>ANGLETOFINESHIFT),gib=weLowTier(m);
    fixed_t x=m->x,y=m->y,z=m->z;double rad=fmax(1.,weU(m->radius)),height=fmax(1.,weU(m->height));
    double dx=((double)contact.x-x)/FRACUNIT/rad,dy=((double)contact.y-y)/FRACUNIT/rad;
    double cs=weU(finecosine[fine]),sn=weU(finesine[fine]);
    weArcVictim=m;weArcSource=owner;weArcGibEligible=gib;if(P_UcasEnabled())P_UcasDealSpecial(owner,m,WP_ARCWIRE_CONTACT,damage);else P_DamageMobj(m,owner,owner,damage);weArcVictim=weArcSource=NULL;weArcGibEligible=0;
    if(!weLive(m)||m->health>=before)return;
    if(m->health>0&&P_WcfModuleAvailable(7))P_ArcWireTryGround(m);
    {we_body*r=weBodySlot(m);r->actor=m;r->age=0;r->gib=m->health<=0&&(gib||P_UcasEnabled());
        r->x=weFixed(weClamp(dx*cs+dy*sn,-1,1)*FRACUNIT);r->y=weFixed(weClamp(-dx*sn+dy*cs,-1,1)*FRACUNIT);
        r->z=weFixed(weClamp(((double)contact.z-z)/FRACUNIT/height,.12,.88)*FRACUNIT);
        if(gib&&r->gib&&R_ArcWireGib)R_ArcWireGib(m,x,y,weFixed(z+height*.45*FRACUNIT));}
}
static void weArcWallMark(we_block block,we_block a,we_block b,double fa,double fb){
    int k,i,slot=-1,oldest=weWallCursor,side,section;sector_t *back,*front;line_t*l=block.line;
    double half=7.,anchor;wcf_arc_wall mark;
    if(!l)return;side=P_PointOnLineSide(block.from.x,block.from.y,l);if(side<0||side>1||l->sidenum[side]<0)return;
    front=side?l->backsector:l->frontsector;back=side?l->frontsector:l->backsector;if(!front)return;
    if(!back){section=0;anchor=front->floorheight;}
    else if(block.at.z>=back->ceilingheight){section=1;anchor=back->ceilingheight;}
    else if(block.at.z<=back->floorheight){section=2;anchor=back->floorheight;}else return;
    if(a.line==l&&b.line==l&&fabs(fa-fb)<.20&&P_PointOnLineSide(a.from.x,a.from.y,l)==side&&P_PointOnLineSide(b.from.x,b.from.y,l)==side){
        half=weClamp(weDistance(a.at,b.at)*.5+3,7,48);block.at=weLerp(a.at,b.at,.5);
    }
    mark.line=(int)(l-lines);if(mark.line<0||mark.line>=numlines)return;
    mark.side=side;mark.section=section;mark.age=0;mark.x=block.at.x;mark.y=block.at.y;mark.relativeZ=weFixed((double)block.at.z-anchor);mark.halfWidth=weFixed(half*FRACUNIT);
    for(k=0;k<WE_WALLS;k++){
        i=(weWallCursor+k)%WE_WALLS;wcf_arc_wall*r=&weWalls[i].mark;
        if(!weWalls[i].used){if(slot<0)slot=i;continue;}
        if(r->line==mark.line&&r->side==mark.side&&r->section==mark.section&&fabs((double)r->relativeZ-mark.relativeZ)<4*FRACUNIT&&hypot(((double)r->x-mark.x)/FRACUNIT,((double)r->y-mark.y)/FRACUNIT)<4){slot=i;break;}
        if(r->age>weWalls[oldest].mark.age)oldest=i;
    }
    if(slot<0)slot=oldest;weWallCursor=(slot+1)%WE_WALLS;weWalls[slot].used=1;weWalls[slot].mark=mark;
}
void P_WcfArcVisitWalls(void(*visit)(const wcf_arc_wall*,void*),void*opaque){int i;if(visit)for(i=0;i<WE_WALLS;i++)if(weWalls[i].used)visit(&weWalls[i].mark,opaque);}
void P_WcfArcVisitBodies(void(*visit)(const mobj_t*,const wcf_arc_body*,void*),void*opaque){int i;if(visit)for(i=0;i<WE_BODIES;i++)if(weBodies[i].actor){wcf_arc_body out;weBodyOut(weBodies+i,&out);visit(weBodies[i].actor,&out,opaque);}}
static void weThermalTick(void){int i;for(i=0;i<WE_BODIES;i++)if(weBodies[i].actor){we_body*r=weBodies+i;if(!weLive(r->actor)||(r->gib&&r->actor->health>0)){weBodyErase(r);continue;}if(r->age<WE_BODY_LIFE)++r->age;if(r->age>=WE_BODY_LIFE&&r->actor->health>0)weBodyErase(r);}for(i=0;i<WE_WALLS;i++)if(weWalls[i].used&&weWalls[i].mark.age<WE_WALL_AGE)++weWalls[i].mark.age;}
static void weThermalReset(void){memset(weBodies,0,sizeof weBodies);memset(weWalls,0,sizeof weWalls);weBodyCount=weBodyCursor=weWallCursor=0;weArcVictim=weArcSource=NULL;weArcGibEligible=0;}
