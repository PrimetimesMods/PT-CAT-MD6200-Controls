// Dirt Town 8bc760ee0dcf, Win64. Include after modloader.h. All calls into the
// game are synchronous on ML_TICK. No site, machine or bore pointer is retained.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <math.h>
#include <string.h>

enum { ROCK_INVALID, ROCK_READY, ROCK_OPEN, ROCK_ARMED, ROCK_WET, ROCK_BLOCKED, ROCK_FULL };
enum { ROCK_MAX_CHARGES=30 };
typedef struct {
    double x,y,z;
    float depth;
    int count,cap,state;
    uint64_t id;
} RockSpot;

// The native site owns this array. It may reallocate on insertion and compact
// on removal. The bore ID, not an array index, is the link between presses.
typedef struct {
    double pos[4];
    float dir[4],depth;
    uint8_t charged,anchored;
    uint8_t pad36[10];
    uint64_t id;
    int32_t owner;
    uint8_t pad4c[12];
    int32_t body;
    uint8_t pad5c[40];
    int32_t fire_tick;
    uint8_t pad88[24];
} RockBore;
_Static_assert(sizeof(RockBore)==0xa0 && offsetof(RockBore,charged)==0x34 &&
               offsetof(RockBore,id)==0x40 && offsetof(RockBore,owner)==0x48 &&
               offsetof(RockBore,body)==0x58 && offsetof(RockBore,fire_tick)==0x84,
               "native bore layout");

typedef float (*RockHeightFn)(uintptr_t,float,float);
typedef uint8_t (*RockGroundFn)(uintptr_t,const double*,const float*,float,double*,float*);
typedef uint8_t (*RockObjectFn)(uintptr_t,const double*,const float*,float,double*,float*,int32_t*);
typedef uint8_t (*RockWaterFn)(uintptr_t,const RockBore*);
typedef int32_t (*RockNearestFn)(uintptr_t,const double*);
typedef void (*RockDrillFn)(uintptr_t,const double*,const float*,float,int32_t);
typedef void (*RockPlantFn)(uintptr_t,uint64_t);
typedef struct {
    const MLApi *api;
    RockHeightFn height;
    RockGroundFn ground;
    RockObjectFn object;
    RockWaterFn wet;
    RockNearestFn nearest;
    RockDrillFn drill;
    RockPlantFn plant;
    // Recheck the rig's work interlock immediately before each edit, after
    // terrain queries that can overlap a newer Luau sample.
    int (*can_write)(uintptr_t);
} RockBindings;
static RockBindings rock;

// Check the game's own caller, target, and entry bytes. Never guess addresses
// on another build. Do not alter any instructions, tool slots, or save data.
static int rock_init(const MLApi *api){
    static const struct { uint32_t call,fn; uint8_t entry[8]; } rows[]={
        {0xfb1d85,0xd17430,{0xc5,0xfa,0x10,0x81,0x24,0x3a,0,0}},
        {0xd22074,0x4b4d00,{0x57,0x56,0x53,0x48,0x81,0xec,0x70,1}},
        {0xd220cb,0x4b51a0,{0x57,0x56,0x53,0x48,0x81,0xec,0x70,1}},
        {0xd31385,0xd30cf0,{0x53,0x48,0x81,0xec,0x90,0,0,0}},
        {0xd26d0d,0xd25840,{0x4c,0x8b,0x81,0xf0,9,0,0,0x4d}},
        {0xd32e1f,0xd32350,{0x41,0x57,0x41,0x56,0x57,0x56,0x53,0x48}},
        {0xda2e57,0xd328a0,{0x48,0x81,0xec,0x98,0,0,0,0x48}},
        {0xd325f4,0xd31d90,{0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54}},
        {0xd32956,0xd31d90,{0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54}},
        {0xd31ea6,0xd30e30,{0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54}}
    };
    memset(&rock,0,sizeof rock);
    if(!api || api->version<5 || !api->game || !api->engine || !api->Session ||
       !api->game_id || strcmp(api->game_id,"8bc760ee0dcf"))return 0;
    uint8_t *g=api->game;
    for(size_t k=0;k<sizeof rows/sizeof rows[0];++k){
        uint32_t a=rows[k].call,delta;
        memcpy(&delta,g+a+1,4);
        if(g[a]!=0xe8 || a+5+delta!=rows[k].fn ||
           memcmp(g+rows[k].fn,rows[k].entry,8))return 0;
    }
    rock=(RockBindings){api,(RockHeightFn)(g+rows[0].fn),(RockGroundFn)(g+rows[1].fn),
        (RockObjectFn)(g+rows[2].fn),(RockWaterFn)(g+rows[3].fn),
        (RockNearestFn)(g+rows[4].fn),(RockDrillFn)(g+rows[5].fn),
        (RockPlantFn)(g+rows[6].fn),NULL};
    return 1;
}
static float rock_f(uintptr_t p){float f;memcpy(&f,(const void*)p,4);return f;}
static int32_t rock_i(uintptr_t p){int32_t i;memcpy(&i,(const void*)p,4);return i;}
static uintptr_t rock_u(uintptr_t p){uintptr_t u;memcpy(&u,(const void*)p,8);return u;}
static int rock_inside(uintptr_t site,float x,float z,float cell){
    // Respect both the active physics grid and the site's playable map.
    const int offsets[]={0x3a34,0x2c20};
    const int sizes[]={0x3a14,0x2c28};
    for(int i=0;i<2;++i){
        double a=(double)x/cell-rock_i(site+offsets[i]);
        double b=(double)z/cell-rock_i(site+offsets[i]+4);
        if(a<0 || b<0 || a>=rock_i(site+sizes[i]) || b>=rock_i(site+sizes[i]+4))return 0;
    }
    return 1;
}
// The game's Win64 callers pass the two vector arguments indirectly in
// RDX and R8. A Jolt vector has an additional lane repeating z. Keep all
// four lanes accessible and aligned even for builds using unaligned loads.
static _Alignas(16) const float rock_down[4]={0,-1,0,0};
static int rock_probe(uintptr_t site,double x,double z,RockSpot *s){
    if(!s)return ROCK_INVALID;
    *s=(RockSpot){.x=x,.z=z};
    if(!rock.api || !site)return ROCK_INVALID;
    int32_t player=rock_i(site+0x15c14);
    size_t n=rock_u(site+0x9f0);
    const RockBore *bores=(const RockBore*)rock_u(site+0x9e8);
    s->cap=rock_i(site+0x116f8);
    s->depth=rock_f(site+0x116e0);
    if(player!=0 || n>rock_u(site+0x9f8) || n>65536 || (n && !bores) ||
       s->cap<1 || !(s->depth>=0.05f && s->depth<=100))return ROCK_INVALID;
    for(size_t i=0;i<n;++i)if(bores[i].charged && bores[i].owner==player)++s->count;
    float cell=rock_f(site+0x3a24);
    if(!isfinite(x) || !isfinite(z) || !(cell>.01f && cell<100) ||
       !rock_inside(site,(float)x,(float)z,cell) ||
       !rock_u(site+0x3a98) || !rock_u(site+0x4a40+0x28))return ROCK_INVALID;

    // Use the same two downward rays as the hand tool. A cell sample is just
    // the starting estimate. The physical terrain intersection sets the tip.
    float y0=rock.height(site,(float)x,(float)z);
    if(!isfinite(y0))return ROCK_INVALID;
    _Alignas(32) double origin[4]={x,(double)y0+0.90,z,z}, hit[4], other[4];
    _Alignas(16) float normal[4],object_normal[4];
    int32_t object=-1;
    if(!rock.ground(site+0x4a40,origin,rock_down,1.8f,hit,normal) ||
       !isfinite(hit[1]) || fabs(hit[1]-y0)>.90)return ROCK_INVALID;
    s->y=hit[1];
    // A vertical rig is limited to terrain. Reject faces, ledges, and a loose
    // rock in the path rather than drilling into the ground underneath it.
    if(!(normal[1]>=.82f && normal[1]<=1.01f) ||
       (rock.object(site+0x4a40,origin,rock_down,1.8f,other,object_normal,&object) &&
        other[1]>s->y+.015))return s->state=ROCK_BLOCKED;
    _Alignas(32) RockBore sample={.pos={x,s->y,z,z},.dir={0,-1,0,0},.body=-1};
    int32_t index=rock.nearest(site,sample.pos);
    if(index>=0){
        if((size_t)index>=n)return ROCK_INVALID;
        const RockBore *b=&bores[index];
        s->id=b->id;
        if(!b->id || b->anchored || b->body!=-1 || !(b->depth>0))
            return s->state=ROCK_BLOCKED;
        if(b->charged)return s->state=(b->owner==player && b->fire_tick<0?ROCK_ARMED:ROCK_BLOCKED);
        // Use a tighter centering tolerance for insertion than the belt's
        // general exclusion radius, so the physical bit stays over the hole.
        double dx=b->pos[0]-x,dz=b->pos[2]-z;
        if(!(dx*dx+dz*dz<=.12*.12 && fabs(b->pos[1]-s->y)<=.10))
            return s->state=ROCK_BLOCKED;
        if(rock.wet(site,b))return s->state=ROCK_WET;
    }else if(rock.wet(site,&sample))return s->state=ROCK_WET;
    if(s->count>=s->cap || s->count>=ROCK_MAX_CHARGES)return s->state=ROCK_FULL;
    return s->state=(index>=0?ROCK_OPEN:ROCK_READY);
}
static int rock_permitted(uintptr_t site){
    int player=0;
    return rock.api && site && rock.can_write && !rock.api->Session(&player) && rock_i(site+0x15c14)==0;
}
static int rock_drill(uintptr_t site,RockSpot *s){
    if(!s || s->state!=ROCK_READY || !rock_permitted(site))return 0;
    RockSpot target=*s;
    if(rock_probe(site,target.x,target.z,s)!=ROCK_READY || fabs(target.y-s->y)>.045 ||
       s->depth!=target.depth)return 0;
    size_t n=rock_u(site+0x9f0);
    _Alignas(32) double point[4]={s->x,s->y,s->z,s->z};
    // The same completion routine used when a player releases the hand tool.
    // -1 identifies terrain (a moving boulder would require a body ID).
    if(!rock.can_write(site))return 0;
    rock.drill(site,point,rock_down,s->depth,-1);
    if(rock_probe(site,target.x,target.z,s)!=ROCK_OPEN || rock_u(site+0x9f0)!=n+1)return 0;
    const RockBore *b=(const RockBore*)rock_u(site+0x9e8)+n;
    return b->id==s->id && fabs(b->pos[0]-s->x)<.001 && fabs(b->pos[2]-s->z)<.001 &&
           fabs(b->pos[1]-target.y)<.05 && fabsf(b->depth-target.depth)<.001f;
}
static int rock_plant(uintptr_t site,RockSpot *s){
    if(!s || s->state!=ROCK_OPEN || !s->id || !rock_permitted(site))return 0;
    RockSpot target=*s;
    if(rock_probe(site,target.x,target.z,s)!=ROCK_OPEN || target.id!=s->id)return 0;
    int before=s->count;
    _Alignas(32) double point[4]={s->x,s->y,s->z,s->z};
    int32_t index=rock.nearest(site,point);
    if(index<0 || (size_t)index>=rock_u(site+0x9f0))return 0;
    const RockBore *b=(const RockBore*)rock_u(site+0x9e8)+index;
    if(b->id!=target.id || b->charged || b->anchored)return 0;
    // The game assigns ownership, records the order, applies its own limits,
    // and remains solely responsible for firing the charges from the remote.
    if(!rock.can_write(site))return 0;
    rock.plant(site,(uint64_t)index);
    return rock_probe(site,target.x,target.z,s)==ROCK_ARMED &&
           s->id==target.id && s->count==before+1;
}
