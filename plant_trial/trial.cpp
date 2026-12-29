#define NOMINMAX
#include "survey_data.h"
#include <windows.h>
#include <atomic>
#include <cstring>
#include <numeric>
#include "modloader.h"

namespace {
const MLApi* api;
constexpr char mod[]="plant_trial";
using namespace grade;
struct Area {unsigned mode,next; const Row* rows; size_t count,capacity;};
struct Block {const unsigned* indices; size_t count,capacity;};
static_assert(sizeof(Row)==24 && sizeof(Area)==32 && sizeof(Block)==24);

// Only called from the simulation tick for build 8bc760ee0dcf.
template<class T> T field(uintptr_t site, size_t offset) {
    T value;
    std::memcpy(&value,reinterpret_cast<const void*>(site+offset),sizeof(T));
    return value;
}

// Read the terrain cell without calling engine code or changing any cache flags.
bool height(uintptr_t site, float x, float z, float& result) {
    const auto width=field<int>(site,0x3a14);
    const auto pitch=field<float>(site,0x3a24);
    const auto tiles=field<int>(site,0x3a1c);
    const auto cell=grade::locate(x,z,pitch,field<int>(site,0x3a34),
        field<int>(site,0x3a38),width,field<int>(site,0x3a18));
    if(!cell || tiles<(width+31)/32 || tiles>4096) return false;
    const auto base=field<const float*>(site,0x3a98);
    const auto blocks=field<const Block*>(site,0x3bb0);
    if(!base || !blocks) return false;
    result=base[size_t(cell->z)*width+cell->x];
    if(!std::isfinite(result)) return false;
    const auto block=blocks[(cell->z/32)*tiles+cell->x/32];
    if(block.count>128 || block.count>block.capacity) return false;
    const auto layers=field<const grade::Layer*>(site,0x3be8);
    if(block.count && (!block.indices || !layers)) return false;
    const auto local=(cell->z%32)*32+cell->x%32;
    for(size_t n=0;n<block.count;n++) {
        const auto id=block.indices[n];
        if(id>=1048576 || !grade::includeLayer(result,layers[size_t(id)*1024+local])) return false;
    }
    return std::abs(result)<100000;
}


// The tick and frame callbacks may run on different threads. No engine
// pointers from a tick are dereferenced by the UI.
SRWLOCK guard=SRWLOCK_INIT;
Survey published{}, working{};
std::atomic<unsigned> ticks{0};
std::atomic<bool> fault{false};

bool capture(uintptr_t site, Survey& w, bool report) {
    w.site=site;
    w.revision=field<int>(site,0x1a50);
    w.spacing=field<float>(site,0x1a98);
    w.step=field<float>(site,0x1a7c);
    if(!(w.spacing>0 && w.spacing<=10 && w.step>0 && w.step<=1)) return false;
    for(unsigned gi=0;gi<8;++gi) {
        const auto a=field<Area>(site,0x1650+gi*0x20);
        auto& g=w.groups[gi];
        g.count=g.length=0;
        if(!a.count) continue;
        if((a.mode&255)>1 || a.count>limit || a.count>a.capacity || !a.rows) return false;
        g.count=unsigned(a.count);
        g.road=(a.mode&255)==1;
        g.next=a.next;
        std::memcpy(g.rows,a.rows,a.count*sizeof(Row));
        for(unsigned j=0;j<g.count;++j) {
            const auto& r=g.rows[j];
            if(!validRow(r,w.step) || r.id>=g.next) return false;
            for(unsigned k=0;k<j;++k) if(r.id==g.rows[k].id) return false;
        }
    }
    if(report) api->Log(mod,"survey start rev=%d spacing=%.9g step=%.9g",w.revision,w.spacing,w.step);
    for(unsigned gi=0;gi<8;++gi) {
        auto& g=w.groups[gi];
        if(g.count<2) continue;
        const auto offset=0x1750+gi*0x60;
        auto faces=field<Block>(site,offset);
        auto ring=field<Block>(site,offset+48);
        auto road=field<Block>(site,offset+72);
        Edge edges[limit]{};
        if(report) api->Log(mod,"area=%u mode=%s sticks=%u next=%u faces=%zu ring=%zu chain=%zu",gi,
                     g.road?"road":"pad",g.count,g.next,faces.count,ring.count,road.count);
        if(g.road) {
            if(road.count>road.capacity || road.count!=g.count ||
               !roadEdges(g.count,road.indices,unsigned(road.count),edges)) continue;
            g.length=g.count-1;
        } else {
            if(!faces.count || faces.count>2*g.count || faces.count>faces.capacity ||
               !ring.count || ring.count>g.count || ring.count>ring.capacity ||
               !faces.indices || !ring.indices) continue;
            Triangle triangles[2*limit];
            Side sides[limit];
            std::memcpy(triangles,faces.indices,faces.count*sizeof(Triangle));
            std::memcpy(sides,ring.indices,ring.count*sizeof(Side));
            if(!padEdges(g.count,triangles,unsigned(faces.count),sides,unsigned(ring.count),edges)) {
                if(report) api->Log(mod,"area=%u rejected boundary. First triangle %u,%u,%u first side %u,%u",
                    gi, triangles[0].vertex[0],triangles[0].vertex[1],triangles[0].vertex[2],
                    sides[0].face,sides[0].side);
                continue;
            }
            g.length=unsigned(ring.count);
        }
        if(report) for(unsigned j=0;j<g.count;++j) {
            const auto& r=g.rows[j];
            float ground=0;
            if(height(site,r.x,r.z,ground))
                api->Log(mod,"row %u %u %.9g %.9g %.9g %.9g %d ground %.9g",gi,r.id,r.x,r.z,r.mark,r.base,r.steps,ground);
        }
        for(unsigned j=0;j<g.length;++j) {
            const auto& a=g.rows[edges[j].a];
            const auto& b=g.rows[edges[j].b];
            auto& c=g.candidates[j];
            c={edges[j],std::midpoint(a.x,b.x),std::midpoint(a.z,b.z),0,{},nullptr};
            c.error=height(site,c.x,c.z,c.ground)?check(w,g,c):"Terrain unavailable";
            if(report) api->Log(mod,"edge %u %u %u %.9g %.9g %.9g %.9g %d %.9g %s",
                gi,a.id,b.id,c.x,c.z,c.ground,c.placement.base,c.placement.steps,c.placement.mark,
                c.error?c.error:"ok");
        }
    }
    if(report) api->Log(mod,"survey end rev=%d",w.revision);
    return w.revision==field<int>(site,0x1a50);
}


struct Plant {unsigned char area,op; unsigned short pad; unsigned id,mode; int steps; float x,z,base;};
static_assert(sizeof(Plant)==28 && offsetof(Plant,x)==16);
bool prepare(const Survey& w,Plant& cmd){
    const Group& g=w.groups[0];
    if(!g.road || g.count!=2 || g.length!=1 || g.next!=23 ||
       w.step!=0.02f || w.spacing!=0.5f) return false;
    auto& a=g.rows[0]; auto& b=g.rows[1];
    if(a.id!=20 || b.id!=21 || a.x!=100.531357f || a.z!=154.807831f ||
       b.x!=97.3950653f || b.z!=153.363663f || a.mark!=8.26f || b.mark!=8.28f) return false;
    auto& c=g.candidates[0];
    if(c.error || c.placement.steps!=0 || c.placement.base!=8.28f ||
       !(std::abs(c.ground-8.28659248f)<0.001f)) return false;
    cmd={0,0,0,0,0,0,c.x,c.z,c.placement.base};
    return true;
}
bool used=false;
using Handler=unsigned char(*)(uintptr_t,const Plant*);
const char* attempt(uintptr_t site, Handler fn){
    Plant cmd{};
    if(used || !capture(site,working,false) || !prepare(working,cmd)) return "Trial blocked: check test road";
    used=true;
    fn(site,&cmd);
    if(!capture(site,published,false)) return "Trial unverified: stop";
    auto& g=published.groups[0];
    if(g.count!=3 || g.length!=2 || g.next!=24 || !g.road ||
       memcmp(g.rows,working.groups[0].rows,2*sizeof(Row)) ||
       g.rows[2].id!=23 || g.rows[2].x!=cmd.x || g.rows[2].z!=cmd.z ||
       g.rows[2].mark!=cmd.base || g.rows[2].base!=cmd.base) return "Trial result unexpected: stop";
    for(unsigned i=0;i<2;++i){
        auto e=g.candidates[i].pair;
        if(e.a!=2 && e.b!=2) return "Trial road order unexpected: stop";
    }
    return "Trial verified: 20 - 23 - 21";
}
#ifndef TRIAL_TEST
void tick(uintptr_t site){
    int p=-1;
    if(!site || used || !api->KeyPressed(mod,"plant") || api->Session(&p)) return;
    auto base=reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    const char* result="Trial blocked: build mismatch";
    __try {
        if(base && !memcmp(reinterpret_cast<void*>(base+0xc2687c),"\xe8\x4f\xe7\x59\x00",5))
            result=attempt(site,reinterpret_cast<Handler>(base+0x11c4fd0));
    } __except(EXCEPTION_EXECUTE_HANDLER){ used=true; result="Trial fault: stop without saving"; }
    api->Log(mod,"%s",result);
    api->Toast(result);
}
}
BOOL WINAPI DllMain(HINSTANCE,DWORD reason,LPVOID){
    if(reason==DLL_PROCESS_ATTACH){
        api=MLBind();
        if(api && api->version>=5 && api->engine && api->game_id &&
           !strcmp(api->game_id,"8bc760ee0dcf") && api->Subscribe(mod,ML_TICK,reinterpret_cast<void*>(&tick)))
            api->Log(mod,"Single player trial ready");
    }
    return TRUE;
}
#else
}
#include <cassert>
#include <cstdio>
static unsigned calls;
static Row rows[3]={{100.531357f,154.807831f,8.26f,8.26f,0,20},{97.3950653f,153.363663f,8.28f,8.28f,0,21}};
static unsigned chain[]={1,0,0};
unsigned char mock(uintptr_t s,const Plant* c){
    ++calls;
    assert(!c->area && !c->op && c->base==8.28f && c->x==98.9632111f && c->z==154.085754f);
    rows[2]={c->x,c->z,c->base,c->base,0,23};
    chain[1]=2;
    *reinterpret_cast<Area*>(s+0x1650)={1,24,rows,3,3};
    *reinterpret_cast<Block*>(s+0x1750+72)={chain,3,3};
    return 1;
}
int main(){
    alignas(16) static unsigned char data[0x4000]{};
    auto s=reinterpret_cast<uintptr_t>(data);
    static float ground=8.28659248f;
    static Block tile{};
    auto put=[&](int offset,auto v){memcpy(data+offset,&v,sizeof(v));};
    put(0x1650,Area{1,23,rows,2,3}); put(0x1750+72,Block{chain,2,3});
    put(0x1a7c,0.02f); put(0x1a98,0.5f);
    put(0x3a14,1); put(0x3a18,1); put(0x3a1c,1); put(0x3a24,1.f);
    put(0x3a34,98); put(0x3a38,154); put(0x3a98,&ground); put(0x3bb0,&tile);
    ground+=1; attempt(s,mock); assert(!calls); ground=8.28659248f;
    rows[0].id=19; attempt(s,mock); assert(!calls); rows[0].id=20;
    auto msg=attempt(s,mock); puts(msg); assert(strstr(msg,"verified: 20"));
    attempt(s,mock); assert(calls==1);
}
#endif
