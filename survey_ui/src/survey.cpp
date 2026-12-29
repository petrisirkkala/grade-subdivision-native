#define NOMINMAX
#include "survey_data.h"
#include "paper.h"
#include <atomic>
#include <cstring>
#include <numeric>
#include "modloader.h"

namespace {
const MLApi* api;
constexpr char mod[]="grade_survey";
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
        for(unsigned j=0;j<g.count;++j) {
            const auto& r=g.rows[j];
            float& ground=g.ground[j];
            g.hasGround[j]=height(site,r.x,r.z,ground);
            if(report && g.hasGround[j])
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

#include "plant.h"
#ifdef SURVEY_TEST
Handler handler();
#else
Handler handler(){
    auto base=reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    if(!base || memcmp(reinterpret_cast<void*>(base+0xc2687c),"\xe8\x4f\xe7\x59\x00",5)) return nullptr;
    return reinterpret_cast<Handler>(base+0x11c4fd0);
}
#endif
void survey(uintptr_t site) {
    static uintptr_t previous=0;
    static int revision=-1;
    static unsigned samples=0;
    int player=-1;
    if(fault || !site || api->Session(&player)) { queued=false; return; }
    __try {
        unsigned tick=++ticks;
        if(queued.load()){
            const char* result=execute(site,handler());
            if(pending.remove) api->Log(mod,"remove area=%d id=%u: %s",pending.area,pending.a.id,result);
            else api->Log(mod,"plant area=%d pair=%u,%u next=%u steps=%d: %s",pending.area,pending.a.id,pending.b.id,pending.next,pending.c.placement.steps,result);
            bool more=false;
            if(batch.count){
                if(verified && ++batch.done<batch.count) more=advanceBatch();
                if(!more){
                    char text[160];
                    std::snprintf(text,sizeof text,"Verified %u/%u. %s",batch.done,batch.count,
                        !verified?result:batch.done==batch.count?"Batch complete":"Road changed. Stopped");
                    api->Log(mod,"%s",text);
                    api->Toast(text);
                }
            } else api->Toast(result);
            if(!more) queued=false;
            previous=0;
        }
        int rev=field<int>(site,0x1a50);
        bool changed=previous!=site || revision!=rev;
        if(!changed && tick%60) return;
        if(changed) { previous=site; revision=rev; samples=0; }
        bool report=samples<2;
        if(!capture(site,working,report)) {
            working.site=0;
            if(report) api->Log(mod,"survey skipped: inconsistent snapshot");
        }
        ++samples;
        if(TryAcquireSRWLockExclusive(&guard)) {
            published=working;
            ReleaseSRWLockExclusive(&guard);
        }
    } __except(EXCEPTION_EXECUTE_HANDLER) {
        fault=true;
        api->Log(mod,"survey stopped: incompatible layout");
    }
}
#include "preview.h"
}
BOOL WINAPI DllMain(HINSTANCE,DWORD reason,LPVOID) {
    if(reason==DLL_PROCESS_ATTACH) {
        api=MLBind();
        if(api && api->version>=5 && api->engine && api->game_id &&
           !std::strcmp(api->game_id,"8bc760ee0dcf") &&
           api->Subscribe(mod,ML_TICK,reinterpret_cast<void*>(&survey)) &&
           api->Subscribe(mod,ML_FRAME,reinterpret_cast<void*>(&frame)))
            api->Log(mod,"0.6.0 Road multi-select ready");
    }
    return TRUE;
}
