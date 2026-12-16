#include "Application.h"
#include "Camera.h"
#include "DebugPanel.h"
#include <iostream>
#include <fstream>
#include <cstdlib>
#include "Timer.h"
#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <algorithm>
#include <stdexcept>

namespace fw {
struct Session {
    bool gui = false, backend = false, renderer = false;
    ~Session() {
        if (renderer) ImGui_ImplOpenGL3_Shutdown();
        if (backend) ImGui_ImplGlfw_Shutdown();
        if (gui) ImGui::DestroyContext();
        glfwTerminate();
    }
};
int Application::runFramework(bool smoke) {
    Session session;
    if (!glfwInit()) throw std::runtime_error("GLFW initialization failed");
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR,3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR,3);
    glfwWindowHint(GLFW_OPENGL_PROFILE,GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT,GL_TRUE);
    glfwWindowHint(GLFW_VISIBLE,!smoke);
    glfwWindowHint(GLFW_SAMPLES,4);
    auto w = glfwCreateWindow(scene::width,scene::height,"Fireworks | Framework",nullptr,nullptr);
    if (!w) throw std::runtime_error("OpenGL 3.3 Core context unavailable");

    glfwMakeContextCurrent(w);
    if (!gladLoadGL(glfwGetProcAddress) || !GLAD_GL_VERSION_3_3)
        throw std::runtime_error("GLAD initialization failed");
    glfwSwapInterval(1);
    Camera camera;
    camera.reset();
    glfwSetWindowUserPointer(w,&camera);
    glfwSetScrollCallback(w,[](GLFWwindow* window,double,double dy) {
        if (ImGui::GetCurrentContext() && ImGui::GetIO().WantCaptureMouse) return;
        static_cast<Camera*>(glfwGetWindowUserPointer(window))->zoom(float(dy));
    });
    ImGui::CreateContext();
    session.gui = true;
    ImGui::GetIO().IniFilename = nullptr;
    session.backend = ImGui_ImplGlfw_InitForOpenGL(w,true);
    session.renderer = ImGui_ImplOpenGL3_Init("#version 330 core");
    if (!session.backend || !session.renderer) throw std::runtime_error("ImGui initialization failed");
    DebugRenderer renderer;
    DebugPanel panel;
    Guides guides;
    Timer timer;
    if (smoke) renderer.reload();
    int x=0,y=0,width=scene::width,height=scene::height;
    double mx=0,my=0;
    glfwGetCursorPos(w,&mx,&my);
    int smokeFrame=0;
    const char* captureFlag=std::getenv("FW_CAPTURE");
    const bool capture=smoke && captureFlag && *captureFlag;
    while (!glfwWindowShouldClose(w)) {
        glfwPollEvents();
        int a,b;
        glfwGetFramebufferSize(w,&a,&b);
        if (!a || !b) {
            glfwWaitEventsTimeout(.1);
            timer.tick();
            continue;
        }
        float elapsed=timer.tick(), dt=std::min(.1f,elapsed);
        int logicalWidth,logicalHeight;
        glfwGetWindowSize(w,&logicalWidth,&logicalHeight);
        if (logicalWidth<=0 || logicalHeight<=0) continue;
        panel.resize(logicalWidth,logicalHeight,float(b)/logicalHeight);
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        auto pressed=[](ImGuiKey key) {
            return !ImGui::GetIO().WantCaptureKeyboard && ImGui::IsKeyPressed(key,false);
        };
        if (pressed(ImGuiKey_Escape)) glfwSetWindowShouldClose(w,1);
        if (pressed(ImGuiKey_F1)) panel.visible=!panel.visible;
        if (pressed(ImGuiKey_F2)) guides.visible=!guides.visible;
        if (pressed(ImGuiKey_F5)) {
            try {
                renderer.reload();
                panel.reloadStatus="着色器已重载";
            } catch (const std::exception& e) {
                panel.reloadStatus=e.what();
                std::cerr << e.what() << '\n';
                panel.visible=true;
            }
        }
        if (pressed(ImGuiKey_1)) camera.setMode(CameraMode::Free);
        if (pressed(ImGuiKey_2)) camera.setMode(CameraMode::Fixed);
        if (pressed(ImGuiKey_3)) camera.setMode(CameraMode::Orbit);
        if (pressed(ImGuiKey_4)) { camera.play(false); timer.setPaused(false); }
        if (pressed(ImGuiKey_K)) camera.recordKey();
        if (pressed(ImGuiKey_R)) camera.reset();
        if (pressed(ImGuiKey_F11)) {
            if (glfwGetWindowMonitor(w)) glfwSetWindowMonitor(w,nullptr,x,y,width,height,0);
            else {
                glfwGetWindowPos(w,&x,&y);
                glfwGetWindowSize(w,&width,&height);
                auto monitor=glfwGetPrimaryMonitor();
                auto video=glfwGetVideoMode(monitor);
                glfwSetWindowMonitor(w,monitor,0,0,video->width,video->height,video->refreshRate);
            }
        }
        bool vsync=panel.vsync;
        panel.draw(camera,timer,guides,a,b);
        if (vsync!=panel.vsync) glfwSwapInterval(panel.vsync);
        double u,v;
        glfwGetCursorPos(w,&u,&v);
        if (!ImGui::GetIO().WantCaptureMouse && glfwGetMouseButton(w,GLFW_MOUSE_BUTTON_RIGHT))
            camera.rotate(float(u-mx)*.004f,float(my-v)*.004f);
        mx=u; my=v;
        if (!ImGui::GetIO().WantCaptureKeyboard) {
            auto key=[w](int k){ return glfwGetKey(w,k)==GLFW_PRESS; };
            glm::vec3 d(key('D')-key('A'),key('E')-key('Q'),key('W')-key('S'));
            if (glm::length(d)>0) camera.move(glm::normalize(d)*dt*camera.settings.speed*
                (key(GLFW_KEY_LEFT_SHIFT)||key(GLFW_KEY_RIGHT_SHIFT)?3.f:1.f));
        }
        int steps=timer.advance(elapsed);
        camera.update((camera.mode()==CameraMode::Orbit || camera.mode()==CameraMode::Cinematic) ? float(steps*Timer::step) : dt);
        auto view=camera.view(float(a)/b);
        glViewport(0,0,a,b);
        renderer.draw(view,guides);
        panel.labels(view,guides);
        std::vector<unsigned char> pixels;
        if (smoke && (++smokeFrame<3 || (capture && timer.fps()==0))) {
            if (smokeFrame<=2) {
                camera.setMode(smokeFrame==1 ? CameraMode::Orbit : CameraMode::Fixed);
                camera.update(1.f);
            }
            ImGui::Render();
            ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
            glfwSwapBuffers(w);
            if (smokeFrame==1 && std::getenv("FW_WIDE")) glfwSetWindowSize(w,2560,1351);
            continue;
        }
        if (smoke) {
            pixels.resize(size_t(a)*b*4);
            glReadPixels(0,0,a,b,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
            int amber=0,cyan=0;
            for (size_t i=0;i<pixels.size();i+=4) {
                amber+=pixels[i]>170 && pixels[i+1]>70 && pixels[i+2]<155;
                cyan+=pixels[i+1]>180 && pixels[i+2]>180 && pixels[i]<120;
            }
            if (amber<100 || cyan<20) throw std::runtime_error("Missing scene guides");
        }
        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        if (smoke) {
            if (capture) {
                glReadPixels(0,0,a,b,GL_RGBA,GL_UNSIGNED_BYTE,pixels.data());
                std::ofstream file("preview.ppm",std::ios::binary);
                file<<"P6\n"<<a<<' '<<b<<"\n255\n";
                for (int row=b-1;row>=0;--row)
                    for (int col=0;col<a;++col)
                        file.write(reinterpret_cast<char*>(&pixels[4*(row*a+col)]),3);
            }
            if (glGetError()!=GL_NO_ERROR) throw std::runtime_error("OpenGL error");
            break;
        }
        glfwSwapBuffers(w);
    }
    return 0;
}
}
