// Single-driver control. Only tick() invokes this, using a complete physics sample.
// A held key cannot bridge a transition. The ram is driven to a requested distance,
// and an actual measured joint stroke must reach the target before we make a bore.
#pragma once
enum { STOPPED, READY, DRILLING, RETURNING, INSERT, ARMED, FULL, OFFLINE };
typedef struct {
    double x,y,z,up,travel,speed,drive,steer;
    int engine,press,cancel,limit,workReady;
} Sample;
typedef struct {
    int mode,count,limit,confirmed;
    double target,ground,progress,tip;
    const char *status;
} Panel;
typedef struct {
    RockSpot start;
    int mode,elapsed,settle;
    uint64_t selected;
    const char *notice;
    int hold;
} Cycle;
static double clamped(double x,double a,double b){return x<a?a:x>b?b:x;}
static int valid_sample(const Sample *s){
    return isfinite(s->x) && isfinite(s->y) && isfinite(s->z) &&
        fabs(s->x)<1e6 && fabs(s->z)<1e6 && fabs(s->y)<1e5 &&
        s->up>=-1.01 && s->up<=1.01 && s->travel>=-.15 && s->travel<3.5 &&
        s->speed>=0 && s->speed<150 && fabs(s->drive)<=1.05 &&
        fabs(s->steer)<=1.05 && s->limit>=3 && s->limit<=ROCK_MAX_CHARGES;
}
// Leave the loaded count visible even when transport mode has no work target.
static void lock_mast(Panel *p,const Sample *r){
    p->mode=r->travel>.025?RETURNING:STOPPED;
    p->target=0;p->progress=0;p->confirmed=0;p->status="Raise mast";
}
static void back_out(Cycle *c,const char *why){
    c->mode=RETURNING; c->notice=why; c->hold=why?90:0; c->selected=0;
}
static Panel advance(Cycle *c,uintptr_t site,const Sample *r){
    RockSpot now;
    int hit=rock_probe(site,r->x,r->z,&now);
    double travel=clamped(r->travel,0,3.3);
    double gap=hit==ROCK_INVALID ? 0 : (r->y-now.y)/clamped(r->up,.1,1);
    double depth=now.depth/clamped(r->up,.1,1);
    int limit=now.cap>0 && now.cap<r->limit ? now.cap:r->limit;
    Panel p={.count=now.count,.limit=limit,.ground=now.y,.tip=gap-travel};
    if(!r->workReady){
        // Discard both the original bore and a pending insertion. Require
        // fresh stationary ticks and a new user action after the mast is up.
        *c=(Cycle){0};
        lock_mast(&p,r);
        return p;
    }
    int moving=r->speed>.06 || fabs(r->drive)>.035 || fabs(r->steer)>.035;
    c->settle=moving?0:(c->settle<12?c->settle+1:12);
    const char *why=NULL;
    if(!r->engine)why="Start engine";
    else if(moving || c->settle<10)why="Stop tracks";
    else if(r->up<.9962)why="Level the rig";
    else if(hit==ROCK_INVALID)why="No ground hit";
    else if(hit==ROCK_WET)why="Wet ground";
    else if(hit==ROCK_BLOCKED)why="Obstruction or nearby hole";
    else if(gap<.12 || gap>1.15 || depth<.05 || gap+depth>3.10)why="Outside feed range";
    else if(hit==ROCK_FULL || now.count>=limit)why="Charge limit";
    if(c->hold>0)--c->hold;
    if(c->mode==DRILLING){
        const RockSpot *start=&c->start;
        double dx=r->x-start->x,dz=r->z-start->z;
        if(r->cancel || why || hit!=ROCK_READY || dx*dx+dz*dz>.06*.06 ||
           fabs(now.y-start->y)>.045 || start->depth!=now.depth || ++c->elapsed>1350)
            back_out(c,r->cancel?"Cancelled":why?why:"Check alignment");
        else if(travel>=gap+depth-.012){
            if(rock_drill(site,&c->start))back_out(c,NULL);
            else back_out(c,"Bore not confirmed");
        }else{
            p.mode=DRILLING; p.target=gap+depth;
            p.status=c->elapsed<30?"Setting jacks":travel<gap?"Lowering bit":"Drilling";
            if(c->elapsed<30)p.target=0;
            p.progress=clamped((travel-gap)/depth,0,1);
            return p;
        }
    }
    if(c->mode==RETURNING || travel>.025){
        c->mode=RETURNING;
        p.mode=RETURNING; p.status=c->notice?c->notice:"Raising bit";
        p.progress=hit==ROCK_OPEN || (!c->notice && c->start.state==ROCK_OPEN)?1:0;
        if(travel<=.025)c->mode=STOPPED;
        return p;
    }
    const uint64_t previous=c->selected;
    c->selected=0;
    if(hit==ROCK_ARMED){
        p.mode=ARMED; p.progress=1;
        p.status="ARMED  /  Move clear  /  4 Remote";
    }else if(why){
        p.mode=!r->engine ? OFFLINE : (hit==ROCK_FULL || now.count>=limit) ? FULL:STOPPED;
        p.status=why;
    }else if(hit==ROCK_OPEN){
        p.mode=INSERT; p.status="Hole ready  /  Plant dynamite"; p.progress=1;
        c->selected=now.id;
        // Display this hole for at least one previous tick, so the press which
        // finished a drill or arrived over a different hole cannot plant it.
        if(r->press && !r->cancel && previous==now.id && now.id){
            if(rock_plant(site,&now)){
                p.count=now.count; p.mode=ARMED; p.confirmed=1;
                p.status="ARMED  /  Move clear  /  4 Remote";
                c->selected=0; c->hold=0;
            }else{
                p.status="Charge not confirmed"; c->notice=p.status;c->hold=90;
            }
        }
    }else if(hit==ROCK_READY){
        p.mode=READY; p.status="Ready to drill";
        if(r->press && !r->cancel){
            *c=(Cycle){.start=now,.mode=DRILLING,.settle=12};
            p.mode=DRILLING; p.status="Setting jacks";
        }
    }else p.status="No target";
    if(c->hold && c->notice && p.mode==READY && !r->press)p.status=c->notice;
    if(c->hold && c->notice && p.mode==INSERT && previous==now.id && !r->press)p.status=c->notice;
    c->mode=p.mode;
    return p;
}
