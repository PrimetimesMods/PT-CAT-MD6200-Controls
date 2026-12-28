// Through the same event and Lua function pointers registered by the packaged
// plugin. This is a mocked player and world, with no interaction with a real site.
#define TEST_MD
#include "md6200.c"
#include "test_rock.c"

typedef struct {
    int argc,pushed;
    double args[13],values[6];
    const char *status;
} Stack;
static int issue,deny_registration,link_logs,armed_logs,numeric_mast;
static int (*send_sample)(void*),(*read_panel)(void*);
static void (*on_tick)(uintptr_t);
static uintptr_t seat,site_handle;
static double player_pos[3];
static int have_pos;
static Sample input;
static Panel display;
static void mock_log(const char *id,const char *fmt,...){
    if(strcmp(id,MOD))issue=1;
    if(strstr(fmt,"seat linked"))++link_logs;
    if(strstr(fmt,"confirmed charge"))++armed_logs;
}
static int subscribe(const char *id,int event,void *fn){
    if(strcmp(id,MOD) || event!=ML_TICK || !fn)return 0;
    on_tick=(void(*)(uintptr_t))fn;
    return !deny_registration;
}
static int add_callback(const char *id,const char *lib,const char *name,int(*fn)(void*)){
    if(strcmp(id,MOD) || strcmp(lib,"md6200") || !fn)return 0;
    if(!strcmp(name,"sample"))send_sample=fn;
    else if(!strcmp(name,"read"))read_panel=fn;
    else return 0;
    return 1;
}
static uintptr_t controlled(uintptr_t p){return p==site_handle?seat:0;}
static int location(uintptr_t p,double xyz[3]){
    if(p!=site_handle || !have_pos)return 0;
    memcpy(xyz,player_pos,sizeof player_pos);
    return 1;
}
static int machine_name(uintptr_t machine,char *out,int n){
    static const char model[]="cat_md6200_2";
    static const char other[]="grader";
    if(!machine || n<(int)sizeof model)return 0;
    if(machine==2){memcpy(out,other,sizeof other);return sizeof other-1;}
    memcpy(out,model,sizeof model);return sizeof model-1;
}
static int argc_of(void *p){return ((Stack*)p)->argc;}
static int stack_type(void *p,int index){
    if(index<1 || index>argc_of(p))return 0;
    return (index>=9 && index<=11) || (index==13 && !numeric_mast)?1:3;
}
static double checked(void *p,int index){
    Stack *s=(Stack*)p;
    if(index<1 || index>s->argc || index>13){issue=1;return 0;}
    return s->args[index-1];
}
static int checked_int(void *p,int index){return (int)checked(p,index);}
static void push_num(void *p,double v){
    Stack *s=(Stack*)p;
    if(s->pushed>=6 || !isfinite(v)){issue=1;return;}
    s->values[s->pushed++]=v;
}
static void push_int(void *p,int v){push_num(p,(double)v);}
static void push_text(void *p,const char *v){
    Stack *s=(Stack*)p;
    if(s->pushed!=6 || !v || !v[0])issue=1;
    s->status=v;++s->pushed;
}
static void get_sample(int n){
    Stack s={.argc=n,.args={input.x,input.y,input.z,input.up,input.travel,input.speed,
        input.drive,input.steer,input.engine,input.press,input.cancel,input.limit,input.workReady}};
    if(send_sample(&s)!=0 || s.pushed!=0)issue=1;
}
static int fold_queries;
static int32_t request_fold_during_query(uintptr_t site,const double *p){
    if(--fold_queries==0){input.workReady=0;get_sample(13);}
    return nearest(site,p);
}
static int get_panel(double x,double z){
    Stack s={.argc=2,.args={x,z}};
    int n=read_panel(&s);
    if(!n)return -1;
    if(n!=7 || s.pushed!=7 || !s.status){issue=1;return -1;}
    display=(Panel){.mode=(int)s.values[0],.target=s.values[1],.ground=s.values[2],
        .progress=s.values[3],.count=(int)s.values[4],.limit=(int)s.values[5],.status=s.status};
    if(display.progress<0 || display.progress>1 || display.target<0 || display.target>3.1 ||
       display.mode<STOPPED || display.mode>OFFLINE)issue=1;
    return display.mode;
}
static int poll(void){return get_panel(input.x,input.z);}
static void move_to(double x){
    input.x=x;
    player_pos[0]=x-3.70;player_pos[1]=11.35;player_pos[2]=input.z;
}
// press represents the game's machine.pressed edge. Holding a button does not
// generate a fresh press. Input is sampled once or more between game ticks.
static int frame(int press){
    input.press=press;
    get_sample(13);
    input.press=0;
    on_tick(site_handle);
    return poll();
}
static int idle(int count){
    int mode=-1;
    while(count-->0)mode=frame(0);
    return mode;
}
static int status_has(const char *word){return display.status && strstr(display.status,word)!=NULL;}
static int finish_feed(void){
    if(frame(1)!=DRILLING || display.target!=0)return 0;
    if(idle(29)!=DRILLING || display.target!=0)return 0;
    if(frame(0)!=DRILLING || !(fabs(display.target-2.15)<.001))return 0;
    if(!status_has("Lowering"))return 0;
    input.travel=.4;
    if(frame(0)!=DRILLING || display.progress!=0)return 0;
    input.travel=1.40;
    if(frame(0)!=DRILLING || fabs(display.progress-.5)>.001 || !status_has("Drilling"))return 0;
    input.travel=2.12;
    if(frame(0)!=DRILLING || display.progress>.99)return 0;
    input.travel=2.15;
    if(frame(1)!=RETURNING || display.target!=0)return 0;
    input.travel=.6;
    if(frame(1)!=RETURNING || display.target!=0)return 0;
    input.travel=0;
    return frame(1)==RETURNING;
}
static void reset_site(void){
    memset(level,0,sizeof level);memset(slots,0,sizeof slots);
    put_i(0x116f8,30);put_f(0x116e0,1.5f);put_f(0x3a24,.25f);
    put_i(0x3a14,2048);put_i(0x3a18,2048);put_i(0x2c28,1024);put_i(0x2c2c,1024);
    put_u(0x9f8,32);put_u(0x3a98,1);put_u(0x4a68,1);
    no_ground=online=wet=refuse=obstruction=slot=writes=error=0;
    slope=1;y=10;
    input=(Sample){.y=10.65,.z=12,.up=1,.engine=1,.limit=30,.workReady=1};
    seat=1;have_pos=1;site_handle=(uintptr_t)level;move_to(20);
    on_tick(0);on_tick(site_handle);
}

__declspec(dllexport) int controls_test(uint8_t *image,size_t length){
    int passed=0;
    issue=deny_registration=link_logs=armed_logs=numeric_mast=0;
    static const MLLuau lua={.gettop=argc_of,.type=stack_type,.checknumber=checked,.checkinteger=checked_int,
        .toboolean=checked_int,.pushnumber=push_num,.pushinteger=push_int,.pushstring=push_text};
    MLApi api={.version=5,.game=image,.game_id="8bc760ee0dcf",.engine=1,.Session=session,
        .Log=mock_log,.Controlled=controlled,.PlayerPos=location,.MachineName=machine_name,
        .Subscribe=subscribe,.LuauFunction=add_callback};
    EXPECT(length>0xfb1d90);
    EXPECT(!setup(&api) && !ready); // extensions disabled
    api.luau=&lua;
    deny_registration=1;EXPECT(!setup(&api) && !ready);
    deny_registration=0;EXPECT(setup(&api) && ready && send_sample && read_panel && on_tick);
    rock=(RockBindings){&api,height,ray,object_ray,water,nearest,drill,plant,can_write};
    reset_site();
    EXPECT(poll()==-1);
    get_sample(11);on_tick(site_handle);EXPECT(poll()==-1);
    get_sample(12);on_tick(site_handle);EXPECT(poll()==-1);
    numeric_mast=1;EXPECT(frame(1)==-1 && !writes);numeric_mast=0;
    input.up=NAN;EXPECT(frame(1)==-1);
    input.up=1;input.limit=31;EXPECT(frame(1)==-1);
    input.limit=2;EXPECT(frame(1)==-1);
    input.limit=30;input.travel=-1;EXPECT(frame(1)==-1);
    input.travel=0;input.engine=0;EXPECT(idle(12)==OFFLINE && status_has("Start engine"));
    EXPECT(frame(1)==OFFLINE && !writes);
    input.engine=1;input.drive=.6;EXPECT(frame(1)==STOPPED && status_has("Stop tracks"));
    input.drive=0;input.steer=-.1;EXPECT(frame(1)==STOPPED);
    input.steer=0;input.speed=.3;EXPECT(frame(1)==STOPPED);
    input.speed=0;EXPECT(idle(9)==STOPPED && frame(0)==READY);
    EXPECT(display.limit==30 && display.count==0 && display.ground==10);
    EXPECT(get_panel(input.x+3,input.z)==-1);
    EXPECT(get_panel(input.x,input.z-3)==-1);
    // A newly queued sample must not move the previous display before the
    // physical driver and position have been checked on the next tick.
    input.x+=2;get_sample(13);
    EXPECT(poll()==-1 && get_panel(input.x-2,input.z)==READY);
    input.x-=2;EXPECT(frame(0)==READY);
    input.up=.96;EXPECT(frame(1)==STOPPED && status_has("Level"));
    input.up=1;input.y=12;EXPECT(frame(1)==STOPPED && status_has("range"));
    input.y=10.1;EXPECT(frame(1)==STOPPED);
    input.y=10.65;no_ground=1;EXPECT(frame(1)==STOPPED && status_has("No ground"));
    no_ground=0;wet=1;EXPECT(frame(1)==STOPPED && status_has("Wet"));
    wet=0;obstruction=1;EXPECT(frame(1)==STOPPED && status_has("Obstruction"));
    obstruction=0;EXPECT(frame(0)==READY && !writes);

    // Distinct input callbacks before a tick must preserve a single edge.
    input.press=1;get_sample(13);input.press=0;get_sample(13);
    on_tick(site_handle);EXPECT(poll()==DRILLING && status_has("jacks"));
    EXPECT(idle(35)==DRILLING && !writes);
    input.travel=1.1;input.cancel=1;EXPECT(frame(1)==RETURNING && status_has("Cancel"));
    input.cancel=0;input.travel=0;EXPECT(frame(0)==RETURNING && frame(0)==READY && !writes);
    EXPECT(frame(1)==DRILLING);input.drive=.2;
    EXPECT(frame(0)==RETURNING && !writes);input.drive=0;
    EXPECT(idle(11)==READY);
    EXPECT(frame(1)==DRILLING);move_to(20.09);
    EXPECT(frame(0)==RETURNING && !writes);
    move_to(20);EXPECT(frame(1)==DRILLING);input.engine=0;
    EXPECT(frame(0)==RETURNING && frame(0)==OFFLINE && !writes);input.engine=1;
    EXPECT(frame(1)==DRILLING);wet=1;
    EXPECT(frame(0)==RETURNING && !writes);wet=0;
    EXPECT(frame(1)==DRILLING);y+=.06;
    EXPECT(frame(0)==RETURNING && !writes);y=10;
    EXPECT(frame(1)==DRILLING);no_ground=1;
    EXPECT(frame(0)==RETURNING && !writes);no_ground=0;
    EXPECT(frame(1)==DRILLING);obstruction=1;
    EXPECT(frame(0)==RETURNING && !writes);obstruction=0;
    input.cancel=1;EXPECT(frame(1)==READY && !writes);input.cancel=0;
    EXPECT(frame(1)==DRILLING && idle(1351)==RETURNING && !writes);
    EXPECT(frame(0)==READY);

    // No stale target can be used after another player, machine, scene or
    // missing updates. A player position query failure must revoke the display.
    EXPECT(frame(1)==DRILLING);seat=0;EXPECT(frame(0)==-1);
    seat=2;EXPECT(frame(1)==-1);seat=3;EXPECT(frame(0)==-1 && idle(11)==READY);
    online=1;EXPECT(frame(1)==-1 && !writes);online=0;
    EXPECT(frame(1)==-1 && idle(11)==READY);
    EXPECT(frame(1)==DRILLING);for(int i=0;i<5;++i)on_tick(site_handle);
    EXPECT(poll()==-1 && idle(11)==READY && !writes);
    have_pos=0;EXPECT(frame(1)==-1 && !writes);
    have_pos=1;EXPECT(idle(11)==READY);
    player_pos[0]=240;EXPECT(frame(1)==-1 && !writes);
    move_to(20);EXPECT(idle(11)==READY);
    on_tick(0);EXPECT(poll()==-1);
    EXPECT(ready && !issue && !error);

    // Transport, transitions and simultaneous fold and cycle requests all win
    // over drill and insert. They must revoke the previous target immediately.
    reset_site();
    input.workReady=0;
    EXPECT(idle(20)==STOPPED && status_has("Raise mast") && display.target==0);
    EXPECT(frame(1)==STOPPED && !writes && display.progress==0);
    input.workReady=1;
    EXPECT(frame(1)==STOPPED && idle(12)==READY && !writes);
    input.press=1;get_sample(13);
    input.press=0;input.workReady=0;get_sample(13);
    EXPECT(poll()==STOPPED && status_has("Raise mast") && display.target==0);
    input.workReady=1;get_sample(13);
    on_tick(site_handle);
    EXPECT(poll()==STOPPED && status_has("Raise mast") && idle(12)==READY && !writes);
    input.press=1;get_sample(13);get_sample(12);input.press=0;
    EXPECT(poll()==-1 && frame(0)==-1 && idle(12)==READY && !writes);
    EXPECT(frame(1)==DRILLING && idle(32)==DRILLING && display.target>2);
    input.travel=2.15;input.workReady=0;input.press=1;get_sample(13);
    EXPECT(poll()==RETURNING && status_has("Raise mast") && display.target==0 && display.progress==0);
    EXPECT(frame(1)==RETURNING && !writes && !cycle.start.id && !cycle.selected);
    input.travel=0;
    EXPECT(frame(1)==STOPPED && status_has("Raise mast") && !writes);
    input.workReady=1;
    EXPECT(idle(12)==READY && !writes);
    // A request received between snapshot and native edit must also stop it.
    EXPECT(frame(1)==DRILLING && idle(32)==DRILLING);
    input.travel=2.15;rock.nearest=request_fold_during_query;fold_queries=2;
    EXPECT(frame(0)==RETURNING && !writes && status_has("Raise mast") && !input.workReady);
    rock.nearest=nearest;input.travel=0;
    EXPECT(frame(0)==STOPPED && !writes);
    input.workReady=1;
    EXPECT(idle(12)==READY && finish_feed() && frame(0)==INSERT && writes==1);
    input.workReady=0;
    EXPECT(frame(1)==STOPPED && !cycle.selected && status_has("Raise mast") && writes==1);
    input.workReady=1;
    EXPECT(idle(9)==STOPPED && frame(1)==INSERT && writes==1);
    rock.nearest=request_fold_during_query;fold_queries=2;
    EXPECT(frame(1)==STOPPED && !input.workReady && status_has("Raise mast") && writes==1);
    rock.nearest=nearest;
    EXPECT(frame(0)==STOPPED && !cycle.selected);
    input.workReady=1;
    EXPECT(idle(12)==INSERT && writes==1 && frame(1)==ARMED && writes==2);
    input.workReady=0;
    EXPECT(frame(1)==STOPPED && status_has("Raise mast") && display.count==1 && writes==2);
    input.workReady=1;EXPECT(idle(12)==ARMED && writes==2);
    // Entering an existing armed bore from a different open bore cannot
    // produce another confirmation or send a native placement request.
    move_to(24);EXPECT(frame(0)==READY && finish_feed() && frame(0)==INSERT);
    int logged=armed_logs;
    move_to(20);EXPECT(frame(1)==ARMED && writes==3 && armed_logs==logged);
    EXPECT(ready && !issue && !error);

    // No native acknowledgement means no false insert/armed indication.
    reset_site();EXPECT(idle(12)==READY);
    refuse=1;EXPECT(finish_feed() && status_has("not confirmed"));
    EXPECT(frame(0)==READY && writes==1);
    refuse=0;EXPECT(finish_feed());
    EXPECT(frame(1)==INSERT && display.count==0 && writes==2);
    EXPECT(idle(80)==INSERT && writes==2);
    refuse=1;EXPECT(frame(1)==INSERT && status_has("not confirmed") && writes==3);
    refuse=0;EXPECT(frame(0)==INSERT && frame(1)==ARMED && display.count==1 && writes==4);
    EXPECT(ready && !issue && !error);

    // Two consecutive unfilled bores. Entering a new bore on the press tick
    // cannot load it from the previous selection, even after leaving the cab.
    reset_site();EXPECT(idle(12)==READY && finish_feed() && frame(0)==INSERT);
    move_to(24);EXPECT(frame(0)==READY && finish_feed() && frame(0)==INSERT);
    move_to(20);EXPECT(frame(1)==INSERT && writes==2);
    input.cancel=1;EXPECT(frame(1)==INSERT && writes==2);input.cancel=0;
    wet=1;EXPECT(frame(1)==STOPPED && writes==2);wet=0;
    EXPECT(frame(1)==INSERT && writes==2);
    input.engine=0;EXPECT(frame(1)==OFFLINE && writes==2);input.engine=1;
    EXPECT(frame(1)==INSERT && writes==2);
    seat=0;on_tick(site_handle);seat=1;on_tick(site_handle);
    EXPECT(idle(9)==STOPPED && frame(1)==INSERT && writes==2);
    EXPECT(frame(1)==ARMED && slots[slot][0].charged && !slots[slot][1].charged);
    EXPECT(frame(1)==ARMED && writes==3);
    move_to(24);EXPECT(frame(1)==INSERT && writes==3);
    EXPECT(frame(0)==INSERT && frame(1)==ARMED && display.count==2);
    EXPECT(ready && !issue && !error);

    // Exercise the whole input-to-instrument path for a full batch of charges.
    reset_site();armed_logs=0;
    for(int i=0;i<30;++i){
        move_to(20+i*2.0);
        EXPECT(idle(12)==READY && display.count==i);
        EXPECT(finish_feed() && display.progress==1);
        EXPECT(frame(1)==INSERT && display.count==i && writes==2*i+1);
        EXPECT(idle(15)==INSERT && writes==2*i+1);
        EXPECT(frame(1)==ARMED && status_has("ARMED") && display.count==i+1);
        EXPECT(frame(1)==ARMED && writes==2*i+2);
        EXPECT(slots[slot][i].charged && slots[slot][i].owner==0);
        EXPECT(armed_logs==i+1);
        if(i>=2){
            move_to(21+i*2.0);input.limit=i+1;
            EXPECT(frame(1)==FULL && display.limit==i+1 && display.count==i+1 && writes==2*i+2);
            input.limit=30;
        }
        if(i==2){
            move_to(25);input.limit=3;
            EXPECT(frame(1)==FULL && display.limit==3 && display.count==3 && writes==6);
            input.limit=30;put_i(0x116f8,3);
            EXPECT(frame(1)==FULL && display.limit==3 && writes==6);
            put_i(0x116f8,30);EXPECT(frame(0)==READY && display.limit==30);
        }
    }
    move_to(84);EXPECT(frame(1)==FULL && display.count==30 && display.limit==30 && writes==60);
    input.workReady=0;EXPECT(frame(1)==STOPPED && status_has("Raise mast") && display.count==30);
    input.workReady=1;EXPECT(idle(12)==FULL && writes==60);
    seat=0;on_tick(site_handle);
    put_u(0x9f0,0); // World removed fired charges while the player was on foot.
    seat=1;on_tick(site_handle);
    EXPECT(idle(12)==READY && display.count==0 && writes==60);
    EXPECT(ready && !issue && !error && link_logs>0);
    return passed;
}
