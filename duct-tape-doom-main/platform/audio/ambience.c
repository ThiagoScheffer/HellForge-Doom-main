/* How the ambient spots reach the listener, every tic. Every spot of a kind
 * in reach counts, not just the loudest. One that lies in another sector is
 * heard the way the map's openings let it through (acoustic_graph.h): round
 * corners it is farther, through a shut door or a window's glass quieter and
 * duller, and it comes from the opening it arrives by. One in the listener's
 * own sector is heard straight, with a ray through the map now and then for
 * pillars and odd corners. Each spot eases over a few tenths of a second, so
 * sounds hand over smoothly. A kind plays in up to three layers, the spots
 * shared among them, so a room full of computers sounds fuller rather than
 * only louder; the wind is one field all openings and open air add into, and
 * the rain the same field again while it rains, tapping on every whole
 * pane of a window that looks out under the sky.
 * Under it all a faint room tone runs. See ambience.h. */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "doomstat.h"
#include "p_local.h"
#include "../game_profile.h"
#include "acoustic_graph.h"
#include "ambience_spots.h"
#include "wind_ambience_rules.h"
#include "map.h"
#include "occlusion.h"
#include "living_acoustics.h"

static unsigned living_mask=31;
static float living_volume=.65f;
void Ambience_Living(unsigned mask,float volume) {living_mask=mask&31u;living_volume=isfinite(volume)?fmaxf(0,fminf(volume,1.5f)):0;}
static int living_lower(const spots_t *list,float x) {
    int lo=0,hi=list->count;while(lo<hi){int m=lo+(hi-lo)/2;if(list->spot[m].x<x)lo=m+1;else hi=m;}return lo;
}

#define EAR 41.0f
#define STEADY_LAMP 0.3f   /* a lamp in a steady light only murmurs; a flickering one buzzes */
#define EASE_SECONDS 0.4f  /* how fast a spot's loudness follows the listener */
#define MEASURE_EVERY 6    /* tics between a ray's measurements in the listener's sector */
#define MEASURE_MOVED 16.0f /* a ray waits until the listener moves this far, */
#define MEASURE_DOORS 35   /* or this many tics pass */
#define FADE_DB 30.0f      /* how far a sound falls, evenly in decibels, across its reach */
#define FAR_HZ 1500.0f     /* how dull it has grown at the edge of its reach */
#define THROUGH_WALL 0.25f /* what gets through solid wall when no way round is louder */
#define THROUGH_WALL_WIND 0.1f
#define OPEN_AIR 0.8f      /* the wind's own strength around a listener out under the sky */
#define PI_F 3.14159265f

static int dynamic_wind=1;
static float raining; /* how hard it rains (Ambience_Rain) */

static float units(fixed_t v) { return v / (float)FRACUNIT; }

/* Falling evenly in decibels with distance, a long quiet tail, only the
   last stretch tapering to nothing. data is the kind's reach_t. */
static float fade(float distance, const void *data)
{
    const reach_t *r = data;
    if (distance >= r->range) return 0;
    float far = distance <= r->near ? 0 : (distance - r->near) / (r->range - r->near);
    return powf(10, -FADE_DB / 20 * far) * (1 - far * far * far * far);
}
/* Far off it grows dull, a sound coming apart rather than switched off. */
static float dulled(float distance, const reach_t *r, int on)
{
    if (!on) return 20000;
    float far = distance <= r->near ? 0 : fminf((distance - r->near) / (r->range - r->near), 1);
    return 20000 * powf(FAR_HZ / 20000, far);
}

/* In the listener's own sector the way is straight; a ray through the map
   finds what stands in it, measured now and then and once they have moved. */
static void ray(spot_t *s, int index, float lx, float ly, int walls, int fresh)
{
    int moved = fabsf(lx - s->measured_x) + fabsf(ly - s->measured_y) > MEASURE_MOVED;
    if (!fresh && ((gametic + index) % MEASURE_EVERY || (!moved && gametic - s->measured < MEASURE_DOORS))) return;
    s->measured_x = lx; s->measured_y = ly; s->measured = gametic;
    float cutoff = Occlusion_Cutoff((fixed_t)(s->x * FRACUNIT), (fixed_t)(s->y * FRACUNIT), (fixed_t)(s->z * FRACUNIT), walls, 0);
    s->muffle_to = cutoff < 1000 ? THROUGH_WALL : cutoff < 2000 ? 0.75f : 1;
    s->cutoff_to = cutoff;
}

void Ambience_Update(ambience_voice_t voices[AMBIENT_KINDS][AMBIENCE_LAYERS], float level, int walls, int distance,
                     ambience_strike_t *strike, ambience_voice_t *computer_body)
{
    memset(voices, 0, sizeof(ambience_voice_t) * AMBIENT_KINDS * AMBIENCE_LAYERS);
    if (computer_body) *computer_body = (ambience_voice_t){0};
    strike->due = 0;
    const mobj_t *listener = players[consoleplayer].mo;
    if (gamestate != GS_LEVEL || !listener || !listener->subsector || !numsectors) return;
    if (ambience_built != r_levelserial) Ambience_Build();
    float lx = units(listener->x), ly = units(listener->y), lz = units(listener->z) + EAR;
    float facing = listener->angle * (2 * PI_F / 4294967296.0f);
    int here = (int)(listener->subsector->sector - sectors);
    float strike_level = 0, ease = 1 - expf(-1.0f / (EASE_SECONDS * TICRATE));
    if (walls) Acoustic_Follow();
    /* Out under the sky the listener is in the wind, whatever spots lie
       about; eased, so stepping out of a door blows up rather than switches. */
    static float open_air, open_rain;
    int sky = Map_Sky(listener->subsector->sector);
    open_air += ((sky && Game_HasEffect(GAME_EFFECT_WIND) ? 1 : 0) - open_air) * ease;
    open_rain += ((sky ? 1 : 0) - open_rain) * ease;

    for (int k = 0; k < AMBIENT_KINDS; ++k)
    {
        if (k == AMBIENT_ROOM) continue;
        int living_kind=HF_LivingKind(k);
        if(living_kind && (!(living_mask&(1u<<(k-HF_LIVING_FIRST))) || living_volume<=0 || level<=0))continue;
        const reach_t *r = &ambience_reach[k];
        float sum2[AMBIENCE_LAYERS] = {0}, pan[AMBIENCE_LAYERS] = {0}, dull[AMBIENCE_LAYERS] = {0};
        /* The rain is the wind's field again, as loud as it rains; it taps
           on the windows as hard. */
        float amount = k == AMBIENT_RAIN || k == AMBIENT_GLASS_RAIN ? raining : 1;
        if(k==AMBIENT_WIND) {
            const uint32_t seed=(uint32_t)r_levelserial*0x9e3779b9u^
                (uint32_t)gameepisode*0x85ebca6bu^(uint32_t)gamemap*0xc2b2ae35u;
            amount=WindAmbience_Gain(dynamic_wind,seed,leveltime,TICRATE,raining);
        }
        if(living_kind)amount*=living_volume;
        if (amount < 1e-3f) continue;
        float open = k == AMBIENT_WIND ? open_air : k == AMBIENT_RAIN ? open_rain : 0;
        if (open > 1e-3f)
        {
            float v = OPEN_AIR * open;
            sum2[0] = v * v; pan[0] = v * v * 128; dull[0] = v * v * logf(20000);
        }
        int first=living_kind?living_lower(&ambience_spots[k],lx-r->range):0;
        int end=living_kind?living_lower(&ambience_spots[k],lx+r->range):ambience_spots[k].count;
        /* Select the strongest plausible sources before any graph/ray work.
           A small fixed min-heap gives O(candidates log cap) worst-case work;
           the index breaks ties deterministically. Legacy sources are untouched. */
        int candidates[HF_LIVING_AUDIBLE_SPOTS], count=0;
        float scores[HF_LIVING_AUDIBLE_SPOTS];
        if(living_kind) {
            const spots_t *list=&ambience_spots[k];
            for(int i=first;i<end;++i){
                const spot_t *s=&list->spot[i];if(!(s->size>0))continue;
                float dx=s->x-lx,dy=s->y-ly,dz=s->z-lz,d2=dx*dx+dy*dy+dz*dz;
                if(d2>=r->range*r->range)continue;
                float score=fminf(s->size/r->full,2.25f)/(1+d2/(r->near*r->near));
                if(count<HF_LIVING_AUDIBLE_SPOTS){
                    int j=count++;while(j>0){int parent=(j-1)/2;if(scores[parent]<=score)break;scores[j]=scores[parent];candidates[j]=candidates[parent];j=parent;}
                    scores[j]=score;candidates[j]=i;
                }else if(score>scores[0]){
                    int j=0;while(2*j+1<count){int child=2*j+1;if(child+1<count && scores[child+1]<scores[child])++child;if(scores[child]>=score)break;scores[j]=scores[child];candidates[j]=candidates[child];j=child;}
                    scores[j]=score;candidates[j]=i;
                }
            }
            /* Preserve stable accumulation order and the existing layer ID. */
            for(int j=1;j<count;++j){int id=candidates[j],n=j;while(n>0&&candidates[n-1]>id){candidates[n]=candidates[n-1];--n;}candidates[n]=id;}
        }
        int iterations=living_kind?count:end-first;
        for (int j = 0; j < iterations; ++j)
        {
            int i=living_kind?candidates[j]:first+j;
            spot_t *s = &ambience_spots[k].spot[i];
            /* Only on glass, and not once it has broken. */
            if (s->line >= 0 && !Acoustic_GlassWhole(s->line)) continue;
            float lit = 1, was = s->light;
            int living = 0;
            if (k == AMBIENT_LAMP) { lit = Ambience_LampLight(s, &living); s->light = lit; }
            float dx = s->x - lx, dy = s->y - ly, dz = s->z - lz, d = sqrtf(dx * dx + dy * dy + dz * dz);
            /* No way round is shorter than straight. */
            if (d >= r->range || s->size <= 0) continue;
            int fresh = gametic - s->heard > 2;
            float target, cutoff, fx = s->x, fy = s->y;
            if (!walls) { target = fade(d, r); cutoff = dulled(d, r, distance); }
            else if (s->sector == here)
            {
                ray(s, i, lx, ly, walls, fresh);
                target = fade(d, r) * s->muffle_to;
                cutoff = fminf(s->cutoff_to, dulled(d, r, distance));
            }
            else
            {
                /* The ways round, unless solid wall lets more through. */
                acoustic_heard_t h;
                float wall = fade(d, r) * (k == AMBIENT_WIND || k == AMBIENT_RAIN ? THROUGH_WALL_WIND : THROUGH_WALL);
                /* However many ways it comes by, never louder than in the open. */
                if (Acoustic_Heard(s->x, s->y, s->sector, fade, r, &h) && h.gain > wall)
                { target = fminf(h.gain, fade(d, r)); cutoff = fminf(h.cutoff, dulled(h.distance, r, distance)); fx = h.from_x; fy = h.from_y; }
                else { target = wall; cutoff = fminf(500, dulled(d, r, distance)); }
            }
            if (fresh) { s->muffle = target; s->cutoff = cutoff; }
            else { s->muffle += (target - s->muffle) * ease; s->cutoff *= powf(cutoff / s->cutoff, ease); }
            s->heard = gametic;
            float v = fminf(sqrtf(s->size / r->full), 1.5f) * s->muffle;
            if (k == AMBIENT_LAMP)
            {
                v *= (living || s->standing ? 1 : STEADY_LAMP) * lit;
                if (living && lit - was > 0.3f && v > strike_level)
                {
                    strike_level = v;
                    *strike = (ambience_strike_t){ 1, s->x, s->y, s->z, 0 };
                }
            }
            if (v < 1e-4f) continue;
            /* Panned as DMX pans, toward where it comes in; centered when it is all around. */
            float ax = fx - lx, ay = fy - ly;
            float sep = 128 - 96 * sinf(atan2f(ay, ax) - facing) * fminf(hypotf(ax, ay) / 64, 1);
            /* The wind is one field the openings add up into, not separate emitters. */
            int l = k == AMBIENT_WIND || k == AMBIENT_RAIN ? 0 : i % AMBIENCE_LAYERS;
            sum2[l] += v * v; pan[l] += v * v * sep; dull[l] += v * v * logf(s->cutoff);
        }
        /* The cap is on the kind as a whole: more layers make it fuller, not louder. */
        float total2 = 0;
        for (int l = 0; l < AMBIENCE_LAYERS; ++l) total2 += sum2[l];
        float cap = total2 > 1.5f * 1.5f ? 1.5f / sqrtf(total2) : 1;
        /* One continuous body follows the same audible computer field. The
           mixer shares its budget with the three alternative activity takes. */
        if (k == AMBIENT_COMPUTER && computer_body && total2 > 1e-8f)
        {
            float where = 0, cutoff = 0;
            for (int l = 0; l < AMBIENCE_LAYERS; ++l) { where += pan[l]; cutoff += dull[l]; }
            float gain = sqrtf(total2) * cap * Ambient_Level(k) * level * amount, sep = where / total2;
            *computer_body = (ambience_voice_t){ gain * fminf(1, (254 - sep) / 127), gain * fminf(1, sep / 127),
                                                0.8f * gain, expf(cutoff / total2) };
        }
        for (int l = 0; l < AMBIENCE_LAYERS; ++l)
        {
            if (sum2[l] < 1e-8f) continue;
            float gain = sqrtf(sum2[l]) * cap * Ambient_Level(k) * level * amount, sep = pan[l] / sum2[l];
            voices[k][l] = (ambience_voice_t){ gain * fminf(1, (254 - sep) / 127), gain * fminf(1, sep / 127),
                                               0.8f * gain, expf(dull[l] / sum2[l]) };
        }
    }
    /* Shared RMS gain budget across all new profiles; legacy voices untouched. */
    float energy=0;
    for(int k=HF_LIVING_FIRST;k<AMBIENT_KINDS;++k)for(int l=0;l<AMBIENCE_LAYERS;++l) {
        ambience_voice_t *v=&voices[k][l];energy+=.5f*(v->left*v->left+v->right*v->right);
    }
    float budget=level*living_volume*.85f;
    if(energy>budget*budget && energy>0){float scale=budget/sqrtf(energy);
        for(int k=HF_LIVING_FIRST;k<AMBIENT_KINDS;++k)for(int l=0;l<AMBIENCE_LAYERS;++l){ambience_voice_t *v=&voices[k][l];v->left*=scale;v->right*=scale;v->send*=scale;}}
    /* The room tone runs all the time, very quietly; whatever else is heard
       covers it, so silence bottoms out instead of a sound waking up. */
    float tone = level * Ambient_Level(AMBIENT_ROOM);
    voices[AMBIENT_ROOM][0] = (ambience_voice_t){ tone, tone, 0.8f * tone, 20000 };
    if (strike->due) strike->level = strike_level * level;
}

void Ambience_Silence(float x, float y, float z, float radius)
{
    static const int fixtures[] = { AMBIENT_LAMP, AMBIENT_CRT, AMBIENT_COMPUTER, AMBIENT_ELECTRICAL };
    if (ambience_built != r_levelserial) return;
    for (int f = 0; f < 4; ++f)
        for (int i = 0; i < ambience_spots[fixtures[f]].count; ++i)
        {
            spot_t *s = &ambience_spots[fixtures[f]].spot[i];
            float dx = s->x - x, dy = s->y - y, dz = s->z - z;
            if (dx * dx + dy * dy + dz * dz < radius * radius) s->size = 0;
        }
}

void Ambience_Glaze(int line, int whole) { Acoustic_Glass(line, whole); }
void Ambience_ShowGlass(int shown) { Acoustic_ShowGlass(shown); }
void Ambience_DynamicWind(int enabled) { dynamic_wind=enabled!=0; }
void Ambience_Rain(float amount) { raining = amount < 0 ? 0 : amount > 1 ? 1 : amount; }
