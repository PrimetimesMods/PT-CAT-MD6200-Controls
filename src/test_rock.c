// In-memory unit tests. Reads the supported build's signatures from a byte
// array, then uses only test callbacks. Does not run any game instructions.
#include "modloader.h"
#include "rock.h"
#define EXPECT(x) do { if(!(x))return -__LINE__; ++passed; } while(0)
static uint8_t level[0x18000];
static RockBore slots[2][32];
static int online,wet,refuse,no_ground,obstruction,slot,writes,error,locked;
static int mock_interlock(uintptr_t site){return site==(uintptr_t)level && !locked;}
static float slope;
static double y;
static int session(int *p){*p=0;return online;}
static void put_i(int off,int32_t i){memcpy(level+off,&i,4);}
static void put_f(int off,float f){memcpy(level+off,&f,4);}
static void put_u(int off,uintptr_t u){memcpy(level+off,&u,8);}
static float height(uintptr_t site,float x,float z){
    (void)site;(void)x;(void)z;return 10.f;
}
static uint8_t ray(uintptr_t phys,const double *p,const float *dir,float len,double *out,float *normal){
    if(phys!=(uintptr_t)level+0x4a40 || dir[1]!=-1 || p[1]<y || p[1]-len>y)error=1;
    out[0]=p[0];out[1]=y;out[2]=p[2];normal[1]=slope;
    return (uint8_t)!no_ground;
}
static uint8_t object_ray(uintptr_t phys,const double *p,const float *dir,float len,double *out,float *normal,int32_t *body){
    *body=31;ray(phys,p,dir,len,out,normal);out[1]+=obstruction;
    return (uint8_t)(obstruction!=0);
}
static uint8_t water(uintptr_t site,const RockBore *b){
    if(site!=(uintptr_t)level || b->dir[1]!=-1 || b->pos[1]!=y)error=1;
    return (uint8_t)wet;
}
static int32_t nearest(uintptr_t site,const double *p){
    for(size_t i=0;i<rock_u(site+0x9f0);++i){
        double d2=0;
        for(int j=0;j<3;++j){double d=slots[slot][i].pos[j]-p[j];d2+=d*d;}
        if(d2<=.3*.3)return (int32_t)i;
    }
    return -1;
}
static void drill(uintptr_t site,const double *p,const float *d,float depth,int32_t body){
    ++writes;
    size_t n=rock_u(site+0x9f0);
    if(n>=32 || d[1]!=-1 || body!=-1 || depth!=1.5f){error=1;return;}
    if(refuse)return;
    // Force a reallocation on every insertion.
    memcpy(slots[1-slot],slots[slot],sizeof slots[slot]);slot=1-slot;
    RockBore *b=&slots[slot][n];
    *b=(RockBore){.id=0x100000000ull+n,.body=body,.depth=depth,.owner=-1};
    memcpy(b->pos,p,sizeof b->pos);memcpy(b->dir,d,sizeof b->dir);
    put_u(0x9e8,(uintptr_t)slots[slot]);put_u(0x9f0,n+1);
}
static void plant(uintptr_t site,uint64_t i){
    ++writes;
    if(i>=rock_u(site+0x9f0)){error=1;return;}
    if(refuse)return;
    slots[slot][i].charged=1;slots[slot][i].owner=0;slots[slot][i].fire_tick=-1;
}
__declspec(dllexport) int rock_test(uint8_t *image,size_t length){
    int passed=0;
    MLApi api={.version=5,.game=image,.game_id="8bc760ee0dcf",.engine=1,.Session=session};
    EXPECT(length>0xfb1d90);
    EXPECT(rock_init(&api));
    image[0xd32e1f]^=1;EXPECT(!rock_init(&api));image[0xd32e1f]^=1;
    image[0xd328a0]^=1;EXPECT(!rock_init(&api));image[0xd328a0]^=1;
    api.game_id="other";EXPECT(!rock_init(&api));
    api.game_id="8bc760ee0dcf";EXPECT(rock_init(&api));
    rock=(RockBindings){&api,height,ray,object_ray,water,nearest,drill,plant,mock_interlock};
    memset(level,0,sizeof level);memset(slots,0,sizeof slots);
    locked=online=wet=refuse=no_ground=obstruction=slot=writes=error=0;
    uintptr_t site=(uintptr_t)level;
    put_i(0x116f8,30);put_f(0x116e0,1.5f);put_f(0x3a24,.25f);
    put_i(0x3a14,2048);put_i(0x3a18,2048);put_i(0x2c28,1024);put_i(0x2c2c,1024);
    put_u(0x9f8,32);put_u(0x3a98,1);put_u(0x4a68,1);
    RockSpot s;
    slope=1;y=10.125;
    EXPECT(rock_probe(0,1,1,&s)==ROCK_INVALID);
    EXPECT(rock_probe(site,0,NAN,&s)==ROCK_INVALID);
    EXPECT(rock_probe(site,-1,2,&s)==ROCK_INVALID);
    EXPECT(rock_probe(site,257,2,&s)==ROCK_INVALID);
    no_ground=1;EXPECT(rock_probe(site,1,2,&s)==ROCK_INVALID);
    no_ground=0;slope=.35f;EXPECT(rock_probe(site,1,2,&s)==ROCK_BLOCKED);
    slope=1;obstruction=1;EXPECT(rock_probe(site,1,2,&s)==ROCK_BLOCKED);
    obstruction=-1;EXPECT(rock_probe(site,1,2,&s)==ROCK_READY);
    obstruction=0;wet=1;EXPECT(rock_probe(site,1,2,&s)==ROCK_WET);
    EXPECT(s.y==y && s.count==0 && s.depth==1.5f && s.cap==30);
    wet=0;EXPECT(rock_probe(site,1,2,&s)==ROCK_READY);
    online=1;EXPECT(!rock_drill(site,&s) && writes==0);
    online=0;y=10;EXPECT(!rock_drill(site,&s) && writes==0);
    locked=1;EXPECT(!rock_drill(site,&s) && writes==0 && !s.id);
    locked=0;refuse=1;EXPECT(!rock_drill(site,&s) && writes==1 && !s.id);
    refuse=0;EXPECT(rock_drill(site,&s) && s.state==ROCK_OPEN && s.id==0x100000000ull);
    EXPECT(!rock_drill(site,&s) && writes==2);
    slots[slot][0].id++;EXPECT(!rock_plant(site,&s) && writes==2);
    slots[slot][0].anchored=1;EXPECT(rock_probe(site,1,2,&s)==ROCK_BLOCKED);
    slots[slot][0].anchored=0;EXPECT(rock_probe(site,1.15,2,&s)==ROCK_BLOCKED);
    EXPECT(rock_probe(site,1.04,2,&s)==ROCK_OPEN);
    wet=1;EXPECT(!rock_plant(site,&s) && s.state==ROCK_WET && writes==2);
    wet=0;EXPECT(rock_probe(site,1,2,&s)==ROCK_OPEN);
    online=1;EXPECT(!rock_plant(site,&s) && writes==2);
    online=0;locked=1;EXPECT(!rock_plant(site,&s) && s.state==ROCK_OPEN && writes==2);
    locked=0;refuse=1;EXPECT(!rock_plant(site,&s) && s.state==ROCK_OPEN && writes==3);
    refuse=0;EXPECT(rock_plant(site,&s) && s.state==ROCK_ARMED && s.count==1);
    EXPECT(!rock_plant(site,&s) && writes==4);
    slots[slot][0].owner=1;EXPECT(rock_probe(site,1,2,&s)==ROCK_BLOCKED && s.count==0);
    slots[slot][0].owner=0;slots[slot][0].id--;
    slots[slot][0].fire_tick=120;EXPECT(rock_probe(site,1,2,&s)==ROCK_BLOCKED && s.count==1);
    slots[slot][0].fire_tick=-1;EXPECT(rock_probe(site,1,2,&s)==ROCK_ARMED && s.count==1);
    for(int n=1;n<30;++n){
        EXPECT(rock_probe(site,n+1,2,&s)==ROCK_READY && s.count==n);
        EXPECT(rock_drill(site,&s) && s.state==ROCK_OPEN && s.id==0x100000000ull+n);
        EXPECT(rock_plant(site,&s) && s.state==ROCK_ARMED && s.count==n+1);
        if(n>=2){
            put_i(0x116f8,n+1);EXPECT(rock_probe(site,31,2,&s)==ROCK_FULL && s.cap==n+1);
            put_i(0x116f8,30);
        }
    }
    EXPECT(rock_probe(site,31,2,&s)==ROCK_FULL && s.count==30 && s.cap==30);
    EXPECT(!rock_drill(site,&s) && writes==62);
    put_i(0x116f8,100);EXPECT(rock_probe(site,31,2,&s)==ROCK_FULL && s.count==30);
    for(int i=0;i<30;++i){
        EXPECT(rock_probe(site,i+1,2,&s)==ROCK_ARMED && s.count==30);
        EXPECT(s.id==0x100000000ull+i && slots[slot][i].fire_tick==-1);
    }
    put_u(0x9f0,0);EXPECT(rock_probe(site,30,2,&s)==ROCK_READY && s.count==0);
    EXPECT(!error);
    return passed;
}
