#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <string>
#include <vector>

namespace {
constexpr float PI = 3.14159265358979323846f;
struct Vec3 { float x, y, z; };
struct MeshObject {
    std::string name;
    std::vector<Vec3> triangles;
    Vec3 position{0.0f, 1.0f, 0.0f};
};
std::vector<MeshObject> objects;
int selected = 0;
int nextId = 1;
float yaw = -35.0f, pitch = 28.0f, distance = 9.0f;
double lastX = 0.0, lastY = 0.0;
bool dragging = false;

void perspective(float fov, float aspect, float nearPlane, float farPlane) {
    const float top = nearPlane * std::tan(fov * PI / 360.0f);
    const float right = top * aspect;
    glFrustum(-right, right, -top, top, nearPlane, farPlane);
}
void drawGrid() {
    glLineWidth(1.0f);
    glBegin(GL_LINES);
    for (int i = -20; i <= 20; ++i) {
        const float tone = (i == 0) ? 0.34f : 0.16f;
        glColor3f(tone, tone, tone + 0.025f);
        glVertex3f(static_cast<float>(i), 0.0f, -20.0f);
        glVertex3f(static_cast<float>(i), 0.0f, 20.0f);
        glVertex3f(-20.0f, 0.0f, static_cast<float>(i));
        glVertex3f(20.0f, 0.0f, static_cast<float>(i));
    }
    glEnd();
    glLineWidth(2.0f);
    glBegin(GL_LINES);
    glColor3f(0.85f, 0.22f, 0.22f); glVertex3f(0, 0.01f, 0); glVertex3f(3, 0.01f, 0);
    glColor3f(0.25f, 0.75f, 0.38f); glVertex3f(0, 0.01f, 0); glVertex3f(0, 3, 0);
    glColor3f(0.25f, 0.48f, 0.95f); glVertex3f(0, 0.01f, 0); glVertex3f(0, 0.01f, 3);
    glEnd();
}
void triangle(MeshObject& mesh, Vec3 a, Vec3 b, Vec3 c) {
    mesh.triangles.push_back(a); mesh.triangles.push_back(b); mesh.triangles.push_back(c);
}
void quad(MeshObject& mesh, Vec3 a, Vec3 b, Vec3 c, Vec3 d) {
    triangle(mesh, a, b, c); triangle(mesh, a, c, d);
}
MeshObject makeCube() {
    MeshObject m; m.name = "Cube";
    const float s = 1.0f;
    quad(m, {-s,-s,s},{s,-s,s},{s,s,s},{-s,s,s});
    quad(m, {s,-s,-s},{-s,-s,-s},{-s,s,-s},{s,s,-s});
    quad(m, {-s,s,s},{s,s,s},{s,s,-s},{-s,s,-s});
    quad(m, {-s,-s,-s},{s,-s,-s},{s,-s,s},{-s,-s,s});
    quad(m, {s,-s,s},{s,-s,-s},{s,s,-s},{s,s,s});
    quad(m, {-s,-s,-s},{-s,-s,s},{-s,s,s},{-s,s,-s});
    return m;
}
MeshObject makePlane() {
    MeshObject m; m.name = "Plane";
    quad(m, {-1,0,-1},{1,0,-1},{1,0,1},{-1,0,1});
    return m;
}
MeshObject makeSphere() {
    MeshObject m; m.name = "Sphere";
    constexpr int rings = 12, segments = 20;
    for (int r = 0; r < rings; ++r) {
        const float a0 = -PI/2.0f + PI * static_cast<float>(r) / rings;
        const float a1 = -PI/2.0f + PI * static_cast<float>(r+1) / rings;
        for (int s = 0; s < segments; ++s) {
            const float b0 = 2.0f*PI*static_cast<float>(s)/segments;
            const float b1 = 2.0f*PI*static_cast<float>(s+1)/segments;
            auto point=[](float a,float b){ return Vec3{std::cos(a)*std::cos(b),std::sin(a),std::cos(a)*std::sin(b)}; };
            Vec3 p0=point(a0,b0), p1=point(a0,b1), p2=point(a1,b1), p3=point(a1,b0);
            quad(m,p0,p1,p2,p3);
        }
    }
    return m;
}
MeshObject makeCylinder() {
    MeshObject m; m.name = "Cylinder";
    constexpr int segments = 24;
    for (int i=0;i<segments;++i) {
        float a=2.0f*PI*static_cast<float>(i)/segments;
        float b=2.0f*PI*static_cast<float>(i+1)/segments;
        Vec3 p0{std::cos(a),-1,std::sin(a)}, p1{std::cos(b),-1,std::sin(b)};
        Vec3 p2{std::cos(b),1,std::sin(b)}, p3{std::cos(a),1,std::sin(a)};
        quad(m,p0,p1,p2,p3);
        triangle(m,{0,-1,0},p1,p0);
        triangle(m,{0,1,0},p3,p2);
    }
    return m;
}
void printObjects() {
    std::cout << "\nObjects (" << objects.size() << "):\n";
    for (std::size_t i=0;i<objects.size();++i)
        std::cout << (static_cast<int>(i)==selected ? " > " : "   ") << i+1 << ". " << objects[i].name << "\n";
}
void updateTitle(GLFWwindow* window) {
    std::string title="Nwras Imator | Modeling | Objects: "+std::to_string(objects.size());
    if (!objects.empty() && selected>=0 && selected<static_cast<int>(objects.size()))
        title+=" | Selected: "+objects[static_cast<std::size_t>(selected)].name;
    title+=" | 1 Cube  2 Sphere  3 Cylinder  4 Plane  Tab Select  Del Remove";
    glfwSetWindowTitle(window,title.c_str());
}
void addObject(GLFWwindow* window, MeshObject mesh) {
    mesh.position.x = static_cast<float>((static_cast<int>(objects.size())%3)-1)*2.8f;
    mesh.position.z = static_cast<float>((static_cast<int>(objects.size())/3))*2.8f;
    objects.push_back(std::move(mesh));
    selected=static_cast<int>(objects.size())-1;
    updateTitle(window); printObjects();
}
void drawObject(const MeshObject& mesh, bool isSelected) {
    glPushMatrix();
    glTranslatef(mesh.position.x,mesh.position.y,mesh.position.z);
    if (isSelected) glColor3f(1.0f,0.66f,0.20f);
    else glColor3f(0.30f,0.53f,0.82f);
    glBegin(GL_TRIANGLES);
    for (const Vec3& v:mesh.triangles) glVertex3f(v.x,v.y,v.z);
    glEnd();
    if (isSelected) {
        glDisable(GL_DEPTH_TEST);
        glColor3f(1.0f,0.78f,0.28f);
        glLineWidth(1.5f);
        glBegin(GL_LINES);
        for (std::size_t i=0;i+2<mesh.triangles.size();i+=3) {
            const Vec3 a=mesh.triangles[i], b=mesh.triangles[i+1], c=mesh.triangles[i+2];
            glVertex3f(a.x,a.y,a.z); glVertex3f(b.x,b.y,b.z);
            glVertex3f(b.x,b.y,b.z); glVertex3f(c.x,c.y,c.z);
            glVertex3f(c.x,c.y,c.z); glVertex3f(a.x,a.y,a.z);
        }
        glEnd();
        glEnable(GL_DEPTH_TEST);
    }
    glPopMatrix();
}
void framebufferSize(GLFWwindow*, int width, int height) { glViewport(0,0,width,std::max(height,1)); }
void mouseButton(GLFWwindow* window,int button,int action,int) {
    if (button==GLFW_MOUSE_BUTTON_LEFT) {
        dragging=action==GLFW_PRESS;
        glfwGetCursorPos(window,&lastX,&lastY);
    }
}
void cursorMove(GLFWwindow*,double x,double y) {
    if (!dragging) return;
    yaw+=static_cast<float>(x-lastX)*0.45f;
    pitch=std::clamp(pitch+static_cast<float>(y-lastY)*0.35f,-85.0f,85.0f);
    lastX=x; lastY=y;
}
void scroll(GLFWwindow*,double,double y) { distance=std::clamp(distance-static_cast<float>(y)*0.7f,3.0f,35.0f); }
void key(GLFWwindow* window,int keyCode,int,int action,int mods) {
    if (action!=GLFW_PRESS && action!=GLFW_REPEAT) return;
    if (keyCode==GLFW_KEY_ESCAPE) glfwSetWindowShouldClose(window,GLFW_TRUE);
    if (keyCode==GLFW_KEY_R) { yaw=-35.0f; pitch=28.0f; distance=9.0f; }
    if (keyCode==GLFW_KEY_1) addObject(window,makeCube());
    if (keyCode==GLFW_KEY_2) addObject(window,makeSphere());
    if (keyCode==GLFW_KEY_3) addObject(window,makeCylinder());
    if (keyCode==GLFW_KEY_4) addObject(window,makePlane());
    if (keyCode==GLFW_KEY_TAB && !objects.empty()) {
        selected=(selected+((mods&GLFW_MOD_SHIFT)?static_cast<int>(objects.size())-1:1))%static_cast<int>(objects.size());
        updateTitle(window); printObjects();
    }
    if ((keyCode==GLFW_KEY_DELETE || keyCode==GLFW_KEY_BACKSPACE) && !objects.empty()) {
        objects.erase(objects.begin()+selected);
        selected=objects.empty()?-1:std::min(selected,static_cast<int>(objects.size())-1);
        updateTitle(window); printObjects();
    }
    if (keyCode==GLFW_KEY_D && (mods&GLFW_MOD_CONTROL) && !objects.empty()) {
        MeshObject copy=objects[static_cast<std::size_t>(selected)];
        copy.name+=" Copy";
        copy.position.x+=1.0f; copy.position.z+=1.0f;
        objects.push_back(std::move(copy)); selected=static_cast<int>(objects.size())-1;
        updateTitle(window); printObjects();
    }
}
}

int main() {
    if (!glfwInit()) { std::cerr<<"Could not initialize GLFW. Check your graphics drivers.\n"; return 1; }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR,2);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR,1);
    glfwWindowHint(GLFW_DEPTH_BITS,24);
    GLFWwindow* window=glfwCreateWindow(1100,720,"Nwras Imator | Modeling Viewport",nullptr,nullptr);
    if (!window) { std::cerr<<"Could not create an OpenGL window. OpenGL 2.1 or newer is required.\n"; glfwTerminate(); return 1; }
    glfwMakeContextCurrent(window); glfwSwapInterval(1);
    glfwSetFramebufferSizeCallback(window,framebufferSize);
    glfwSetMouseButtonCallback(window,mouseButton);
    glfwSetCursorPosCallback(window,cursorMove);
    glfwSetScrollCallback(window,scroll);
    glfwSetKeyCallback(window,key);
    glEnable(GL_DEPTH_TEST); glDisable(GL_CULL_FACE);
    addObject(window,makeCube());
    while (!glfwWindowShouldClose(window)) {
        int width=1,height=1; glfwGetFramebufferSize(window,&width,&height);
        glViewport(0,0,width,height);
        glClearColor(0.055f,0.065f,0.085f,1.0f);
        glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        glMatrixMode(GL_PROJECTION); glLoadIdentity();
        perspective(45.0f,static_cast<float>(width)/static_cast<float>(std::max(height,1)),0.1f,100.0f);
        glMatrixMode(GL_MODELVIEW); glLoadIdentity();
        glTranslatef(0.0f,-0.25f,-distance);
        glRotatef(pitch,1.0f,0.0f,0.0f); glRotatef(yaw,0.0f,1.0f,0.0f);
        drawGrid();
        for (std::size_t i=0;i<objects.size();++i) drawObject(objects[i],static_cast<int>(i)==selected);
        glfwSwapBuffers(window); glfwPollEvents();
    }
    glfwDestroyWindow(window); glfwTerminate(); return 0;
}
