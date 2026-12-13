#include "Application.h"
#include "Camera.h"
#include "Shader.h"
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
int Application::run(bool smoke) {
    Session session;
    if (!glfwInit()) throw std::runtime_error("GLFW initialization failed");
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR,3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR,3);
    glfwWindowHint(GLFW_OPENGL_PROFILE,GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT,GL_TRUE);
    glfwWindowHint(GLFW_VISIBLE,!smoke);
    auto w = glfwCreateWindow(960,600,"Fireworks | Framework",nullptr,nullptr);
    if (!w) throw std::runtime_error("OpenGL 3.3 Core context unavailable");
    glfwMakeContextCurrent(w);
    if (!gladLoadGL(glfwGetProcAddress) || !GLAD_GL_VERSION_3_3)
        throw std::runtime_error("GLAD initialization failed");
    glfwSwapInterval(1);
    Camera camera;
    CameraMode mode = CameraMode::Orbit;
    glfwSetWindowUserPointer(w,&camera);
    glfwSetScrollCallback(w,[](GLFWwindow* window,double,double dy) {
        static_cast<Camera*>(glfwGetWindowUserPointer(window))->zoom(float(dy));
    });
    ImGui::CreateContext();
    session.gui = true;
    ImGui::GetIO().IniFilename = nullptr;
    session.backend = ImGui_ImplGlfw_InitForOpenGL(w,true);
    session.renderer = ImGui_ImplOpenGL3_Init("#version 330 core");
    if (!session.backend || !session.renderer) throw std::runtime_error("ImGui initialization failed");
    Shader shader;
    shader.load("shaders/core/preview.vert","shaders/core/preview.frag");
    GLuint vao;
    glGenVertexArrays(1,&vao);
    glEnable(GL_DEPTH_TEST);
    Timer timer;
    int x=0,y=0,width=960,height=600;
    bool toggle=false;
    double mx=0,my=0;
    glfwGetCursorPos(w,&mx,&my);
    while (!glfwWindowShouldClose(w)) {
        glfwPollEvents();
        float dt = std::min(.1f,timer.tick());
        auto key = [w](int k) { return glfwGetKey(w,k)==GLFW_PRESS; };
        if (key(GLFW_KEY_ESCAPE)) break;
        if (key(GLFW_KEY_F11) && !toggle) {
            if (glfwGetWindowMonitor(w)) glfwSetWindowMonitor(w,nullptr,x,y,width,height,0);
            else {
                glfwGetWindowPos(w,&x,&y);
                glfwGetWindowSize(w,&width,&height);
                auto monitor = glfwGetPrimaryMonitor();
                auto video = glfwGetVideoMode(monitor);
                glfwSetWindowMonitor(w,monitor,0,0,video->width,video->height,video->refreshRate);
            }
        }
        toggle = key(GLFW_KEY_F11);
        int a,b;
        glfwGetFramebufferSize(w,&a,&b);
        if (!a || !b) { glfwWaitEventsTimeout(.1); continue; }
        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();
        ImGui::Begin("Camera",nullptr,ImGuiWindowFlags_AlwaysAutoResize);
        ImGui::Text("%.0f FPS   |   F11 fullscreen",timer.fps());
        if (ImGui::RadioButton("Orbit",mode==CameraMode::Orbit)) mode=CameraMode::Orbit;
        if (ImGui::RadioButton("Fixed",mode==CameraMode::Fixed)) mode=CameraMode::Fixed;
        if (ImGui::RadioButton("Free: WASD + right drag",mode==CameraMode::Free)) mode=CameraMode::Free;
        ImGui::End();
        camera.setMode(mode);
        double u,v;
        glfwGetCursorPos(w,&u,&v);
        if (!ImGui::GetIO().WantCaptureMouse && glfwGetMouseButton(w,GLFW_MOUSE_BUTTON_RIGHT))
            camera.rotate(float(u-mx)*.004f,float(my-v)*.004f);
        mx=u; my=v;
        if (!ImGui::GetIO().WantCaptureKeyboard)
            camera.move(glm::vec3(key('D')-key('A'),key('E')-key('Q'),key('W')-key('S'))*dt*4.f);
        camera.update(dt);
        auto view = camera.view(float(a)/b);
        glViewport(0,0,a,b);
        glClearColor(.02f,.035f,.08f,1);
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        shader.bind();
        shader.set("vp",view.projection*view.view);
        glBindVertexArray(vao);
        glDrawArrays(GL_TRIANGLES,0,12);
        if (smoke) {
            unsigned char pixel[4]{};
            glReadPixels(a/2,b/2,1,1,GL_RGBA,GL_UNSIGNED_BYTE,pixel);
            if (pixel[0]+pixel[1]+pixel[2]<80) throw std::runtime_error("No geometry drawn");
        }
        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        if (smoke && glGetError()!=GL_NO_ERROR) throw std::runtime_error("OpenGL error");
        glfwSwapBuffers(w);
        if (smoke) break;
    }
    glDeleteVertexArrays(1,&vao);
    return 0;
}
}
