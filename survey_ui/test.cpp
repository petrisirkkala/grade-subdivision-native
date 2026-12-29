#define SURVEY_TEST
#include "src/survey.cpp"
#include <cassert>

#include <cstdio>
static unsigned calls;
static Row rows[3]={{100.531357f,154.807831f,8.26f,8.26f,0,20},{97.3950653f,153.363663f,8.28f,8.28f,0,21}};
static unsigned chain[]={1,0,0};
static Row road[5];
static unsigned order[5];
static bool multiTest;
unsigned char mock(uintptr_t s,const Command* c){
    ++calls;
    if(multiTest){
        auto& a=*reinterpret_cast<Area*>(s+0x1650);
        auto& b=*reinterpret_cast<Block*>(s+0x1750+72);
        assert(a.count==3 || a.count==4);
        assert(c->op==0 && c->area==0 && c->x==(a.count==3?1.f:3.f));
        road[a.count++]={c->x,c->z,c->base,c->base,0,a.next++};
        unsigned first[]={2,1,3,0},second[]={2,4,1,3,0};
        b.count=a.count;
        memcpy(order,a.count==4?first:second,sizeof(unsigned)*a.count);
        ++*reinterpret_cast<int*>(s+0x1a50);
        return 1;
    }
    if(c->op==1){
        assert(c->area==0 && c->id==23);
        chain[1]=0;
        *reinterpret_cast<Area*>(s+0x1650)={1,24,rows,2,3};
        *reinterpret_cast<Block*>(s+0x1750+72)={chain,2,3};
        return 1;
    }
    if(c->op==2){
        assert(c->id==23 && c->steps==1);
        rows[2].mark=8.28f; rows[2].steps=1; return 1;
    }
    assert(!c->area && !c->op && std::abs(c->base-8.26f)<.00001f && c->x==98.9632111f && c->z==154.085754f);
    rows[2]={c->x,c->z,c->base,c->base,0,23};
    chain[1]=2;
    *reinterpret_cast<Area*>(s+0x1650)={1,24,rows,3,3};
    *reinterpret_cast<Block*>(s+0x1750+72)={chain,3,3};
    return 1;
}
namespace { Handler handler(){return mock;} }
static bool multiplayer;
void logMock(const char*,const char*,...){}
int main(){
    static MLApi fake{};
    fake.Log=logMock;
    fake.Toast=[](const char* msg){puts(msg);};
    fake.Session=[](int*){return int(multiplayer);};
    api=&fake;
    alignas(16) static unsigned char data[0x4000]{};
    auto s=reinterpret_cast<uintptr_t>(data);
    static float ground=8.25641251f;
    static Block tile{};
    auto put=[&](int offset,auto v){memcpy(data+offset,&v,sizeof(v));};
    put(0x1650,Area{1,23,rows,2,3}); put(0x1750+72,Block{chain,2,3});
    put(0x1a7c,0.02f); put(0x1a98,0.5f);
    put(0x3a14,1); put(0x3a18,1); put(0x3a1c,1); put(0x3a24,1.f);
    put(0x3a34,98); put(0x3a38,154); put(0x3a98,&ground); put(0x3bb0,&tile);

    survey(s);
    assert(published.groups[0].length==1);
    auto queue=[](){assert(enqueue(published,0,0)); assert(!enqueue(published,0,0));};
    queue(); multiplayer=true; survey(s); multiplayer=false; assert(!calls && !queued);
    queue(); pending.time-=61000; survey(s); assert(!calls && !queued);
    queue(); ground+=1; survey(s); assert(!calls); ground=8.25641251f;
    survey(s); assert(capture(s,published,false));
    queue(); rows[0].id=19; survey(s); assert(!calls); rows[0].id=20;
    assert(capture(s,published,false));
    queue(); survey(s); survey(s);
    assert(calls==2 && !lockedOut && !queued && published.groups[0].count==3);
    puts("PASS: queue, duplicate, session, timeout, terrain, endpoints, plant and adjust");
    auto& group=published.groups[0];
    assert(group.hasGround[2] && group.ground[2]==ground);
    assert(!group.hasGround[0]);
    ImGui::CreateContext();
    auto& io=ImGui::GetIO();
    io.DisplaySize=ImVec2(900,600); io.IniFilename=nullptr;
    unsigned char* pixels; int width,height;
    io.Fonts->GetTexDataAsRGBA32(&pixels,&width,&height);
    int edge=0,stick=-1;
    group.rows[0].x=0; group.rows[1].x=100; group.rows[2].x=50;
    for(int i=0;i<3;i++) group.rows[i].z=0;
    Selection pick{true}; Selection* mode=nullptr;
    auto frameTest=[&](float x,bool down){
        io.AddMousePosEvent(x,112); io.AddMouseButtonEvent(0,down);
        ImGui::NewFrame();
        ImGui::SetNextWindowPos({0,0}); ImGui::SetNextWindowSize({416,300});
        ImGui::Begin("Test",nullptr,ImGuiWindowFlags_NoTitleBar);
        ImGui::SetCursorScreenPos({8,20});
        int hover=mapView(group,edge,stick,mode);
        if(down) assert(hover==(x==208?2:x==32?0:-1));
        ImGui::End(); ImGui::Render();
    };
    frameTest(208,false); frameTest(208,false); frameTest(208,true); assert(stick==2);
    frameTest(208,false); frameTest(32,false); frameTest(32,true); assert(stick==0);
    frameTest(32,false); frameTest(120,false); frameTest(120,true); assert(stick==-1 && edge==1);
    assert(!queued && calls==2);
    frameTest(120,false);
    mode=&pick;
    group.candidates[0].error=group.candidates[1].error=nullptr;
    frameTest(120,true); frameTest(120,false);
    frameTest(296,false); frameTest(296,true); frameTest(296,false);
    assert(pick.chosen[0] && pick.chosen[1]);
    frameTest(120,false); frameTest(120,true); frameTest(120,false);
    assert(pick.chosen[0] && !pick.chosen[1]);
    ImGui::DestroyContext();
    puts("PASS: ImGui stick, endpoint, edge, no plant; ground present/missing");

    assert(capture(s,published,false));
    group.road=false; assert(!queueRemoval(published,0,2)); group.road=true;
    auto removeTest=[](){assert(queueRemoval(published,0,2)); assert(!queueRemoval(published,0,2));};
    removeTest(); multiplayer=true; survey(s); multiplayer=false;
    removeTest(); pending.revision++; survey(s);
    removeTest(); pending.a.id=21; survey(s);
    assert(calls==2 && !queued);
    removeTest(); survey(s); survey(s);
    assert(!lockedOut && calls==3 && group.count==2 && group.length==1);
    assert(group.rows[0].id==20 && group.rows[1].id==21);
    puts("PASS: Road removal, Pad blocked, changed selection, revision, duplicate, session");

    multiTest=true;
    static float flat[5]={8,8,8,8,8};
    auto resetRoad=[&](){
        for(unsigned i=0;i<3;i++){road[i]={float(2*i),0,8,8,0,10+i};order[i]=i;}
        put(0x1650,Area{1,13,road,3,5}); put(0x1750+72,Block{order,3,5});
        put(0x3a14,5); put(0x3a34,0); put(0x3a38,0); put(0x3a98,flat);
        assert(capture(s,published,false));
        pick.chosen[0]=pick.chosen[1]=true;
    };
    resetRoad();
    group.candidates[1].x=1.1f;
    assert(!queueBatch(published,0,pick));
    resetRoad();
    assert(queueBatch(published,0,pick) && !queueBatch(published,0,pick));
    survey(s); assert(queued && batch.done==1);
    survey(s); assert(!queued && batch.done==2 && calls==5 && group.count==5);
    resetRoad(); assert(queueBatch(published,0,pick));
    survey(s); assert(queued);
    put(0x1a50,999); survey(s);
    assert(!queued && batch.done==1 && group.count==4 && calls==6);
    puts("PASS: multi clicks, deselect, spacing conflict, adjacent segments, reversed road, stale batch stop");
}
