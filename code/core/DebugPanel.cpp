#include "DebugPanel.h"
#include <glad/gl.h>
#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <stdexcept>

namespace fw {
// Rebuild at the actual display density before starting a new ImGui frame.
void DebugPanel::resize(int width,int height,float density) {
    float ratio=std::clamp(std::min(width/1280.f,height/790.f),1.f,2.25f);
    int px=int(std::round(18*ratio*density));
    if (px==fontPixels_ && density==density_) return;
    auto& io=ImGui::GetIO();
    static const char* fonts[]={"assets/fonts/chinese.ttf","C:/Windows/Fonts/msyh.ttc",
        "C:/Windows/Fonts/simhei.ttf","/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
        "/System/Library/Fonts/PingFang.ttc"};
    ImGui_ImplOpenGL3_DestroyFontsTexture();
    io.Fonts->Clear();
    io.FontDefault=nullptr;
    ImFontConfig config;
    config.OversampleH=2;
    // Store ranges for the entire lifetime of the atlas.
    static ImVector<ImWchar> ranges;
    if (ranges.empty()) {
        ImFontGlyphRangesBuilder builder;
        builder.AddRanges(io.Fonts->GetGlyphRangesDefault());
        builder.AddText("框架控制台烟花系统场景调试×面板辅助线全屏摄像机自由固定环绕电影正侧俯视仰半径米高度角速弧秒移动升降右键转向每圈时长义路运镜野°位置重记录头，至少两帧。已有播放撤回清空模拟间继续暂停归零倍网格湖坐标轴发射点范围球爆炸毫平均性能监与显卡粒子垂直同步着色器载");
        builder.BuildRanges(&ranges);
    }
    for (auto path:fonts) {
        if (!std::filesystem::exists(path)) continue;
        io.FontDefault=io.Fonts->AddFontFromFileTTF(path,float(px),&config,ranges.Data);
        if (io.FontDefault) break;
    }
    if (!io.FontDefault) throw std::runtime_error("Install Chinese font assets/fonts/chinese.ttf");
    io.FontGlobalScale=1/density;
    if (!ImGui_ImplOpenGL3_CreateFontsTexture()) throw std::runtime_error("Font upload failed");
    fontPixels_=px;
    density_=density;
    scale_=px/(18*density);
}

static void stylePanel(float scale) {
    auto& s=ImGui::GetStyle();
    s.WindowRounding=13;
    s.WindowPadding={17,16};
    s.FrameRounding=5;
    s.FramePadding={6,5};
    s.GrabRounding=5;
    s.ItemSpacing={7,7};
    s.ScaleAllSizes(scale);
    auto c=s.Colors;
    c[ImGuiCol_WindowBg]={.036f,.068f,.124f,.98f};
    c[ImGuiCol_Border]={.30f,.62f,.73f,.32f};
    c[ImGuiCol_Button]=c[ImGuiCol_FrameBg]={.10f,.17f,.26f,1};
    c[ImGuiCol_ButtonHovered]=c[ImGuiCol_FrameBgHovered]={.12f,.31f,.38f,1};
    c[ImGuiCol_TextDisabled]={.62f,.73f,.83f,1};
    c[ImGuiCol_CheckMark]=c[ImGuiCol_SliderGrab]=c[ImGuiCol_PlotLines]={.29f,.89f,.86f,1};
}
void DebugPanel::draw(Camera& camera,Timer& timer,Guides& g,int width,int height,DebugStats stats) {
    history_[cursor_]=timer.frameMs();
    cursor_=(cursor_+1)%int(history_.size());
    if (!visible) return;
    auto oldStyle=ImGui::GetStyle();
    float s=scale_;
    stylePanel(s);
    const auto screen=ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos({14*s,14*s});
    ImGui::SetNextWindowSize({std::min(screen.x-28*s,376*s),std::min(screen.y-28*s,742*s)});
    ImGui::Begin("框架控制台",nullptr,ImGuiWindowFlags_NoTitleBar|ImGuiWindowFlags_NoResize|ImGuiWindowFlags_NoMove);
    const ImVec4 teal(.35f,.93f,.88f,1);
    ImGui::TextColored(teal,"烟花系统   /   场景调试");
    ImGui::SameLine();
    ImGui::TextDisabled("   %d × %d",width,height);
    ImGui::TextDisabled("F1 面板    F2 辅助线    F11 全屏");
    auto button=[&](const char* name,bool active,float w) {
        if (active) ImGui::PushStyleColor(ImGuiCol_Button,ImVec4(.04f,.43f,.46f,1));
        bool pressed=ImGui::Button(name,{s*w,s*32});
        if (active) ImGui::PopStyleColor();
        return pressed;
    };
    auto slider=[&](const char* name,float& value,float lo,float hi,const char* fmt) {
        ImGui::SetNextItemWidth(211*s);
        return ImGui::SliderFloat(name,&value,lo,hi,fmt,ImGuiSliderFlags_AlwaysClamp);
    };
    ImGui::SeparatorText("摄像机");
    auto mode=camera.mode();
    if (button("1 自由",mode==CameraMode::Free,76)) camera.setMode(CameraMode::Free);
    ImGui::SameLine();
    if (button("2 固定",mode==CameraMode::Fixed,76)) camera.setMode(CameraMode::Fixed);
    ImGui::SameLine();
    if (button("3 环绕",mode==CameraMode::Orbit,76)) camera.setMode(CameraMode::Orbit);
    ImGui::SameLine();
    if (button("4 电影",mode==CameraMode::Cinematic,76)) { camera.play(false); timer.setPaused(false); }
    if (mode==CameraMode::Fixed) {
        const char* names[]={"正面","侧面","俯视","仰视"};
        for (int i=0;i<4;++i) {
            if (i) ImGui::SameLine();
            if (button(names[i],camera.shot()==Shot(i),76)) camera.preset(Shot(i));
        }
    }
    auto& c=camera.settings;
    if (mode==CameraMode::Orbit) {
        slider("环绕半径",c.radius,25,180,"%.0f 米");
        slider("环绕高度",c.height,1,90,"%.0f 米");
        slider("角速度",c.rate,-1,1,"%.2f 弧度/秒");
    } else if (mode==CameraMode::Free) {
        slider("移动速度",c.speed,1,60,"%.1f 米/秒");
        ImGui::TextDisabled("WASD 移动   QE 升降   右键转向");
    } else if (mode==CameraMode::Cinematic) {
        slider("每圈时长",c.duration,6,90,"%.0f 秒");
        ImGui::ProgressBar(camera.progress(),{-1,22*s},camera.customPath()?"自定义路径":"电影运镜");
    }
    if (mode!=CameraMode::Cinematic) {
        float fov=camera.fov();
        if (slider("视野角度",fov,20,90,"%.0f°")) camera.zoom((camera.fov()-fov)/2);
    }
    auto eye=camera.view(1).eye;
    ImGui::TextDisabled("位置  %.1f  %.1f  %.1f",eye.x,eye.y,eye.z);
    ImGui::SameLine();
    if (ImGui::SmallButton("重置 R")) camera.reset();
    ImGui::SeparatorText("自定义运镜");
    ImGui::TextDisabled("K 记录镜头，至少两帧。已有 %zu 帧",camera.keyCount());
    if (button("记录",false,76)) camera.recordKey();
    ImGui::SameLine();
    ImGui::BeginDisabled(camera.keyCount()<2);
    if (button("播放",camera.customPath(),76)) { camera.play(true); timer.setPaused(false); }
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!camera.keyCount());
    if (button("撤回",false,76)) camera.undoKey();
    ImGui::SameLine();
    if (button("清空",false,76)) camera.clearKeys();
    ImGui::EndDisabled();
    ImGui::SeparatorText("模拟时间");
    if (ImGui::Button(timer.paused()?"继续":"暂停")) timer.setPaused(!timer.paused());
    ImGui::SameLine();
    if (ImGui::Button("归零")) timer.reset();
    ImGui::SameLine();
    ImGui::Text("%.2f 秒   120 Hz",timer.time());
    float scale=timer.scale();
    if (slider("播放倍速",scale,.25f,2,"%.2f ×")) timer.setScale(scale);
    if (ImGui::CollapsingHeader("场景辅助",ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Checkbox("网格",&g.grid); ImGui::SameLine(124*s);
        ImGui::Checkbox("湖面",&g.water); ImGui::SameLine(232*s);
        ImGui::Checkbox("坐标轴",&g.axes);
        ImGui::Checkbox("发射点",&g.launch); ImGui::SameLine(124*s);
        ImGui::Checkbox("高度线",&g.heightLine); ImGui::SameLine(232*s);
        ImGui::Checkbox("范围球",&g.bounds);
        slider("爆炸高度",g.altitude,10,100,"%.1f 米");
        slider("爆炸半径",g.radius,1,40,"%.1f 米");
    }
    ImGui::TextColored(teal,"%.0f FPS    %.2f 毫秒    平均 %.0f",timer.fps(),timer.frameMs(),timer.average());
    if (ImGui::CollapsingHeader("性能监控与显卡")) {
        ImGui::PlotLines("##ms",history_.data(),int(history_.size()),cursor_,nullptr,0,40,{-1,38*s});
        ImGui::Text("粒子 %zu    烟花 %zu",stats.particles,stats.fireworks);
        ImGui::Checkbox("垂直同步",&vsync);
        ImGui::TextWrapped("%s",glGetString(GL_RENDERER));
        ImGui::TextWrapped("GL %s",glGetString(GL_VERSION));
    }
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
        ImVec2 at{(1+q.x/q.w)*s.x*.5f+10*scale_,(1-q.y/q.w)*s.y*.5f-10*scale_};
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
    if (g.launch) text(scene::origin,"发射点",IM_COL32(92,247,236,255));
    if (g.heightLine || g.bounds) {
        char info[80];
        std::snprintf(info,sizeof info,"高度 %.1f 米   半径 %.1f 米",g.altitude,g.radius);
        text({0,g.altitude,0},info,IM_COL32(255,202,114,255));
    }
}
}
