#pragma once
struct Command {
    unsigned char area, op;
    unsigned short pad;
    unsigned id, mode;
    int steps;
    float x,z,base;
};
static_assert(sizeof(Command)==28 && offsetof(Command,x)==16);
struct Request {
    uintptr_t site;
    int revision,area,edge;
    unsigned next;
    Row a,b;
    Candidate c;
    ULONGLONG time;
    bool remove=false;
};
Request pending{};
struct Selection {
    bool active=false, chosen[limit]{};
};
struct Batch {
    Request list[limit];
    unsigned count,done;
};
Batch batch{};
bool verified=false;
bool queueBatch(const Survey&,int,const Selection&);

std::atomic<bool> queued{false};
bool lockedOut=false;
Survey after{};
using Handler=unsigned char(*)(uintptr_t,const Command*);

bool enqueue(const Survey& v,int area,int edge){
    if(queued.load() || area<0 || area>=8) return false;
    const auto& g=v.groups[area];
    if(!g.road || edge<0 || unsigned(edge)>=g.length) return false;
    const auto& c=g.candidates[edge];
    if(c.error) return false;
    batch.count=0;
    pending={v.site,v.revision,area,edge,g.next,g.rows[c.pair.a],g.rows[c.pair.b],c,GetTickCount64()};
    queued.store(true);
    return true;
}

bool verifyRoad(const Group& old,const Group& now,const Request& q){
    if(!now.road || now.count!=old.count+1 || now.length!=old.length+1 ||
       now.next!=q.next+1 || memcmp(now.rows,old.rows,sizeof(Row)*old.count)) return false;
    const auto& added=now.rows[old.count];
    if(added.id!=q.next || added.x!=q.c.x || added.z!=q.c.z ||
       added.base!=q.c.placement.base) return false;
    bool left=false,right=false;
    for(unsigned i=0;i<now.length;i++){
        auto e=now.candidates[i].pair;
        unsigned a=now.rows[e.a].id,b=now.rows[e.b].id;
        if(b==q.next) std::swap(a,b);
        left|=a==q.next && b==q.a.id;
        right|=a==q.next && b==q.b.id;
    }
    return left && right;
}

bool queueRemoval(const Survey& v,int area,int index){
    if(queued.load() || area<0 || area>=8) return false;
    const auto& g=v.groups[area];
    if(!g.road || !g.length || index<0 || unsigned(index)>=g.count) return false;
    batch.count=0;
    pending={v.site,v.revision,area,index,g.next,g.rows[index],{},{},GetTickCount64(),true};
    queued=true;
    return true;
}

const char* removeStick(uintptr_t site, Handler send,const Request& q){
    const auto& old=working.groups[q.area];
    if(!old.road || !old.length || q.next!=old.next || unsigned(q.edge)>=old.count ||
       memcmp(&old.rows[q.edge],&q.a,sizeof(Row)))
        return "Removal cancelled: stick changed";
    lockedOut=true;
    Command cmd{static_cast<unsigned char>(q.area),1,0,q.a.id,0,0,0,0,0};
    send(site,&cmd);
    const auto& now=after.groups[q.area];
    const char* failed="Check road: removal unverified. Edits disabled";
    if(!capture(site,after,false) || !now.road || now.count+1!=old.count ||
       now.length+1!=old.length) return failed;
    for(unsigned i=0;i<now.count;i++){
        if(memcmp(&old.rows[i+(i>=unsigned(q.edge))],&now.rows[i],sizeof(Row))) return failed;
    }
    lockedOut=false;
    return "Stick removed. Remaining sticks verified";
}

const char* execute(uintptr_t site, Handler send){
    verified=false;
    const Request q=pending;
    if(lockedOut) return "Edits disabled after unexpected result";
    if(!send || site!=q.site || GetTickCount64()-q.time>60000 ||
       !capture(site,working,false) || working.revision!=q.revision)
        return "Edit cancelled: refresh preview";
    if(q.remove) return removeStick(site,send,q);
    const auto& g=working.groups[q.area];
    if(!g.road || unsigned(q.edge)>=g.length || g.next!=q.next ||
       !std::isfinite(working.spacing) || working.spacing<=0)
        return "Plant cancelled: road changed";
    const auto& c=g.candidates[q.edge];
    if(c.error || memcmp(&q.a,&g.rows[c.pair.a],sizeof(Row)) ||
       memcmp(&q.b,&g.rows[c.pair.b],sizeof(Row)) ||
       c.x!=q.c.x || c.z!=q.c.z || c.ground!=q.c.ground ||
       c.placement.base!=q.c.placement.base || c.placement.steps!=q.c.placement.steps ||
       c.placement.mark!=q.c.placement.mark)
        return "Plant cancelled: sticks or terrain changed";

    lockedOut=true;
    Command cmd{static_cast<unsigned char>(q.area),0,0,0,0,0,c.x,c.z,c.placement.base};
    send(site,&cmd);
    const auto& now=after.groups[q.area];
    if(!capture(site,after,false) || !verifyRoad(g,now,q))
        return "Check road: insertion unverified. Planting disabled";
    if(c.placement.steps){
        Command adjust{cmd.area,2,0,q.next,0,c.placement.steps,0,0,0};
        send(site,&adjust);
        if(!capture(site,after,false) || !verifyRoad(g,now,q))
            return "Stick planted. Check road and height";
    }
    auto& added=now.rows[g.count];
    if(added.steps!=c.placement.steps || std::abs(added.mark-c.placement.mark)>.0001f)
        return "Stick planted. Check height. Planting disabled";
    lockedOut=false;
    verified=true;
    return "Midpoint planted. Road and mark verified";
}

// Only publish the completed plan to the simulation thread.
const char* validateBatch(const Survey& v,int area,const Selection& pick,unsigned& n){
    n=0;
    if(area<0 || area>=8 || !pick.active) return "Choose a road";
    const auto& g=v.groups[area];
    if(!g.road || !(v.spacing>0) || !std::isfinite(v.spacing)) return "Road unavailable";
    for(unsigned i=0;i<g.length;i++) if(pick.chosen[i]) ++n;
    if(!n) return "Click road segments to select them.";
    if(n>limit-g.count || n>0xffffffffu-g.next) return "Too many sticks for this road";
    for(unsigned i=0;i<g.length;i++) if(pick.chosen[i]){
        const auto& c=g.candidates[i];
        if(c.error) return c.error;
        for(unsigned j=0;j<i;j++) if(pick.chosen[j]){
            auto& d=g.candidates[j];
            if(std::hypot(double(c.x)-d.x,double(c.z)-d.z)<v.spacing)
                return "Selected midpoints too close together";
        }
    }
    return nullptr;
}

bool queueBatch(const Survey& v,int area,const Selection& pick){
    unsigned n;
    if(queued.load() || validateBatch(v,area,pick,n)) return false;
    auto& g=v.groups[area];
    auto time=GetTickCount64();
    batch.count=batch.done=0;
    for(unsigned i=0;i<g.length;i++) if(pick.chosen[i]){
        const auto& c=g.candidates[i];
        batch.list[batch.count++]={v.site,v.revision,area,int(i),g.next,
            g.rows[c.pair.a],g.rows[c.pair.b],c,time};
    }
    pending=batch.list[0];
    queued=true;
    return true;
}

// Rebind by endpoint IDs, even if the engine reversed the road.
bool advanceBatch(){
    auto q=batch.list[batch.done];
    const auto& g=after.groups[q.area];
    if(!g.road || after.site!=q.site) return false;
    for(unsigned i=0;i<g.length;i++){
        auto e=g.candidates[i].pair;
        auto a=g.rows[e.a].id,b=g.rows[e.b].id;
        if(a==q.b.id && b==q.a.id) std::swap(q.a,q.b);
        if(a!=q.a.id || b!=q.b.id) continue;
        q.edge=int(i);
        q.revision=after.revision;
        q.next=g.next;
        pending=q;
        return true;
    }
    return false;
}
