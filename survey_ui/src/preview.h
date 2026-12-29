#pragma once
// Included in the survey translation unit. All drawing stays in ML_FRAME.
int mapView(const Group& g,int& index,int& stick,Selection* picks=nullptr) {
    using namespace paper;
    float x0=g.rows[0].x,x1=x0,z0=g.rows[0].z,z1=z0;
    for(unsigned i=1;i<g.count;++i){
        auto& r=g.rows[i];
        x0=ImMin(x0,r.x); x1=ImMax(x1,r.x);
        z0=ImMin(z0,r.z); z1=ImMax(z1,r.z);
    }
    const float k=S(), width=ImGui::GetContentRegionAvail().x, height=184*k;
    const auto p=ImGui::GetCursorScreenPos();
    ImGui::InvisibleButton("##map",ImVec2(width,height));
    auto dl=ImGui::GetWindowDrawList();
    const ImVec2 end(p.x+width,p.y+height);
    dl->AddRectFilled(p,end,Col(kPaperTop,.70f));
    Frame(dl,p,end,Px(1),kRule);
    const float zoom=ImMin((width-48*k)/ImMax(.01f,x1-x0),(height-42*k)/ImMax(.01f,z1-z0));
    auto xy=[&](float x,float z){
        return ImVec2(p.x+width/2+(x-(x1+x0)/2)*zoom,p.y+height/2+(z-(z1+z0)/2)*zoom);
    };
    auto vertex=[&](unsigned i){return xy(g.rows[i].x,g.rows[i].z);};
    float best=18*k;
    int hovered=-1;
    for(unsigned i=0;i<g.length;++i) {
        auto pair=g.candidates[i].pair;
        auto a=vertex(pair.a), b=vertex(pair.b);
        dl->AddLine(a,b,kMuted,Px(2));
        if(ImGui::IsItemHovered()) {
            auto m=ImGui::GetMousePos();
            auto q=ImLineClosestPoint(a,b,m);
            float d=std::hypot(q.x-m.x,q.y-m.y);
            if(d<best) { hovered=int(i); best=d; }
        }
    }
    int hit=-1;
    float radius=9*k;
    if(ImGui::IsItemHovered()){
        auto m=ImGui::GetMousePos();
        for(unsigned i=0;i<g.count;++i){
            auto v=vertex(i);
            float d=std::hypot(m.x-v.x,m.y-v.y);
            if(d<radius){radius=d; hit=int(i);}
        }
    }
    if(picks && hit>=0 && hovered>=0) hit=-1;
    if(hit>=0){
        ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        if(ImGui::IsItemClicked()) stick=hit;
    } else if(hovered>=0) {
        auto e=g.candidates[hovered].pair;
        dl->AddLine(vertex(e.a),vertex(e.b),kInk,Px(3));
        if(ImGui::IsItemClicked()){
            index=hovered; stick=-1;
            if(picks && !g.candidates[index].error)
                picks->chosen[index]=!picks->chosen[index];
        }
    }
    const auto& c=g.candidates[index];
    if(picks){
        for(unsigned i=0;i<g.length;++i) if(picks->chosen[i]){
            const auto& d=g.candidates[i];
            dl->AddLine(vertex(d.pair.a),vertex(d.pair.b),kRed,Px(4));
            auto center=xy(d.x,d.z);
            dl->AddCircleFilled(center,Px(6),kPaperTop);
            dl->AddCircle(center,Px(6),kRed,0,Px(2));
        }
    }
    if(!picks && stick<0) dl->AddLine(vertex(c.pair.a),vertex(c.pair.b),kRed,Px(4));
    for(unsigned i=0;i<g.count;++i)
        dl->AddCircleFilled(vertex(i),Px(3.5f),kInk);
    if(hit>=0) dl->AddCircle(vertex(hit),Px(8),kInk,0,Px(1));
    if(stick>=0){
        auto v=vertex(stick);
        dl->AddCircleFilled(v,Px(7),kPaperTop);
        dl->AddCircle(v,Px(7),kRed,0,Px(2));
        dl->AddCircleFilled(v,Px(4),kRed);
    }
    if(picks || stick>=0) return hit;
    auto mid=xy(c.x,c.z);
    dl->AddCircleFilled(mid,Px(7),kPaperTop);
    dl->AddCircle(mid,Px(7),kRed,0,Px(2));
    dl->AddCircleFilled(mid,Px(2),kRed);
    Font f(fMonoBold,kSmall);
    ImRect used(0,0,0,0);
    for(unsigned i:{c.pair.a,c.pair.b}) {
        auto a=vertex(i);
        char id[16];
        std::snprintf(id,sizeof id,"%u",g.rows[i].id);
        auto sz=ImGui::CalcTextSize(id);
        // Try nearby clear spaces. The detail row always lists both IDs.
        const float side=a.y<mid.y?-1.f:1.f;
        for(auto dir:{ImVec2(0,side),ImVec2(0,-side),ImVec2(-1,0),ImVec2(1,0),
                      ImVec2(-1,side),ImVec2(1,side),ImVec2(-1,-side),ImVec2(1,-side)}){
            ImVec2 center(a.x+dir.x*(sz.x*.5f+11*k),a.y+dir.y*(sz.y*.5f+11*k));
            ImVec2 pos(center.x-sz.x*.5f,center.y-sz.y*.5f);
            ImRect box(pos,ImVec2(pos.x+sz.x,pos.y+sz.y));
            box.Expand(2*k);
            if(!ImRect(p,end).Contains(box) || used.Overlaps(box)) continue;
            auto overlapsPoint=[&](ImVec2 v,float margin){
                return v.x>=box.Min.x-margin && v.x<=box.Max.x+margin &&
                       v.y>=box.Min.y-margin && v.y<=box.Max.y+margin;
            };
            bool busy=overlapsPoint(mid,8*k);
            for(unsigned j=0;j<g.count && !busy;++j) busy=overlapsPoint(vertex(j),8*k);
            float labelRadius=.5f*std::hypot(sz.x,sz.y)+4*k;
            for(unsigned j=0;j<g.length && !busy;++j){
                auto e=g.candidates[j].pair;
                auto q=ImLineClosestPoint(vertex(e.a),vertex(e.b),center);
                busy=std::hypot(q.x-center.x,q.y-center.y)<labelRadius;
            }
            if(busy) continue;
            dl->AddText(pos,kRed,id);
            used=box;
            break;
        }
    }
    return hit;
}

// The SDK exposes frames and ticks but has no pause-menu flag. Keep the
// shortcut out of normal play and out of the empty background site.
bool pauseButton() {
    using namespace paper;
    const float k=S();
    ImGui::SetNextWindowPos(ImVec2(32*k,38*k),ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(160*k,46*k),ImGuiCond_Always);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(8*k,8*k));
    bool pressed=false;
    if(ImGui::Begin("##surveyshortcut",nullptr,ImGuiWindowFlags_NoDecoration|
                    ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings|
                    ImGuiWindowFlags_NoFocusOnAppearing|ImGuiWindowFlags_NoDocking)) {
        ImVec2 a=ImGui::GetWindowPos();
        Paper(ImGui::GetWindowDrawList(),a,ImVec2(a.x+160*k,a.y+46*k));
        pressed=Button("Subdivide",ImVec2(144*k,0),true,15);
    }
    ImGui::End();
    ImGui::PopStyleVar();
    return pressed;
}

void frame(uintptr_t site) {
    using namespace paper;
    static Survey view{};
    static int area=0, edge=0, stick=-1;
    static unsigned confirmId=0;
    static Selection picks{};
    static bool open=false, viaPause=false;
    static unsigned lastTick=0, idle=0;
    static ULONGLONG changedAt=GetTickCount64();
    int player=-1;
    if(!site || fault || api->Session(&player)) {
        if(open) api->FreeMouse(mod,0);
        open=viaPause=false;
        return;
    }
    const unsigned tick=ticks.load();
    if(tick==lastTick) {
        if(++idle==60) api->Log(mod,"frames continuing while ticks are idle");
    } else {idle=0; lastTick=tick; changedAt=GetTickCount64();}
    const bool paused=idle>=3 && GetTickCount64()-changedAt>=300;
    if(open && viaPause && !paused) {
        api->FreeMouse(mod,0);
        open=viaPause=false;
    }
    bool toggle=api->KeyPressed(mod,"preview")!=0;
    if(!open && !paused && !toggle) return;
    MLImGui ui{};
    if(!api->ImGui(&ui) || !ui.context) {
        api->FreeMouse(mod,0);
        open=viaPause=false;
        return;
    }
    const auto previous=view.site;
    const int rev=view.revision;
    if(TryAcquireSRWLockShared(&guard)) {
        view=published;
        ReleaseSRWLockShared(&guard);
    }
    bool available=false;
    if(view.site==site) for(const auto& group:view.groups) available|=(group.length!=0);
    if(!available) {
        if(open) api->FreeMouse(mod,0);
        open=viaPause=false;
        if(toggle) api->Toast("No verified grading edges on this site.");
        return;
    }
    Begin(ui);
    const bool clicked=paused && !open && !toggle && pauseButton();
    if(toggle || clicked) {
        open=!open;
        viaPause=open && paused;
        api->FreeMouse(mod,open);
        api->Log(mod,"preview %s tick=%u source=%s",open?"open":"closed",tick,clicked?"pause":"key");
        if(open) ImGui::SetNextWindowFocus();
    }
    if(!open) return;
    if(toggle || clicked || previous!=site || rev!=view.revision) {
        stick=-1;
        confirmId=0;
        picks={};
        double pos[3]{};
        api->PlayerPos(site,pos);
        nearest(view,pos[0],pos[2],area,edge);
    }
    const float k=S();
    ImGui::SetNextWindowSize(ImVec2(422*k,596*k),ImGuiCond_Always);
    ImGui::SetNextWindowPos(ImVec2(32*k,80*k),ImGuiCond_FirstUseEver);
    if(ImGui::Begin("##gradesurvey",nullptr,ImGuiWindowFlags_NoTitleBar|ImGuiWindowFlags_NoResize|
                     ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoDocking)) {
        Sheet();
        if(Title("SUBDIVIDE","Close preview")) open=false;
        Font font(fLabel,kLabel);
        if(view.site!=site || !view.groups[area].length) {
            ImGui::TextWrapped("No verified road segments or pad boundaries at this site.");
        } else {
            auto button=[](const char* label){return Button(label,ImVec2(0,0),false);};
            if(button("Group")) {
                for(int i=1;i<=8;++i) if(view.groups[(area+i)%8].length) {
                    area=(area+i)%8; edge=0; stick=-1; confirmId=0; picks={}; break;
                }
            }
            ImGui::SameLine();
            const auto& g=view.groups[area];
            if(edge>=int(g.length)) edge=0;
            if(button("Prev")) { if(stick>=0) stick=(stick+int(g.count)-1)%int(g.count); else edge=(edge+int(g.length)-1)%int(g.length); }
            ImGui::SameLine();
            if(button("Next")) { if(stick>=0) stick=(stick+1)%int(g.count); else edge=(edge+1)%int(g.length); }
            ImGui::SameLine();
            ImGui::Text("%s  /  %d",g.road?"Road":"Pad",area+1);
            if(stick>=int(g.count)) stick=-1;
            int hover=mapView(g,edge,stick,picks.active?&picks:nullptr);
            if(g.road && !queued.load()){
                if(Button("Multi-select",ImVec2(0,0),picks.active)){
                    bool on=!picks.active;
                    picks={}; picks.active=on; stick=-1; confirmId=0;
                }
                if(picks.active){
                    ImGui::SameLine();
                    if(button("All valid")) for(unsigned i=0;i<g.length;i++)
                        picks.chosen[i]=!g.candidates[i].error;
                    ImGui::SameLine();
                    if(button("Clear")) picks=Selection{true};
                }
            }
            auto hint=[&](const char* fallback){
                if(hover<0){Dim(fallback); return;}
                const auto& row=g.rows[hover];
                ImGui::Text("Stick %u    Mark %.2f m",row.id,row.mark);
            };
            if(picks.active){
                unsigned n=0;
                auto error=validateBatch(view,area,picks,n);
                ImGui::Text("%u selected   /   %u segments",n,g.length);
                Rule();
                const auto& focus=g.candidates[edge];
                ImGui::Text("Sticks %u - %u",g.rows[focus.pair.a].id,g.rows[focus.pair.b].id);
                if(focus.error) Dim(focus.error);
                else ImGui::Text("Mark %.2f m     Ground %.3f m",focus.placement.mark,focus.ground);
                if(queued.load()) Dim("Queued. Resume within 60 seconds.");
                else if(error) Dim(error);
                else {
                    char label[48];
                    std::snprintf(label,sizeof label,"Plant %u midpoint%s",n,n==1?"":"s");
                    if(Button(label,ImVec2(0,0),true) && queueBatch(view,area,picks)) picks={};
                    Dim("Stops on error. Earlier placements remain.");
                }
            } else if(stick>=0){
                const auto& r=g.rows[stick];
                ImGui::Text("Stick %u     X %.2f   Z %.2f",r.id,r.x,r.z);
                Rule();
                Font mono(fMono,kMono);
                ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(kRed),"Mark       %.2f m",r.mark);
                ImGui::Text("Base       %.2f m    %+d steps",r.base,r.steps);
                if(g.hasGround[stick]){
                    double cm=(double(r.mark)-g.ground[stick])*100;
                    ImGui::Text("Ground     %.3f m",g.ground[stick]);
                    if(std::abs(cm)<.05) ImGui::TextUnformatted("On grade");
                    else ImGui::Text("%-10s %.1f cm",cm>0?"Fill":"Cut",std::abs(cm));
                } else ImGui::TextUnformatted("Ground unavailable");
                if(confirmId!=r.id) confirmId=0;
                if(queued.load()){
                    ImGui::TextUnformatted("Edit queued. Resume within 60 seconds.");
                } else if(confirmId && g.road){
                    if(button("Confirm")){ queueRemoval(view,area,stick); confirmId=0; }
                    ImGui::SameLine();
                    if(button("Cancel")) confirmId=0;
                    ImGui::Text("Remove stick #%u? No undo.",r.id);
                } else {
                    if(button("Back to edge")) stick=-1;
                    if(g.road){
                        ImGui::SameLine();
                        if(button("Remove stick")) confirmId=r.id;
                    }
                    hint("Click a stick for heights or a line to subdivide.");
                }
            } else {
            confirmId=0;
            auto& c=g.candidates[edge];
            const auto& a=g.rows[c.pair.a];
            const auto& b=g.rows[c.pair.b];
            ImGui::Text("Sticks %u - %u     %.2f m     %d / %u",a.id,b.id,
                        std::hypot(a.x-b.x,a.z-b.z),edge+1,g.length);
            Rule();
            Font mono(fMono,kMono);
            ImGui::Text("Midpoint   X %.2f   Z %.2f",c.x,c.z);
            if(c.error) ImGui::TextColored(ImGui::ColorConvertU32ToFloat4(kRed),"%s",c.error);
            else {
                ImGui::Text("Ground     %.3f m    Base  %.2f m",c.ground,c.placement.base);
                ImGui::Text("Mark       %.2f m    %+d steps",c.placement.mark,c.placement.steps);
                double cm=(double(c.placement.mark)-(double(a.mark)+b.mark)*.5)*100;
                if(std::abs(cm)<.05) ImGui::TextUnformatted("Rounding   0.0 cm");
                else ImGui::Text("Rounding   %+.1f cm",cm);
                if(g.road){
                    if(queued.load()) ImGui::TextUnformatted("Edit queued");
                    else if(Button("Plant midpoint",ImVec2(0,0),true)) enqueue(view,area,edge);
                    ImGui::SameLine();
                }
                if(Button("Log preview",ImVec2(0,0),false)) {
                    api->Log(mod,"selected rev=%d area=%d mode=%s pair=%u,%u ground=%.9g",
                        view.revision,area,g.road?"road":"pad",a.id,b.id,c.ground);
                    api->Toast("Preview logged.");
                }
            }
            hint(!g.road ? "Pad boundary preview only." :
                paused ? "Resume within 60 s. Height change experimental." :
                "Click a stick for heights. Click a line to subdivide.");
            }
        }
    }
    ImGui::End();
    if(!open) api->FreeMouse(mod,0);
}



