#include "DebugPanel.h"
#include <glad/gl.h>
#include <imgui.h>
#include <algorithm>
#include <cstdio>

namespace fw {
static void stylePanel() {
    auto& s=ImGui::GetStyle();
    s.WindowRounding=12;
    s.WindowPadding={18,16};
    s.FrameRounding=5;
    s.FramePadding={6,4};
    s.GrabRounding=5;
    s.ItemSpacing={8,6};
    auto c=s.Colors;
    c[ImGuiCol_WindowBg]={.038f,.073f,.129f,.97f};
    c[ImGuiCol_Border]={.30f,.62f,.73f,.28f};
    c[ImGuiCol_Button]=c[ImGuiCol_FrameBg]={.09f,.17f,.25f,1};
    c[ImGuiCol_ButtonHovered]=c[ImGuiCol_FrameBgHovered]={.12f,.31f,.38f,1};
    c[ImGuiCol_CheckMark]=c[ImGuiCol_SliderGrab]=c[ImGuiCol_PlotLines]={.29f,.89f,.86f,1};
}
void DebugPanel::draw(Camera& camera,Timer& timer,Guides& g,int width,int height,DebugStats stats) {
    history_[cursor_]=timer.frameMs();
    cursor_=(cursor_+1)%int(history_.size());
    if (!visible) return;

    auto oldStyle=ImGui::GetStyle();
    stylePanel();
    const auto screen=ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos({16,16});
    ImGui::SetNextWindowSize({std::min(screen.x-32,324.f),std::min(screen.y-32,674.f)});
    if (!ImGui::Begin("Framework",nullptr,ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove)) {
        ImGui::End();
        ImGui::GetStyle()=oldStyle;
        return;
    }
    const ImVec4 teal(.35f,.93f,.88f,1);
    ImGui::TextColored(teal,"FIREWORKS    /    SCENE INSPECTOR");
    ImGui::TextDisabled("%d x %d    |    F1 panel   F2 guides",width,height);
    ImGui::SeparatorText("Camera");
    auto mode=[&](CameraMode m,const char* name) {
        bool selected=m==camera.mode();
        if (selected) ImGui::PushStyleColor(ImGuiCol_Button,ImVec4(.04f,.43f,.46f,1));
        if (ImGui::Button(name,{84,26})) camera.setMode(m);
        if (selected) ImGui::PopStyleColor();
    };
    mode(CameraMode::Free,"1  Free"); ImGui::SameLine();
    mode(CameraMode::Fixed,"2  Fixed"); ImGui::SameLine();
    mode(CameraMode::Orbit,"3  Orbit");
    auto eye=camera.view(1).eye;
    ImGui::Text("Eye  %.1f  %.1f  %.1f",eye.x,eye.y,eye.z);
    ImGui::PushItemWidth(164);
    float fov=camera.fov();
    if (ImGui::SliderFloat("FOV",&fov,20,90,"%.0f deg")) camera.zoom((camera.fov()-fov)/2);
    auto& c=camera.settings;
    if (camera.mode()==CameraMode::Orbit) {
        ImGui::SliderFloat("Radius",&c.radius,25,180,"%.0f m",ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderFloat("Height",&c.height,1,90,"%.0f m",ImGuiSliderFlags_AlwaysClamp);
        ImGui::SliderFloat("Angular speed",&c.rate,-1,1,"%.2f rad/s",ImGuiSliderFlags_AlwaysClamp);
    } else if (camera.mode()==CameraMode::Free) {
        ImGui::SliderFloat("Move speed",&c.speed,1,60,"%.1f m/s",ImGuiSliderFlags_AlwaysClamp);
        ImGui::TextDisabled("WASD + QE   Shift   Right drag");
    }
    if (ImGui::Button("Reset camera  R")) camera.reset();
    ImGui::SeparatorText("Simulation");
    ImGui::Text("%8.2f s    /    120 Hz fixed step",timer.time());
    float scale=timer.scale();
    if (ImGui::SliderFloat("Time scale",&scale,.25f,2,"%.2fx")) timer.setScale(scale);
    if (ImGui::Button(timer.paused()?"Resume":"Pause",{90,0})) timer.setPaused(!timer.paused());
    ImGui::SameLine();
    if (ImGui::Button("Reset clock")) timer.reset();
    ImGui::SeparatorText("Scene guides");
    ImGui::Checkbox("Grid",&g.grid); ImGui::SameLine(108);
    ImGui::Checkbox("Lake",&g.water); ImGui::SameLine(200);
    ImGui::Checkbox("Axes",&g.axes);
    ImGui::Checkbox("Launch",&g.launch); ImGui::SameLine(108);
    ImGui::Checkbox("Height",&g.heightLine); ImGui::SameLine(200);
    ImGui::Checkbox("Bounds",&g.bounds);
    ImGui::SliderFloat("Altitude",&g.altitude,10,100,"%.1f m",ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("Burst radius",&g.radius,1,40,"%.1f m",ImGuiSliderFlags_AlwaysClamp);
    ImGui::PopItemWidth();
    ImGui::SeparatorText("Performance");
    if (timer.fps()>0)
        ImGui::TextColored(teal,"%.0f FPS    %.2f ms    avg %.0f",timer.fps(),timer.frameMs(),timer.average());
    else
        ImGui::TextDisabled("Measuring frame times...");
    ImGui::PlotLines("##ms",history_.data(),int(history_.size()),cursor_,nullptr,0,40,{-1,34});
    ImGui::Text("Particles %zu    Fireworks %zu",stats.particles,stats.fireworks);
    ImGui::Checkbox("VSync",&vsync);
    ImGui::SameLine();
    ImGui::TextDisabled("F5 reload shaders");
    ImGui::TextWrapped("%s",glGetString(GL_RENDERER));
    ImGui::TextWrapped("GL %s",glGetString(GL_VERSION));
    if (!reloadStatus.empty()) ImGui::TextWrapped("%s",reloadStatus.c_str());
    ImGui::End();
    ImGui::GetStyle()=oldStyle;

}
void DebugPanel::labels(const View& v,const Guides& g) const {
    if (!g.visible) return;
    auto text=[&](glm::vec3 p,const char* label,ImU32 color) {
        auto q=v.projection*v.view*glm::vec4(p,1);
        if (q.w<=0 || q.z>q.w || q.z< -q.w) return;
        auto s=ImGui::GetIO().DisplaySize;
        ImVec2 at{(1+q.x/q.w)*s.x*.5f+9,(1-q.y/q.w)*s.y*.5f-7};
        auto dl=ImGui::GetBackgroundDrawList();
        auto size=ImGui::CalcTextSize(label);
        dl->AddRectFilled({at.x-4,at.y-3},{at.x+size.x+4,at.y+size.y+3},IM_COL32(8,17,33,214),3);
        dl->AddText(at,color,label);
    };
    if (g.axes) {
        text({20,0,0},"X",IM_COL32(255,120,110,255));
        text({0,10,0},"Y",IM_COL32(110,255,148,255));
        text({0,0,20},"Z",IM_COL32(124,180,255,255));
    }
    if (g.launch) text(scene::origin,"LAUNCH",IM_COL32(92,247,236,255));
    if (g.heightLine || g.bounds) {
        char info[80];
        std::snprintf(info,sizeof info,"H %.1f m   R %.1f m",g.altitude,g.radius);
        text({0,g.altitude,0},info,IM_COL32(255,202,114,255));
    }
}
}
