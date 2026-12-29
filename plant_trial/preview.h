#pragma once
// Included in the survey translation unit. All drawing stays in ML_FRAME.
void mapView(const Group& g,int& index) {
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
    if(hovered>=0) {
        auto e=g.candidates[hovered].pair;
        dl->AddLine(vertex(e.a),vertex(e.b),kInk,Px(3));
        if(ImGui::IsItemClicked()) index=hovered;
    }
    const auto& c=g.candidates[index];
    dl->AddLine(vertex(c.pair.a),vertex(c.pair.b),kRed,Px(4));
    for(unsigned i=0;i<g.count;++i)
        dl->AddCircleFilled(vertex(i),Px(3.5f),kInk);
    auto mid=xy(c.x,c.z);
    dl->AddCircleFilled(mid,Px(7),kPaperTop);
    dl->AddCircle(mid,Px(7),kRed,0,Px(2));
    dl->AddCircleFilled(mid,Px(2),kRed);
    Font f(fMonoBold,kSmall);
    for(unsigned i:{c.pair.a,c.pair.b}) {
        auto a=vertex(i);
        char id[16];
        std::snprintf(id,sizeof id,"%u",g.rows[i].id);
        auto sz=ImGui::CalcTextSize(id);
        float px=ImClamp(a.x-sz.x/2,p.x+2*k,end.x-sz.x-2*k);
        float py=a.y+(a.y<mid.y?-sz.y-5*k:5*k);
        dl->AddRectFilled(ImVec2(px-k,py),ImVec2(px+sz.x+k,py+sz.y),kPaperTop);
        dl->AddText(ImVec2(px,py),kRed,id);
    }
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
    static int area=0, edge=0;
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
        double pos[3]{};
        api->PlayerPos(site,pos);
        nearest(view,pos[0],pos[2],area,edge);
    }
    const float k=S();
    ImGui::SetNextWindowSize(ImVec2(422*k,510*k),ImGuiCond_Always);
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
                    area=(area+i)%8; edge=0; break;
                }
            }
            ImGui::SameLine();
            const auto& g=view.groups[area];
            if(edge>=int(g.length)) edge=0;
            if(button("Prev")) edge=(edge+int(g.length)-1)%int(g.length);
            ImGui::SameLine();
            if(button("Next")) edge=(edge+1)%int(g.length);
            ImGui::SameLine();
            ImGui::Text("%s  /  %d",g.road?"Road":"Pad",area+1);
            mapView(g,edge);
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
                if(Button("Log preview",ImVec2(0,0),true)) {
                    api->Log(mod,"selected rev=%d area=%d mode=%s pair=%u,%u ground=%.9g",
                        view.revision,area,g.road?"road":"pad",a.id,b.id,c.ground);
                    api->Toast("Preview logged. No changes made.");
                }
            }
            Dim("Preview only. Select an edge on the map.");
        }
    }
    ImGui::End();
    if(!open) api->FreeMouse(mod,0);
}
