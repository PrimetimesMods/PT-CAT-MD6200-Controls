// PrimetimesMods | CAT MD6200 | Dirt Town 0.2.0, Mod Loader API v5.
// Only ML_TICK has a game site. Luau exchanges value copies under a short lock.
#include "modloader.h"
#include <string.h>
#include <math.h>
#include "rock.h"
#include "cycle.h"
#define MOD "pt_md6200_controls"
static const MLApi *ml;
static SRWLOCK lock=SRWLOCK_INIT;
static volatile LONG ready;
typedef struct {
    uintptr_t site,driver;
    Sample sample;
    Panel panel;
    double validatedX,validatedZ;
    int age,newSample,live,rejected;
} Link;
static Link linkData;
static Cycle cycle;
static int reject_sample(void){
    // A bad/old interface must invalidate any already queued input. Keep the
    // rejection through the next game tick so an immediate retry cannot fire.
    AcquireSRWLockExclusive(&lock);
    if(linkData.driver){
        linkData.live=0;linkData.newSample=0;linkData.rejected=1;
    }
    ReleaseSRWLockExclusive(&lock);
    return 0;
}
static int can_write(uintptr_t site){
    AcquireSRWLockShared(&lock);
    int allowed=linkData.site==site && linkData.driver && !linkData.rejected &&
        linkData.sample.workReady && !linkData.sample.cancel && linkData.sample.engine;
    ReleaseSRWLockShared(&lock);
    return allowed;
}
static int report(void *L){
    if(!ready)return 0;
    const MLLuau *a=ml->luau;
    // Lua treats even numeric zero as true. The work interlock must be a
    // real boolean from the v0.2 rig, never an omitted argument or a number.
    if(a->gettop(L)!=13 || a->type(L,13)!=1)return reject_sample();
    Sample r={.x=a->checknumber(L,1),.y=a->checknumber(L,2),.z=a->checknumber(L,3),
        .up=a->checknumber(L,4),.travel=a->checknumber(L,5),.speed=a->checknumber(L,6),
        .drive=a->checknumber(L,7),.steer=a->checknumber(L,8),
        .engine=a->toboolean(L,9),.press=a->toboolean(L,10),.cancel=a->toboolean(L,11),
        .limit=a->checkinteger(L,12),.workReady=a->toboolean(L,13)};
    if(!valid_sample(&r))return reject_sample();
    AcquireSRWLockExclusive(&lock);
    if(linkData.driver && !linkData.rejected){
        if(linkData.newSample){
            const Sample *prev=&linkData.sample;
            // A brief fold request wins even if the next sample already says
            // upright. Never carry a pending press to a different location.
            r.workReady=r.workReady && prev->workReady;
            if(fabs(r.x-prev->x)<.06 && fabs(r.z-prev->z)<.06)r.press|=prev->press;
            r.cancel|=prev->cancel;
        }
        if(!r.workReady)r.press=0;
        linkData.sample=r;linkData.newSample=1;
    }
    ReleaseSRWLockExclusive(&lock);
    return 0;
}
static int panel(void *L){
    if(!ready)return 0;
    const MLLuau *a=ml->luau;
    if(a->gettop(L)!=2)return 0;
    double x=a->checknumber(L,1),z=a->checknumber(L,2);
    AcquireSRWLockShared(&lock);
    Link copy=linkData;
    ReleaseSRWLockShared(&lock);
    // Another MD6200 parked elsewhere must never inherit these instruments.
    if(!copy.live || copy.rejected || copy.age>3 ||
       !(fabs(copy.validatedX-x)<.55 && fabs(copy.validatedZ-z)<.55))return 0;
    // sample() and read() run back to back. Suppress a previous feed command
    // immediately, even before the game tick processes the mast transition.
    if(copy.newSample && !copy.sample.workReady)lock_mast(&copy.panel,&copy.sample);
    const Panel *p=&copy.panel;
    a->pushinteger(L,p->mode); a->pushnumber(L,p->target); a->pushnumber(L,p->ground);
    a->pushnumber(L,p->progress); a->pushinteger(L,p->count); a->pushinteger(L,p->limit);
    a->pushstring(L,p->status);
    return 7;
}
static int isRig(uintptr_t driver){
    char name[128]={0};
    if(!driver || ml->MachineName(driver,name,128)<=0 || name[127])return 0;
    return !!strstr(name,"cat_md6200");
}
static void update(uintptr_t site){
    int player=0;
    uintptr_t driver=site && !ml->Session(&player)?ml->Controlled(site):0;
    if(!isRig(driver))driver=0;
    AcquireSRWLockExclusive(&lock);
    if(linkData.site!=site || linkData.driver!=driver){
        linkData=(Link){.site=site,.driver=driver}; cycle=(Cycle){0};
    }
    Link snapshot=linkData;
    linkData.newSample=0;linkData.rejected=0;
    if(linkData.age<100)++linkData.age;
    if(linkData.age>3)linkData.live=0;
    ReleaseSRWLockExclusive(&lock);
    if(!driver || !snapshot.newSample || snapshot.rejected){
        if(snapshot.rejected || snapshot.age>=3)cycle=(Cycle){0};
        return;
    }
    double at[3];
    Sample *r=&snapshot.sample;
    if(!ml->PlayerPos(site,at) || !(fabs(at[0]-r->x)<6.0 && fabs(at[2]-r->z)<6.0 && fabs(at[1]-r->y)<5.0)){
        cycle=(Cycle){0};
        AcquireSRWLockExclusive(&lock);
        linkData.live=0;
        ReleaseSRWLockExclusive(&lock);
        return;
    }
    Panel out=advance(&cycle,site,r);
    if(!snapshot.live)ml->Log(MOD,"Drill seat linked. Game charge limit %d.",out.limit);
    if(out.confirmed)
        ml->Log(MOD,"Game confirmed charge %d of %d.",out.count,out.limit);
    AcquireSRWLockExclusive(&lock);
    linkData.validatedX=r->x;linkData.validatedZ=r->z;
    linkData.panel=out;linkData.live=1;linkData.age=0;
    ReleaseSRWLockExclusive(&lock);
}
static void tick(uintptr_t site){
    if(!ready)return;
    __try {update(site);}
    __except(EXCEPTION_EXECUTE_HANDLER){
        InterlockedExchange(&ready,0);
        ml->Log(MOD,"Site callback failed. Drill disabled for this session.");
    }
}
static int setup(const MLApi *api){
    if(!api || api->version<5 || !api->Log)return 0;
    ml=api;
    if(!api->luau || !api->LuauFunction || !api->Subscribe || !api->Controlled ||
       !api->MachineName || !api->PlayerPos || !api->luau->checkinteger || !api->luau->pushinteger ||
       !api->luau->checknumber || !api->luau->pushnumber || !api->luau->pushstring ||
       !api->luau->gettop || !api->luau->type || !api->luau->toboolean){
        api->Log(MOD,"Extended Luau required for drill controls.");return 0;
    }
    if(!rock_init(api) || !api->Subscribe(MOD,ML_TICK,(void*)tick) ||
       !api->LuauFunction(MOD,"md6200","sample",report) ||
       !api->LuauFunction(MOD,"md6200","read",panel)){
        api->Log(MOD,"Unavailable game routines or subscription. No drilling.");return 0;
    }
    rock.can_write=can_write;
    InterlockedExchange(&ready,1);
    api->Log(MOD,"Drill controls ready for %s. Single player, native remote.",api->game_id);
    return 1;
}
#ifndef TEST_MD
BOOL WINAPI DllMain(HINSTANCE h,DWORD why,LPVOID unused){
    (void)h;(void)unused;
    if(why==DLL_PROCESS_ATTACH){
        __try{setup(MLBind());}
        __except(EXCEPTION_EXECUTE_HANDLER){InterlockedExchange(&ready,0);}
    }
    return TRUE;
}
#endif
