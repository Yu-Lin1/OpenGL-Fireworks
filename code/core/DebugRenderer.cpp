#include "DebugRenderer.h"
#include <glad/gl.h>
#include <cmath>
#include <algorithm>
#include <cstddef>
#include <utility>
namespace fw {
struct Vertex { glm::vec3 p; glm::vec4 color; };
DebugRenderer::DebugRenderer() {
    reload();
    glGenVertexArrays(1,&vao_);
    glGenBuffers(1,&buffer_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER,buffer_);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,sizeof(Vertex),nullptr);
    glVertexAttribPointer(1,4,GL_FLOAT,GL_FALSE,sizeof(Vertex),(void*)offsetof(Vertex,color));
    glBindVertexArray(0);
}
DebugRenderer::~DebugRenderer() {
    glDeleteBuffers(1,&buffer_);
    glDeleteVertexArrays(1,&vao_);
}
void DebugRenderer::reload() {
    Shader grid,lines;
    grid.load("shaders/core/grid.vert","shaders/core/grid.frag");
    lines.load("shaders/core/debug.vert","shaders/core/debug.frag");
    // Replace the pair only after both programs link.
    grid_.swap(grid);
    lines_.swap(lines);
}
void DebugRenderer::draw(const View& view,const Guides& g) {
    glm::mat4 vp=view.projection*view.view;
    glBindVertexArray(vao_);
    grid_.bind();
    grid_.set("inverseVP",glm::inverse(vp));
    grid_.set("eye",view.eye);
    grid_.set("lake",scene::lake);
    grid_.set("water",float(g.visible && g.water));
    grid_.set("grid",float(g.visible && g.grid));
    glDrawArrays(GL_TRIANGLES,0,3);

    std::vector<Vertex> vertices;
    vertices.reserve(6000);
    using V=glm::vec3;
    using C=glm::vec4;
    auto line=[&](V a,V b,C color) {
        vertices.push_back({a,color});
        vertices.push_back({b,color});
    };
    auto ring=[&](V center,V x,V y,C color) {
        V prev=center+x;
        for (int i=1;i<=96;++i) {
            float angle=i*6.2831853f/96;
            V p=center+x*std::cos(angle)+y*std::sin(angle);
            line(prev,p,color);
            prev=p;
        }
    };
    const V X(1,0,0), Y(0,1,0), Z(0,0,1), base=scene::origin, top=base+Y*g.altitude;
    const C gold(1,.68f,.29f,.95f), teal(.22f,.96f,.94f,1);
    if (g.visible && g.axes) {
        line(base,base+20.f*X,{1,.32f,.34f,1});
        line(base,base+10.f*Y,{.4f,1,.55f,1});
        line(base,base+20.f*Z,{.28f,.58f,1,1});
    }
    if (g.visible && g.launch) {
        for(float r:{1.f,2.f,4.f}) ring(base,X*r,Z*r,teal);
    }
    if (g.visible && g.heightLine) {
        for(float h=0;h<g.altitude;h+=1.5f)
            line(base+h*Y,base+std::min(h+.8f,g.altitude)*Y,gold);
        line(top-X,top+X,gold);
        line(top-Y,top+Y,gold);
    }
    if (g.visible && g.bounds) {
        for(int i=0;i<12;++i) {
            float a=i*3.14159265f/12;
            ring(top,g.radius*(X*std::cos(a)+Z*std::sin(a)),Y*g.radius,
                 {1,.62f,.2f,i%6==0?.8f:.33f});
        }
        for(int i=-5;i<=5;++i) {
            float a=i*3.14159265f/12, r=g.radius*std::cos(a);
            ring(top+Y*(g.radius*std::sin(a)),X*r,Z*r,{1,.72f,.38f,i==0?1.f:.5f});
        }
    }
    lines_.bind();
    lines_.set("vp",vp);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    glBindBuffer(GL_ARRAY_BUFFER,buffer_);
    glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(Vertex),vertices.data(),GL_STREAM_DRAW);
    glDrawArrays(GL_LINES,0,GLsizei(vertices.size()));
    glDisable(GL_BLEND);
    glBindVertexArray(0);
    glUseProgram(0);
}
}
