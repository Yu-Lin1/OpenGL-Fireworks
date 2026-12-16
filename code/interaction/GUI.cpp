#include "GUI.h"
#include "Input.h"

#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>

namespace fw {
namespace {
float srgbToLinear(float c) {
    return (c <= 0.04045f) ? (c / 12.92f) : std::pow((c + 0.055f) / 1.055f, 2.4f);
}

float linearToSrgb(float c) {
    c = std::clamp(c, 0.0f, 1.0f);
    return (c <= 0.0031308f) ? (c * 12.92f) : (1.055f * std::pow(c, 1.0f / 2.4f) - 0.055f);
}

void loadChineseFont(float pixelSize) {
    auto& io = ImGui::GetIO();
    static const char* fontPaths[] = {
        "assets/fonts/chinese.ttf",
        "C:/Windows/Fonts/msyh.ttc",
        "C:/Windows/Fonts/simhei.ttf",
        "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
        "/System/Library/Fonts/PingFang.ttc"
    };

    ImGui_ImplOpenGL3_DestroyFontsTexture();
    io.Fonts->Clear();
    io.FontDefault = nullptr;

    ImFontConfig config;
    config.OversampleH = 2;

    static ImVector<ImWchar> ranges;
    if (ranges.empty()) {
        ImFontGlyphRangesBuilder builder;
        builder.AddRanges(io.Fonts->GetGlyphRangesDefault());
        // Include the exact panel labels, including characters outside ImGui's common set.
        builder.AddText("×°。，：（）/显示隐藏"
                        "与主乐二位停像光全兰典冰出切制动参反发变台固场子定射尾屏左序度式强形彩影心态扩拖"
                        "拟换控摄效散数旋景暂曝曲机染柳树模橙次水波浪渐渲源演漫炸点烁烟爆特状环球由电目秒"
                        "程章米粉粒紫纹终经绕继续绿罗置翠背自色花蓝虹螺表视角设辉退速部重量金键闪霓静面音"
                        "频颜高");
        builder.BuildRanges(&ranges);
    }

    for (const char* path : fontPaths) {
        if (!std::filesystem::exists(path)) continue;
        io.FontDefault = io.Fonts->AddFontFromFileTTF(path, pixelSize, &config, ranges.Data);
        if (io.FontDefault) break;
    }
    if (!io.FontDefault) {
        io.FontDefault = io.Fonts->AddFontDefault();
    }
    ImGui_ImplOpenGL3_CreateFontsTexture();
}

void applyPanelStyle(float scale) {
    auto& s = ImGui::GetStyle();
    s.WindowRounding = 12.0f;
    s.WindowPadding = ImVec2(14.0f, 14.0f);
    s.FrameRounding = 5.0f;
    s.FramePadding = ImVec2(6.0f, 5.0f);
    s.GrabRounding = 5.0f;
    s.ItemSpacing = ImVec2(7.0f, 6.0f);
    s.ScaleAllSizes(scale);

    auto* c = s.Colors;
    c[ImGuiCol_WindowBg] = ImVec4(0.036f, 0.068f, 0.124f, 0.94f);
    c[ImGuiCol_Border] = ImVec4(0.30f, 0.62f, 0.73f, 0.35f);
    c[ImGuiCol_Button] = c[ImGuiCol_FrameBg] = ImVec4(0.10f, 0.17f, 0.26f, 1.0f);
    c[ImGuiCol_ButtonHovered] = c[ImGuiCol_FrameBgHovered] = ImVec4(0.14f, 0.33f, 0.42f, 1.0f);
    c[ImGuiCol_ButtonActive] = c[ImGuiCol_FrameBgActive] = ImVec4(0.08f, 0.46f, 0.50f, 1.0f);
    c[ImGuiCol_Header] = ImVec4(0.09f, 0.24f, 0.34f, 0.85f);
    c[ImGuiCol_HeaderHovered] = ImVec4(0.13f, 0.33f, 0.45f, 0.95f);
    c[ImGuiCol_TextDisabled] = ImVec4(0.62f, 0.73f, 0.83f, 1.0f);
    c[ImGuiCol_CheckMark] = c[ImGuiCol_SliderGrab] = ImVec4(0.29f, 0.89f, 0.86f, 1.0f);
}
} // namespace

struct GUI::Impl {
    GLFWwindow* window = nullptr;
    bool ownsContext = false;
    bool panelVisible = true;
    bool initialized = false;
    int fontPixels = 0;
    float density = 1.0f;
    float scale = 1.0f;

    void syncDpi() {
        if (!window || !ImGui::GetCurrentContext()) return;
        int winW = 0, winH = 0, fbW = 0, fbH = 0;
        glfwGetWindowSize(window, &winW, &winH);
        glfwGetFramebufferSize(window, &fbW, &fbH);
        if (winW <= 0 || winH <= 0 || fbW <= 0 || fbH <= 0) return;

        const float d = static_cast<float>(fbH) / static_cast<float>(winH);
        const float ratio = std::clamp(std::min(winW / 1280.0f, winH / 790.0f), 1.0f, 1.65f);
        const int px = static_cast<int>(std::round(17.0f * ratio * d));

        if (ownsContext && (px != fontPixels || std::abs(d - density) > 0.01f)) {
            loadChineseFont(static_cast<float>(px));
            ImGui::GetIO().FontGlobalScale = 1.0f / d;
            fontPixels = px;
            density = d;
            scale = static_cast<float>(px) / (17.0f * d);
        } else {
            density = d;
            scale = ratio;
        }
    }
};

GUI::GUI() : impl_(std::make_unique<Impl>()) {}

GUI::~GUI() {
    if (impl_ && impl_->ownsContext && ImGui::GetCurrentContext()) {
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
    }
}

void GUI::initialize(GLFWwindow* window) {
    impl_->window = window;
    if (!window) return;

    if (!ImGui::GetCurrentContext()) {
        ImGui::CreateContext();
        ImGui::GetIO().IniFilename = nullptr;
        ImGui_ImplGlfw_InitForOpenGL(window, true);
        ImGui_ImplOpenGL3_Init("#version 330 core");
        impl_->ownsContext = true;
    }
    impl_->initialized = true;
    impl_->syncDpi();
}

Commands GUI::beginFrame(Controls& controls, std::size_t particleCount) {
    Commands cmd{};
    if (!impl_->initialized || !ImGui::GetCurrentContext()) {
        return pollInput(impl_->window, false, false);
    }

    impl_->syncDpi();
    if (impl_->ownsContext) {
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
    }

    if (ImGui::IsKeyPressed(ImGuiKey_F1, false)) {
        impl_->panelVisible = !impl_->panelVisible;
    }
    if (!impl_->panelVisible) return pollInput(impl_->window, false, false);

    const auto oldStyle = ImGui::GetStyle();
    const float s = impl_->scale;
    applyPanelStyle(s);

    const ImVec2 display = ImGui::GetIO().DisplaySize;
    const float panelW = std::min(display.x - 28.0f * s, 400.0f * s);
    const float panelH = std::min(display.y - 28.0f * s, 790.0f * s);
    ImGui::SetNextWindowPos(ImVec2(std::max(14.0f * s, display.x - panelW - 14.0f * s), 14.0f * s), ImGuiCond_Always);
    ImGui::SetNextWindowSize(ImVec2(panelW, panelH), ImGuiCond_Always);

    if (ImGui::Begin("烟花表演控制台", nullptr, ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize)) {
        const ImVec4 teal(0.35f, 0.93f, 0.88f, 1.0f);
        ImGui::TextColored(teal, "粒子: %zu    %.0f FPS", particleCount, ImGui::GetIO().Framerate);
        ImGui::SameLine();
        ImGui::TextDisabled("F1 显示/隐藏");

        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.08f, 0.45f, 0.48f, 1.0f));
        if (ImGui::Button("发射烟花 (Space / 左键)", ImVec2(-1.0f, 34.0f * s))) {
            cmd.launch = true;
        }
        ImGui::PopStyleColor();
        ImGui::SliderFloat("发射位置 X", &controls.firework.origin.x, -30.0f, 30.0f, "%.1f m");
        ImGui::SliderFloat("发射位置 Z", &controls.firework.origin.z, -30.0f, 30.0f, "%.1f m");


        const float halfW = (ImGui::GetContentRegionAvail().x - 7.0f * s) * 0.5f;
        if (ImGui::Button(controls.paused ? "继续模拟" : "暂停模拟", ImVec2(halfW, 28.0f * s))) {
            controls.paused = !controls.paused;
        }
        ImGui::SameLine();
        if (ImGui::Button("重置场景 (Del)", ImVec2(halfW, 28.0f * s))) {
            cmd.reset = true;
        }

        if (ImGui::Button("全屏切换 (F11)", ImVec2(halfW, 26.0f * s))) {
            cmd.toggleFullscreen = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("退出程序 (Esc)", ImVec2(halfW, 26.0f * s))) {
            cmd.quit = true;
        }

        ImGui::SeparatorText("表演模式");
        ImGui::Checkbox("自动烟花表演", &controls.automatic);
        const char* showNames[] = {"经典 (Classic)", "浪漫 (Romantic)", "终章 (Finale)"};
        int showIdx = static_cast<int>(controls.show);
        if (ImGui::Combo("表演曲目", &showIdx, showNames, 3)) {
            controls.show = static_cast<Show>(showIdx);
        }

        if (ImGui::CollapsingHeader("烟花参数", ImGuiTreeNodeFlags_DefaultOpen)) {
            const char* shapeNames[] = {"球形", "环形", "心形", "柳树", "螺旋"};
            int shapeIdx = static_cast<int>(controls.firework.type);
            if (ImGui::Combo("烟花形状", &shapeIdx, shapeNames, 5)) {
                controls.firework.type = static_cast<FireworkType>(shapeIdx);
            }

            float srgb[3] = {
                linearToSrgb(controls.firework.color.r),
                linearToSrgb(controls.firework.color.g),
                linearToSrgb(controls.firework.color.b)
            };
            if (ImGui::ColorEdit3("烟花颜色", srgb)) {
                controls.firework.color = glm::vec3(
                    srgbToLinear(srgb[0]),
                    srgbToLinear(srgb[1]),
                    srgbToLinear(srgb[2]));
            }

            struct PresetColor { const char* name; glm::vec3 linear; };
            static const std::array<PresetColor, 5> presets{{
                {"金橙", {1.0f, 0.45f, 0.08f}},
                {"冰蓝", {0.15f, 0.55f, 1.0f}},
                {"霓虹粉", {1.0f, 0.12f, 0.45f}},
                {"翠绿", {0.15f, 0.92f, 0.35f}},
                {"紫罗兰", {0.65f, 0.20f, 1.0f}}
            }};
            for (std::size_t i = 0; i < presets.size(); ++i) {
                if (i > 0) ImGui::SameLine();
                if (ImGui::SmallButton(presets[i].name)) {
                    controls.firework.color = presets[i].linear;
                }
            }

            ImGui::SliderInt("粒子数量", &controls.firework.count, 100, 2000);
            ImGui::SliderFloat("扩散速度", &controls.firework.speed, 5.0f, 40.0f, "%.1f m/s");
            ImGui::SliderFloat("爆炸高度", &controls.firework.height, 15.0f, 80.0f, "%.1f m");
            ImGui::Checkbox("二次爆炸", &controls.firework.secondary);
        }

        if (ImGui::CollapsingHeader("摄像机视角")) {
            const char* camNames[] = {"自由", "固定", "环绕", "电影"};
            int camIdx = static_cast<int>(controls.camera);
            for (int i = 0; i < 4; ++i) {
                if (i > 0) ImGui::SameLine();
                const bool active = (camIdx == i);
                if (active) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.04f, 0.43f, 0.46f, 1.0f));
                if (ImGui::Button(camNames[i], ImVec2(64.0f * s, 26.0f * s))) {
                    controls.camera = static_cast<CameraMode>(i);
                }
                if (active) ImGui::PopStyleColor();
            }
        }

        if (ImGui::CollapsingHeader("渲染与特效", ImGuiTreeNodeFlags_DefaultOpen)) {
            auto& r = controls.render;
            ImGui::Checkbox("HDR", &r.hdr);
            ImGui::SameLine(140.0f * s);
            ImGui::Checkbox("Bloom 辉光", &r.bloom);
            ImGui::SliderFloat("辉光强度", &r.bloomStrength, 0.0f, 3.0f, "%.2f");
            ImGui::SliderFloat("曝光度", &r.exposure, 0.2f, 3.0f, "%.2f");
            ImGui::SliderFloat("Gamma", &r.gamma, 1.4f, 2.8f, "%.2f");

            ImGui::Checkbox("动态点光源", &r.dynamicLighting);
            ImGui::SameLine(140.0f * s);
            ImGui::Checkbox("水面反射", &r.reflection);
            ImGui::Checkbox("水面波纹", &r.ripples);
            ImGui::SameLine(140.0f * s);
            ImGui::Checkbox("粒子拖尾", &r.trails);
            ImGui::Checkbox("粒子闪烁", &r.twinkle);
            ImGui::SameLine(140.0f * s);
            ImGui::Checkbox("渐变色彩", &r.gradient);
        }

        if (ImGui::CollapsingHeader("音频设置", ImGuiTreeNodeFlags_DefaultOpen)) {
            auto& a = controls.audio;
            ImGui::Checkbox("烟花音效", &a.sound);
            ImGui::SameLine(140.0f * s);
            ImGui::Checkbox("背景音乐", &a.music);
            ImGui::Checkbox("全部静音", &a.muted);
            ImGui::SliderFloat("主音量", &a.volume, 0.0f, 1.0f, "%.2f");
        }
    }
    ImGui::End();
    ImGui::GetStyle() = oldStyle;

    const Commands inputCmd = pollInput(impl_->window, capturesMouse(), capturesKeyboard());
    cmd.launch = cmd.launch || inputCmd.launch;
    cmd.reset = cmd.reset || inputCmd.reset;
    cmd.toggleFullscreen = cmd.toggleFullscreen || inputCmd.toggleFullscreen;
    cmd.quit = cmd.quit || inputCmd.quit;
    return cmd;
}

bool GUI::capturesMouse() const {
    return impl_->panelVisible && ImGui::GetCurrentContext() != nullptr && ImGui::GetIO().WantCaptureMouse;
}

bool GUI::capturesKeyboard() const {
    return impl_->panelVisible && ImGui::GetCurrentContext() != nullptr && ImGui::GetIO().WantCaptureKeyboard;
}

void GUI::draw() {
    if (!impl_->initialized || !ImGui::GetCurrentContext()) return;
    if (impl_->ownsContext) {
        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    }
}
} // namespace fw
