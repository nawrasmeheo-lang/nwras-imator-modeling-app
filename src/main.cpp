#include "viewport_core.hpp"
#include <GLFW/glfw3.h>
#include "viewport_gl.hpp"
#include "viewport_mesh_renderer.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <iostream>
#include <limits>
#include <string>
#include <utility>
#include <vector>

namespace {
nwras::render::MeshRenderer meshRenderer;
constexpr float PI=3.14159265358979323846f;
struct Vec3 { float x,y,z; };
struct EditEdge { int a,b; };
struct EditFace { std::vector<int> vertices; };
struct EditTopology { std::vector<Vec3> vertices; std::vector<EditEdge> edges; std::vector<EditFace> faces; };
enum class ModifierType { Subdivision, Solidify, Mirror, Bevel };
struct MeshModifier {
    ModifierType type=ModifierType::Subdivision;
    bool enabled=true;
    int levels=1;
    float thickness=0.1f;
    float width=0.1f;
    int segments=2;
};
struct MeshObject {
    std::string name;
    std::vector<Vec3> triangles; // Derived render cache; never the authoritative topology.
    mutable EditTopology topology;
    mutable bool topologyInitialized=false;
    std::vector<MeshModifier> modifiers;
    mutable std::vector<Vec3> evaluatedTriangles;
    mutable bool evaluationDirty=true;
    Vec3 position{0,1,0}; float rotationX=0.0f,rotationY=0.0f,rotationZ=0.0f; float scale=1.0f; bool mirrorX=false;
};
void projectEditPoint(const MeshObject& obj,const Vec3& p,float& x,float& y,int w,int h);
Vec3 editPointWorld(const MeshObject& obj,const Vec3& p);
const std::vector<Vec3>& evaluatedMeshTriangles(const MeshObject& obj);
EditTopology bevelTopologyAll(const EditTopology& source,float width,int segments);
EditTopology buildEditTopologyFromTriangles(const MeshObject& obj);
EditTopology buildEditTopology(const MeshObject& obj);
std::vector<MeshObject> objects;
int selected=0;
float yaw=-35.0f,pitch=28.0f,distance=9.0f;
double lastX=0,lastY=0,pressX=0,pressY=0;
bool dragging=false;
enum class TransformTool { Move, Rotate, Scale };
TransformTool activeTool=TransformTool::Move;
bool transformDragging=false;
bool transformModal=false;
int modalTransformAxis=0;
float transformStartRotationX=0,transformStartRotationY=0,transformStartRotationZ=0;
enum class AppMode { Object, Edit, Sculpt, WeightPaint, TexturePaint, VertexPaint };
enum class SculptBrush { Draw, Smooth, Grab, Inflate };
SculptBrush activeSculptBrush=SculptBrush::Draw;
bool applySculptStroke(MeshObject& obj,double cx,double cy,double dx,double dy,SculptBrush brush,float radius,float strength);
bool sculptStrokeActive=false;
double sculptCursorX=0,sculptCursorY=0,sculptStrokeLastX=0,sculptStrokeLastY=0;
float sculptBrushRadius=72.0f,sculptBrushStrength=.35f;
AppMode appMode=AppMode::Object;
bool modeDropdownOpen=false;
bool editMode=false;
enum class EditSelectionMode { Vertex, Edge, Face };
EditSelectionMode editSelectionMode=EditSelectionMode::Vertex;
int editSelection=-1;
bool editTransformModal=false;
bool extrudeModal=false,insetModal=false;
int componentModalFace=-1;
EditTopology editTransformStartTopology;
EditTopology componentModalStartTopology;
double editTransformStartX=0.0,editTransformStartY=0.0;
double componentModalStartX=0.0,componentModalStartY=0.0;
int editTransformAxis=0;
enum class EditTransformKind { Move, Rotate, Scale };
EditTransformKind editTransformKind=EditTransformKind::Move;
const char* appModeLabel(AppMode mode) {
    switch(mode) {
    case AppMode::Object:return "OBJECT MODE";
    case AppMode::Edit:return "EDIT MODE";
    case AppMode::Sculpt:return "SCULPT MODE";
    case AppMode::WeightPaint:return "WEIGHT PAINT";
    case AppMode::TexturePaint:return "TEXTURE PAINT";
    case AppMode::VertexPaint:return "VERTEX PAINT";
    }
    return "OBJECT MODE";
}
void setAppMode(AppMode mode) {
    appMode=mode;editMode=(mode==AppMode::Edit);modeDropdownOpen=false;
    editTransformModal=false;
    editSelection=-1;transformDragging=false;transformModal=false;sculptStrokeActive=false;
}
int modifierSelection=-1;
bool modifierPropertiesExpanded=false;
bool loopCutModal=false;
int loopCutCount=1;
bool bevelModal=false;
int bevelSegments=1;
bool knifeDrawing=false;
double knifeStartX=0,knifeStartY=0,knifeEndX=0,knifeEndY=0;
int transformAxis=0;
double transformStartX=0,transformStartY=0;
Vec3 transformStartPosition{0,0,0};
float transformStartRotation=0,transformStartScale=1;
int viewportWidth=786,viewportHeight=570,viewportX=90,viewportY=145;

// Convert viewport pixel movement into world-space motion on the camera-facing plane.
Vec3 worldDeltaToObjectLocal(const MeshObject& obj,const Vec3& delta) {
    const float rx=-obj.rotationX*PI/180.0f,ry=-obj.rotationY*PI/180.0f,rz=-obj.rotationZ*PI/180.0f;
    Vec3 p=delta;
    float c=std::cos(rz),sn=std::sin(rz);p={c*p.x-sn*p.y,sn*p.x+c*p.y,p.z};
    c=std::cos(ry);sn=std::sin(ry);p={c*p.x+sn*p.z,p.y,-sn*p.x+c*p.z};
    c=std::cos(rx);sn=std::sin(rx);p={p.x,c*p.y-sn*p.z,sn*p.y+c*p.z};
    const float scale=std::max(std::abs(obj.scale),0.0001f);
    return {p.x/scale,p.y/scale,p.z/scale};
}
std::vector<int> selectedEditVertices(const EditTopology& topo,EditSelectionMode mode,int selection) {
    std::vector<int> result;
    if(mode==EditSelectionMode::Vertex) {
        if(selection>=0&&selection<int(topo.vertices.size()))result.push_back(selection);
    } else if(mode==EditSelectionMode::Edge) {
        if(selection>=0&&selection<int(topo.edges.size())) {
            const auto& e=topo.edges[size_t(selection)];result={e.a,e.b};
        }
    } else if(selection>=0&&selection<int(topo.faces.size())) result=topo.faces[size_t(selection)].vertices;
    std::sort(result.begin(),result.end());
    result.erase(std::unique(result.begin(),result.end()),result.end());
    return result;
}
float editSelectionViewDepth(const MeshObject& obj,const EditTopology& topo,EditSelectionMode mode,int selection) {
    const auto affected=selectedEditVertices(topo,mode,selection);
    if(affected.empty())return std::max(distance,0.1f);
    Vec3 center{0,0,0};
    for(int index:affected) {
        const Vec3 world=editPointWorld(obj,topo.vertices[size_t(index)]);
        center.x+=world.x;center.y+=world.y;center.z+=world.z;
    }
    const float inv=1.0f/float(affected.size());
    center.x*=inv;center.y*=inv;center.z*=inv;
    const auto camera=nwras::view::toCameraSpace({yaw,pitch,distance},{center.x,center.y,center.z});
    return std::max(0.1f,-camera.z);
}
Vec3 cameraPlaneDelta(float dx,float dy,float viewDepth=-1.0f) {
    const float yawRad=yaw*PI/180.0f;
    const float pitchRad=pitch*PI/180.0f;
    const float safeHeight=float(std::max(viewportHeight,1));
    const float depth=viewDepth>0.0f?viewDepth:std::max(distance,0.1f);
    const float worldPerPixel=(2.0f*depth*std::tan(PI/8.0f))/safeHeight;
    const float screenRight=dx*worldPerPixel;
    const float screenUp=-dy*worldPerPixel;
    const float rightX=std::cos(yawRad),rightZ=std::sin(yawRad);
    const float upX=std::sin(pitchRad)*std::sin(yawRad);
    const float upY=std::cos(pitchRad);
    const float upZ=-std::sin(pitchRad)*std::cos(yawRad);
    return {rightX*screenRight+upX*screenUp,
            upY*screenUp,
            rightZ*screenRight+upZ*screenUp};
}

void drawGrid() {
    glLineWidth(1); glBegin(GL_LINES);
    for(int i=-20;i<=20;++i) {
        float tone=i==0?0.34f:0.16f; glColor3f(tone,tone,tone+0.025f);
        glVertex3f(float(i),0,-20); glVertex3f(float(i),0,20);
        glVertex3f(-20,0,float(i)); glVertex3f(20,0,float(i));
    }
    glEnd(); glLineWidth(2); glBegin(GL_LINES);
    glColor3f(.85f,.22f,.22f); glVertex3f(0,.01f,0); glVertex3f(3,.01f,0);
    glColor3f(.25f,.75f,.38f); glVertex3f(0,.01f,0); glVertex3f(0,3,0);
    glColor3f(.25f,.48f,.95f); glVertex3f(0,.01f,0); glVertex3f(0,.01f,3);
    glEnd();
}
int meshVertex(MeshObject& m,const Vec3& p) {
    for(size_t i=0;i<m.topology.vertices.size();++i) {
        const Vec3& q=m.topology.vertices[i];
        if(std::abs(p.x-q.x)<0.0001f&&std::abs(p.y-q.y)<0.0001f&&std::abs(p.z-q.z)<0.0001f)return int(i);
    }
    m.topology.vertices.push_back(p);
    return int(m.topology.vertices.size())-1;
}
void rebuildTopologyEdges(EditTopology& topology) {
    topology.edges.clear();
    for(const auto& face:topology.faces)for(size_t i=0;i<face.vertices.size();++i) {
        int a=face.vertices[i],b=face.vertices[(i+1)%face.vertices.size()];
        if(a>b)std::swap(a,b);
        bool exists=false;
        for(const auto& edge:topology.edges)if(edge.a==a&&edge.b==b){exists=true;break;}
        if(!exists)topology.edges.push_back({a,b});
    }
}
void polygon(MeshObject& m,const std::vector<Vec3>& points) {
    if(points.size()<3)return;
    std::vector<Vec3> clean;
    for(const Vec3& p:points) {
        if(clean.empty() || std::abs(clean.back().x-p.x)>0.0001f ||
           std::abs(clean.back().y-p.y)>0.0001f || std::abs(clean.back().z-p.z)>0.0001f)
            clean.push_back(p);
    }
    if(clean.size()>2 && std::abs(clean.front().x-clean.back().x)<0.0001f &&
       std::abs(clean.front().y-clean.back().y)<0.0001f &&
       std::abs(clean.front().z-clean.back().z)<0.0001f) clean.pop_back();
    if(clean.size()<3)return;
    EditFace face;
    for(const Vec3& p:clean) {
        int index=meshVertex(m,p);
        if(face.vertices.empty() || face.vertices.back()!=index) face.vertices.push_back(index);
    }
    if(face.vertices.size()>2 && face.vertices.front()==face.vertices.back())face.vertices.pop_back();
    if(face.vertices.size()<3)return;
    // Reject zero-area polygons before they enter the authoritative topology.
    Vec3 n{0,0,0};
    for(size_t i=0;i<clean.size();++i) {
        const Vec3& a=clean[i];const Vec3& b=clean[(i+1)%clean.size()];
        n.x+=(a.y-b.y)*(a.z+b.z);n.y+=(a.z-b.z)*(a.x+b.x);n.z+=(a.x-b.x)*(a.y+b.y);
    }
    if(n.x*n.x+n.y*n.y+n.z*n.z<1e-12f)return;
    m.topology.faces.push_back(face);
    rebuildTopologyEdges(m.topology);
    const Vec3& a=clean[0];
    for(size_t i=1;i+1<clean.size();++i) {
        m.triangles.push_back(a);m.triangles.push_back(clean[i]);m.triangles.push_back(clean[i+1]);
    }
    m.topologyInitialized=true;
}
void triangle(MeshObject& m,Vec3 a,Vec3 b,Vec3 c) { polygon(m,{a,b,c}); }
void quad(MeshObject& m,Vec3 a,Vec3 b,Vec3 c,Vec3 d) { polygon(m,{a,b,c,d}); }
MeshObject makeCube() {
    MeshObject m;m.name="Cube";float s=1;
    quad(m,{-s,-s,s},{s,-s,s},{s,s,s},{-s,s,s});
    quad(m,{s,-s,-s},{-s,-s,-s},{-s,s,-s},{s,s,-s});
    quad(m,{-s,s,s},{s,s,s},{s,s,-s},{-s,s,-s});
    quad(m,{-s,-s,-s},{s,-s,-s},{s,-s,s},{-s,-s,s});
    quad(m,{s,-s,s},{s,-s,-s},{s,s,-s},{s,s,s});
    quad(m,{-s,-s,-s},{-s,-s,s},{-s,s,s},{-s,s,-s});return m;
}
MeshObject makePlane() { MeshObject m;m.name="Plane";quad(m,{-1,0,-1},{1,0,-1},{1,0,1},{-1,0,1});return m; }
MeshObject makeSphere() {
    MeshObject m;m.name="Sphere";constexpr int rings=12,segments=20;
    for(int r=0;r<rings;++r) {
        float a0=-PI/2+PI*float(r)/rings,a1=-PI/2+PI*float(r+1)/rings;
        for(int s=0;s<segments;++s) {
            float b0=2*PI*float(s)/segments,b1=2*PI*float(s+1)/segments;
            auto p=[](float a,float b){return Vec3{std::cos(a)*std::cos(b),std::sin(a),std::cos(a)*std::sin(b)};};
            quad(m,p(a0,b0),p(a0,b1),p(a1,b1),p(a1,b0));
        }
    }return m;
}
MeshObject makeCylinder() {
    MeshObject m;m.name="Cylinder";constexpr int n=24;
    for(int i=0;i<n;++i) {
        float a=2*PI*float(i)/n,b=2*PI*float(i+1)/n;
        Vec3 p0{std::cos(a),-1,std::sin(a)},p1{std::cos(b),-1,std::sin(b)};
        Vec3 p2{std::cos(b),1,std::sin(b)},p3{std::cos(a),1,std::sin(a)};
        quad(m,p0,p1,p2,p3);triangle(m,{0,-1,0},p1,p0);triangle(m,{0,1,0},p3,p2);
    }return m;
}
void updateTitle(GLFWwindow* w) {
    std::string t="Nwras Imator | Modeling | صُنعت بواسطة نورس | Objects: "+std::to_string(objects.size());
    if(selected>=0&&selected<static_cast<int>(objects.size()))t+=" | Selected: "+objects[size_t(selected)].name;
    glfwSetWindowTitle(w,t.c_str());
}
void printObjects() {
    std::cout<<"\nScene Objects ("<<objects.size()<<"):\n";
    for(size_t i=0;i<objects.size();++i)std::cout<<(int(i)==selected?" > ":"   ")<<i+1<<". "<<objects[i].name<<"\n";
}
void addObject(GLFWwindow* w,MeshObject m) {
    m.position.x=float((int(objects.size())%3)-1)*2.8f;
    m.position.z=float(int(objects.size())/3)*2.8f;
    objects.push_back(std::move(m));selected=int(objects.size())-1;updateTitle(w);printObjects();
}
void drawObject(const MeshObject& m,bool active) {
    glPushMatrix();glTranslatef(m.position.x,m.position.y,m.position.z);glRotatef(m.rotationZ,0,0,1);glRotatef(m.rotationY,0,1,0);glRotatef(m.rotationX,1,0,0);glScalef(m.scale,m.scale,m.scale);
    const auto& renderTriangles=evaluatedMeshTriangles(m);
    EditTopology wireTopology;
    if(m.modifiers.empty()) {
        wireTopology=buildEditTopology(m);
    } else {
        MeshObject evaluatedSource;
        evaluatedSource.triangles=renderTriangles;
        wireTopology=buildEditTopologyFromTriangles(evaluatedSource);
    }
    auto drawHalf=[&](float mirror) {
        glPushMatrix();if(mirror<0)glScalef(-1,1,1);
        glColor3f(active?1.0f:.30f,active?.66f:.53f,active?.20f:.82f);
        glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(1.0f,1.0f);
        std::vector<float> trianglePositions; trianglePositions.reserve(renderTriangles.size()*3); for(const Vec3& v:renderTriangles){trianglePositions.push_back(v.x);trianglePositions.push_back(v.y);trianglePositions.push_back(v.z);} meshRenderer.draw(trianglePositions,active?1.0f:.30f,active?.66f:.53f,active?.20f:.82f);
        glDisable(GL_POLYGON_OFFSET_FILL);
        if(active) {
            // Draw authoritative polygon edges only: triangulation diagonals are not mesh edges.
            glEnable(GL_DEPTH_TEST);glColor3f(1,.78f,.28f);glLineWidth(1.5f);glBegin(GL_LINES);
            for(const auto& edge:wireTopology.edges) {
                if(edge.a<0||edge.b<0||edge.a>=int(wireTopology.vertices.size())||edge.b>=int(wireTopology.vertices.size()))continue;
                const Vec3& a=wireTopology.vertices[size_t(edge.a)];
                const Vec3& b=wireTopology.vertices[size_t(edge.b)];
                glVertex3f(a.x,a.y,a.z);glVertex3f(b.x,b.y,b.z);
            }
            glEnd();
        }
        glPopMatrix();
    };
    drawHalf(1.0f);if(m.mirrorX)drawHalf(-1.0f);
    glPopMatrix();
}
// Compact 5x7 bitmap font for the lightweight viewport overlay.
std::array<unsigned char,7> glyph(char c) {
    // The compact bitmap font stores uppercase glyphs only. Normalize input so
    // mixed-case object names and property labels remain readable in the UI.
    if(c>='a'&&c<='z') c=char(c-'a'+'A');
    switch(c) {
    case 'A':return {14,17,17,31,17,17,17}; case 'B':return {30,17,17,30,17,17,30};
    case 'C':return {14,17,16,16,16,17,14}; case 'D':return {30,17,17,17,17,17,30};
    case 'E':return {31,16,16,30,16,16,31}; case 'F':return {31,16,16,30,16,16,16};
    case 'G':return {14,17,16,23,17,17,15}; case 'H':return {17,17,17,31,17,17,17};
    case 'I':return {14,4,4,4,4,4,14}; case 'J':return {7,2,2,2,18,18,12};
    case 'K':return {17,18,20,24,20,18,17}; case 'L':return {16,16,16,16,16,16,31};
    case 'M':return {17,27,21,21,17,17,17}; case 'N':return {17,25,21,19,17,17,17};
    case 'O':return {14,17,17,17,17,17,14}; case 'P':return {30,17,17,30,16,16,16};
    case 'Q':return {14,17,17,17,21,18,13}; case 'R':return {30,17,17,30,20,18,17};
    case 'S':return {15,16,16,14,1,1,30}; case 'T':return {31,4,4,4,4,4,4};
    case 'U':return {17,17,17,17,17,17,14}; case 'V':return {17,17,17,17,17,10,4};
    case 'W':return {17,17,17,21,21,21,10}; case 'X':return {17,17,10,4,10,17,17};
    case 'Y':return {17,17,10,4,4,4,4}; case 'Z':return {31,1,2,4,8,16,31};
    case '0':return {14,17,19,21,25,17,14}; case '1':return {4,12,4,4,4,4,14};
    case '2':return {14,17,1,2,4,8,31}; case '3':return {30,1,1,14,1,1,30};
    case '4':return {2,6,10,18,31,2,2}; case '5':return {31,16,16,30,1,1,30};
    case '6':return {14,16,16,30,17,17,14}; case '7':return {31,1,2,4,8,8,8};
    case '8':return {14,17,17,14,17,17,14}; case '9':return {14,17,17,15,1,1,14};
    case ':':return {0,4,4,0,4,4,0}; case '-':return {0,0,0,31,0,0,0};
    case '>':return {16,8,4,2,4,8,16}; case ' ':return {0,0,0,0,0,0,0};
    default:return {0,0,0,0,0,0,0};
    }
}
void rect(float x,float y,float w,float h,float r,float g,float b) {
    glColor3f(r,g,b);glBegin(GL_QUADS);glVertex2f(x,y);glVertex2f(x+w,y);glVertex2f(x+w,y+h);glVertex2f(x,y+h);glEnd();
}
void drawText(float x,float y,const std::string& s,float scale,float r,float g,float b) {
    glColor3f(r,g,b);
    for(char c:s) {
        auto rows=glyph(c);
        for(int row=0;row<7;++row)for(int col=0;col<5;++col)
            if(rows[size_t(row)]&(1u<<(4-col))) {
                float px=x+col*scale,py=y+row*scale;
                glBegin(GL_QUADS);glVertex2f(px,py);glVertex2f(px+scale*.82f,py);
                glVertex2f(px+scale*.82f,py+scale*.82f);glVertex2f(px,py+scale*.82f);glEnd();
            }
        x+=6*scale;
    }
}
void projectObject(const Vec3& p,float& sx,float& sy,int width,int height) {
    const auto projected=nwras::view::project(
        {yaw,pitch,distance},{p.x,p.y,p.z},width,height,viewportX,viewportY);
    sx=projected.visible?projected.x:-1000.0f;
    sy=projected.visible?projected.y:-1000.0f;
}
void projectedGizmoAxis(int axis,float& cx,float& cy,float& ex,float& ey) {
    const Vec3 origin=objects[size_t(selected)].position;
    Vec3 endpoint=origin;
    constexpr float axisLength=1.8f;
    if(axis==1)endpoint.x+=axisLength;
    else if(axis==2)endpoint.y+=axisLength;
    else endpoint.z+=axisLength;
    projectObject(origin,cx,cy,viewportWidth,viewportHeight);
    projectObject(endpoint,ex,ey,viewportWidth,viewportHeight);
}
void drawTransformGizmo(int width,int height) {
    if(selected<0||selected>=int(objects.size()))return;
    float cx,cy;projectObject(objects[size_t(selected)].position,cx,cy,viewportWidth,viewportHeight);
    if(cx<0||cx>width-214||cy<0||cy>height)return;
    glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();glOrtho(0,width,height,0,-1,1);
    glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();glDisable(GL_DEPTH_TEST);
    if(activeTool==TransformTool::Rotate) {
        glLineWidth(2.2f);glColor3f(.95f,.72f,.25f);glBegin(GL_LINE_LOOP);
        for(int i=0;i<48;++i){float a=2*PI*float(i)/48;glVertex2f(cx+38*std::cos(a),cy+38*std::sin(a));}
        glEnd();
    } else {
        const float colors[3][3]={{.95f,.25f,.25f},{.25f,.85f,.38f},{.25f,.52f,.98f}};
        glLineWidth(3.0f);glBegin(GL_LINES);
        for(int axis=1;axis<=3;++axis) {
            float x0,y0,x1,y1;projectedGizmoAxis(axis,x0,y0,x1,y1);
            glColor3f(colors[axis-1][0],colors[axis-1][1],colors[axis-1][2]);
            glVertex2f(x0,y0);glVertex2f(x1,y1);
        }
        glEnd();glPointSize(8);glBegin(GL_POINTS);
        for(int axis=1;axis<=3;++axis) {
            float x0,y0,x1,y1;projectedGizmoAxis(axis,x0,y0,x1,y1);
            glColor3f(colors[axis-1][0],colors[axis-1][1],colors[axis-1][2]);glVertex2f(x1,y1);
        }
        glEnd();
    }
    const char* label=activeTool==TransformTool::Move?"MOVE":activeTool==TransformTool::Rotate?"ROTATE":"SCALE";
    drawText(cx+12,cy+12,label,1.35f,.95f,.90f,.65f);
    glEnable(GL_DEPTH_TEST);glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GL_MODELVIEW);
}
int gizmoHit(double x,double y,int width,int height) {
    if(selected<0||selected>=int(objects.size()))return 0;
    float cx,cy;projectObject(objects[size_t(selected)].position,cx,cy,viewportWidth,viewportHeight);
    if(activeTool==TransformTool::Rotate) {
        double d=std::hypot(x-cx,y-cy);return d>29&&d<48?4:0;
    }
    int hit=0;double best=11.0*11.0;
    for(int axis=1;axis<=3;++axis) {
        float x0,y0,x1,y1;projectedGizmoAxis(axis,x0,y0,x1,y1);
        const double vx=x1-x0,vy=y1-y0,len=vx*vx+vy*vy;
        if(len<1.0)continue;
        const double t=std::clamp(((x-x0)*vx+(y-y0)*vy)/len,0.0,1.0);
        const double dx=x-(x0+t*vx),dy=y-(y0+t*vy),d=dx*dx+dy*dy;
        if(t>.18&&d<best){best=d;hit=axis;}
    }
    return hit;
}

EditTopology buildEditTopologyFromTriangles(const MeshObject& obj) {
    EditTopology topo;
    auto vertexIndex=[&](const Vec3& p) {
        for(size_t i=0;i<topo.vertices.size();++i) {
            const Vec3& q=topo.vertices[i];
            if(std::abs(p.x-q.x)<0.0001f&&std::abs(p.y-q.y)<0.0001f&&std::abs(p.z-q.z)<0.0001f)return int(i);
        }
        topo.vertices.push_back(p);return int(topo.vertices.size())-1;
    };
    struct Triangle { int v[3]; };
    std::vector<Triangle> triangles;
    for(size_t i=0;i+2<obj.triangles.size();i+=3)
        triangles.push_back({{vertexIndex(obj.triangles[i]),vertexIndex(obj.triangles[i+1]),vertexIndex(obj.triangles[i+2])}});
    std::vector<bool> used(triangles.size(),false);
    auto point=[&](int i)->const Vec3& { return topo.vertices[size_t(i)]; };
    auto normal=[&](const Triangle& t) {
        const Vec3& a=point(t.v[0]);const Vec3& b=point(t.v[1]);const Vec3& c=point(t.v[2]);
        Vec3 u{b.x-a.x,b.y-a.y,b.z-a.z},v{c.x-a.x,c.y-a.y,c.z-a.z};
        return Vec3{u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x};
    };
    for(size_t i=0;i<triangles.size();++i) {
        if(used[i])continue;
        const Triangle& a=triangles[i];std::vector<int> polygon={a.v[0],a.v[1],a.v[2]};
        const Vec3 na=normal(a);const float la=std::sqrt(na.x*na.x+na.y*na.y+na.z*na.z);
        if(la>1e-8f) {
            for(size_t j=i+1;j<triangles.size();++j) {
                if(used[j])continue;
                const Triangle& b=triangles[j];int shared[2]={-1,-1},count=0;
                for(int av:a.v)for(int bv:b.v)if(av==bv&&count<2)shared[count++]=av;
                if(count!=2)continue;
                const Vec3 nb=normal(b);const float lb=std::sqrt(nb.x*nb.x+nb.y*nb.y+nb.z*nb.z);
                if(lb<1e-8f)continue;
                const float alignment=(na.x*nb.x+na.y*nb.y+na.z*nb.z)/(la*lb);
                if(alignment<0.9999f)continue;
                // Build the quad by walking its four directed boundary edges.
                // This preserves winding and avoids bow-tie vertex order.
                std::vector<std::pair<int,int>> boundary;
                auto appendBoundary=[&](const Triangle& tri) {
                    for(int k=0;k<3;++k) {
                        const int u=tri.v[k],v=tri.v[(k+1)%3];
                        if((u==shared[0]&&v==shared[1])||(u==shared[1]&&v==shared[0]))continue;
                        boundary.push_back({u,v});
                    }
                };
                appendBoundary(a);appendBoundary(b);
                if(boundary.size()!=4)continue;
                std::vector<bool> edgeUsed(4,false);
                polygon={boundary[0].first,boundary[0].second};edgeUsed[0]=true;
                while(polygon.size()<4) {
                    const int current=polygon.back();bool advanced=false;
                    for(size_t e=0;e<boundary.size();++e) {
                        if(!edgeUsed[e]&&boundary[e].first==current) {
                            polygon.push_back(boundary[e].second);edgeUsed[e]=true;advanced=true;break;
                        }
                    }
                    if(!advanced)break;
                }
                if(polygon.size()!=4)continue;
                bool closes=false;
                for(size_t e=0;e<boundary.size();++e)
                    if(!edgeUsed[e]&&boundary[e].first==polygon.back()&&boundary[e].second==polygon.front())closes=true;
                if(!closes)continue;
                used[j]=true;break;
            }
        }
        used[i]=true;
        topo.faces.push_back({polygon});
        for(size_t k=0;k<polygon.size();++k) {
            int u=polygon[k],v=polygon[(k+1)%polygon.size()];
            if(u>v)std::swap(u,v);
            bool exists=false;for(const auto& e:topo.edges)if(e.a==u&&e.b==v){exists=true;break;}
            if(!exists)topo.edges.push_back({u,v});
        }
    }
    return topo;
}

EditTopology buildEditTopology(const MeshObject& obj) {
    if(!obj.topologyInitialized) {
        obj.topology=buildEditTopologyFromTriangles(obj);
        obj.topologyInitialized=true;
    }
    return obj.topology;
}

bool validateTopology(const EditTopology& topo) {
    std::vector<int> edgeUse;
    std::vector<std::pair<int,int>> edges;
    for(const auto& face:topo.faces) {
        if(face.vertices.size()<3)return false;
        std::vector<int> unique=face.vertices;
        for(int index:face.vertices)if(index<0||index>=int(topo.vertices.size()))return false;
        std::sort(unique.begin(),unique.end());
        if(std::adjacent_find(unique.begin(),unique.end())!=unique.end())return false;
        Vec3 normal{0,0,0};
        for(size_t i=0;i<face.vertices.size();++i) {
            const Vec3& a=topo.vertices[size_t(face.vertices[i])];
            const Vec3& b=topo.vertices[size_t(face.vertices[(i+1)%face.vertices.size()])];
            normal.x+=(a.y-b.y)*(a.z+b.z);
            normal.y+=(a.z-b.z)*(a.x+b.x);
            normal.z+=(a.x-b.x)*(a.y+b.y);
            int u=face.vertices[i],v=face.vertices[(i+1)%face.vertices.size()];
            if(u>v)std::swap(u,v);
            auto it=std::find(edges.begin(),edges.end(),std::make_pair(u,v));
            if(it==edges.end()){edges.push_back({u,v});edgeUse.push_back(1);}
            else ++edgeUse[size_t(it-edges.begin())];
        }
        if(normal.x*normal.x+normal.y*normal.y+normal.z*normal.z<1e-12f)return false;
    }
    // Boundary edges (one face) are valid; edges shared by more than two faces are not.
    for(int uses:edgeUse)if(uses>2)return false;
    return true;
}

void rebuildMeshFromTopology(MeshObject& obj,const EditTopology& topo);
bool deleteSelectedComponent(MeshObject& obj,EditSelectionMode mode,int selection) {
    EditTopology source=buildEditTopology(obj);
    if(selection<0)return false;
    EditTopology result;result.vertices=source.vertices;
    int removed=0;
    for(size_t fi=0;fi<source.faces.size();++fi) {
        const auto& face=source.faces[fi];
        bool erase=false;
        if(mode==EditSelectionMode::Face) erase=int(fi)==selection;
        else if(mode==EditSelectionMode::Vertex) {
            if(selection>=int(source.vertices.size()))return false;
            erase=std::find(face.vertices.begin(),face.vertices.end(),selection)!=face.vertices.end();
        } else if(mode==EditSelectionMode::Edge) {
            if(selection>=int(source.edges.size()))return false;
            const auto& edge=source.edges[size_t(selection)];
            bool hasA=std::find(face.vertices.begin(),face.vertices.end(),edge.a)!=face.vertices.end();
            bool hasB=std::find(face.vertices.begin(),face.vertices.end(),edge.b)!=face.vertices.end();
            erase=hasA&&hasB;
        }
        if(erase)++removed;else result.faces.push_back(face);
    }
    if(removed==0)return false;
    std::vector<bool> used(result.vertices.size(),false);
    for(const auto& face:result.faces)for(int v:face.vertices)used[size_t(v)]=true;
    std::vector<int> remap(result.vertices.size(),-1);
    std::vector<Vec3> compact;compact.reserve(result.vertices.size());
    for(size_t i=0;i<result.vertices.size();++i)if(used[i]) {
        remap[i]=int(compact.size());compact.push_back(result.vertices[i]);
    }
    for(auto& face:result.faces)for(int& v:face.vertices)v=remap[size_t(v)];
    result.vertices=std::move(compact);
    if(!result.faces.empty()&&!validateTopology(result))return false;
    if(result.faces.empty()) {
        result.edges.clear();result.vertices.clear();
    }
    rebuildMeshFromTopology(obj,result);
    return true;
}
void rebuildMeshFromTopology(MeshObject& obj,const EditTopology& topo) {
    if(!validateTopology(topo))return;
    obj.topology=topo;
    rebuildTopologyEdges(obj.topology);
    obj.topologyInitialized=true;
    obj.evaluationDirty=true;
    obj.triangles.clear();
    for(const auto& face:topo.faces) {
        if(face.vertices.size()<3)continue;
        const Vec3& a=topo.vertices[size_t(face.vertices[0])];
        for(size_t i=1;i+1<face.vertices.size();++i) {
            obj.triangles.push_back(a);
            obj.triangles.push_back(topo.vertices[size_t(face.vertices[i])]);
            obj.triangles.push_back(topo.vertices[size_t(face.vertices[i+1])]);
        }
    }
}
Vec3 faceNormal(const EditTopology& topo,const EditFace& face) {
    if(face.vertices.size()<3)return {0,1,0};
    const Vec3& a=topo.vertices[size_t(face.vertices[0])];
    const Vec3& b=topo.vertices[size_t(face.vertices[1])];
    const Vec3& c=topo.vertices[size_t(face.vertices[2])];
    Vec3 u{b.x-a.x,b.y-a.y,b.z-a.z},v{c.x-a.x,c.y-a.y,c.z-a.z};
    Vec3 n{u.y*v.z-u.z*v.y,u.z*v.x-u.x*v.z,u.x*v.y-u.y*v.x};
    float length=std::sqrt(n.x*n.x+n.y*n.y+n.z*n.z);
    if(length<1e-8f)return {0,1,0};
    return {n.x/length,n.y/length,n.z/length};
}
bool extrudeSelectedFace(MeshObject& obj,int& selection,float distance=0.5f) {
    EditTopology topo=buildEditTopology(obj);
    if(selection<0||selection>=int(topo.faces.size()))return false;
    const EditFace chosen=topo.faces[size_t(selection)];
    const Vec3 n=faceNormal(topo,chosen);
    EditTopology result;result.vertices=topo.vertices;
    for(size_t i=0;i<topo.faces.size();++i)if(int(i)!=selection)result.faces.push_back(topo.faces[i]);
    std::vector<int> cap;cap.reserve(chosen.vertices.size());
    for(int old:chosen.vertices) {
        const Vec3& p=topo.vertices[size_t(old)];
        result.vertices.push_back({p.x+n.x*distance,p.y+n.y*distance,p.z+n.z*distance});
        cap.push_back(int(result.vertices.size())-1);
    }
    for(size_t i=0;i<chosen.vertices.size();++i) {
        size_t next=(i+1)%chosen.vertices.size();
        result.faces.push_back({{chosen.vertices[i],chosen.vertices[next],cap[next],cap[i]}});
    }
    result.faces.push_back({cap});
    if(!validateTopology(result))return false;rebuildMeshFromTopology(obj,result);selection=int(result.faces.size())-1;return true;
}
bool insetSelectedFace(MeshObject& obj,int& selection,float inset=0.25f) {
    EditTopology topo=buildEditTopology(obj);
    if(selection<0||selection>=int(topo.faces.size()))return false;
    const EditFace chosen=topo.faces[size_t(selection)];
    Vec3 center{0,0,0};
    for(int index:chosen.vertices){const Vec3& p=topo.vertices[size_t(index)];center.x+=p.x;center.y+=p.y;center.z+=p.z;}
    const float inv=1.0f/float(chosen.vertices.size());center.x*=inv;center.y*=inv;center.z*=inv;
    EditTopology result;result.vertices=topo.vertices;
    for(size_t i=0;i<topo.faces.size();++i)if(int(i)!=selection)result.faces.push_back(topo.faces[i]);
    std::vector<int> inner;inner.reserve(chosen.vertices.size());
    inset=std::clamp(inset,0.01f,0.90f);
    for(int old:chosen.vertices) {
        const Vec3& p=topo.vertices[size_t(old)];
        result.vertices.push_back({p.x+(center.x-p.x)*inset,p.y+(center.y-p.y)*inset,p.z+(center.z-p.z)*inset});
        inner.push_back(int(result.vertices.size())-1);
    }
    for(size_t i=0;i<chosen.vertices.size();++i) {
        size_t next=(i+1)%chosen.vertices.size();
        result.faces.push_back({{chosen.vertices[i],chosen.vertices[next],inner[next],inner[i]}});
    }
    result.faces.push_back({inner});
    if(!validateTopology(result))return false;rebuildMeshFromTopology(obj,result);selection=int(result.faces.size())-1;return true;
}
bool mergeSelectedVertex(MeshObject& obj,int& selection) {
    if(selection<0)return false;
    EditTopology topo=buildEditTopology(obj);
    if(selection>=int(topo.vertices.size())||topo.vertices.size()<2)return false;
    int target=-1;float best=std::numeric_limits<float>::max();
    const Vec3 p=topo.vertices[size_t(selection)];
    for(size_t i=0;i<topo.vertices.size();++i)if(int(i)!=selection) {
        const Vec3& q=topo.vertices[i];float dx=p.x-q.x,dy=p.y-q.y,dz=p.z-q.z;
        float d=dx*dx+dy*dy+dz*dz;if(d<best){best=d;target=int(i);}
    }
    if(target<0)return false;
    EditTopology result;result.vertices=topo.vertices;
    for(const auto& face:topo.faces) {
        std::vector<int> polygon;
        for(int v:face.vertices) {
            int mapped=v==selection?target:v;
            if(polygon.empty()||polygon.back()!=mapped)polygon.push_back(mapped);
        }
        if(polygon.size()>1&&polygon.front()==polygon.back())polygon.pop_back();
        std::vector<int> unique=polygon;std::sort(unique.begin(),unique.end());
        unique.erase(std::unique(unique.begin(),unique.end()),unique.end());
        if(unique.size()>=3&&polygon.size()>=3)result.faces.push_back({polygon});
    }
    if(result.faces.empty())return false;
    if(!validateTopology(result))return false;rebuildMeshFromTopology(obj,result);selection=target;return true;
}
bool fillBoundaryFromSelectedEdge(MeshObject& obj,int& selection) {
    EditTopology topo=buildEditTopology(obj);
    if(selection<0||selection>=int(topo.edges.size()))return false;
    auto key=[](int a,int b){if(a>b)std::swap(a,b);return std::pair<int,int>{a,b};};
    std::vector<std::pair<int,int>> boundary;
    for(const auto& edge:topo.edges) {
        int uses=0;
        for(const auto& face:topo.faces)for(size_t i=0;i<face.vertices.size();++i)
            if(key(face.vertices[i],face.vertices[(i+1)%face.vertices.size()])==key(edge.a,edge.b))++uses;
        if(uses==1)boundary.push_back(key(edge.a,edge.b));
    }
    const auto selectedKey=key(topo.edges[size_t(selection)].a,topo.edges[size_t(selection)].b);
    if(std::find(boundary.begin(),boundary.end(),selectedKey)==boundary.end())return false;
    std::vector<std::vector<int>> adjacency(topo.vertices.size());
    for(const auto& edge:boundary){adjacency[size_t(edge.first)].push_back(edge.second);adjacency[size_t(edge.second)].push_back(edge.first);}
    std::vector<int> loop;int previous=-1,current=selectedKey.first;
    const int start=current;
    for(size_t guard=0;guard<=boundary.size();++guard) {
        loop.push_back(current);
        const auto& neighbors=adjacency[size_t(current)];
        if(neighbors.size()!=2)return false;
        int next=neighbors[0]==previous?neighbors[1]:neighbors[0];
        previous=current;current=next;
        if(current==start)break;
    }
    if(current!=start||loop.size()<3)return false;
    EditTopology result=topo;result.faces.push_back({loop});
    if(!validateTopology(result))return false;
    rebuildMeshFromTopology(obj,result);selection=-1;return true;
}


bool subdivideSelectedFace(MeshObject& obj,int& selection) {
    EditTopology topo=buildEditTopology(obj);
    if(selection<0||selection>=int(topo.faces.size()))return false;
    const EditFace face=topo.faces[size_t(selection)];
    if(face.vertices.size()<3)return false;
    Vec3 center{0,0,0};
    for(int v:face.vertices){const Vec3& p=topo.vertices[size_t(v)];center.x+=p.x;center.y+=p.y;center.z+=p.z;}
    const float inv=1.0f/float(face.vertices.size());
    center.x*=inv;center.y*=inv;center.z*=inv;
    EditTopology result;result.vertices=topo.vertices;
    const int centerIndex=int(result.vertices.size());result.vertices.push_back(center);
    auto edgeKey=[](int a,int b){if(a>b)std::swap(a,b);return std::pair<int,int>{a,b};};
    std::vector<std::pair<std::pair<int,int>,int>> midpointByEdge;
    std::vector<int> mids; mids.reserve(face.vertices.size());
    for(size_t i=0;i<face.vertices.size();++i) {
        const int a=face.vertices[i],b=face.vertices[(i+1)%face.vertices.size()];
        const Vec3& p=topo.vertices[size_t(a)];const Vec3& q=topo.vertices[size_t(b)];
        result.vertices.push_back({(p.x+q.x)*.5f,(p.y+q.y)*.5f,(p.z+q.z)*.5f});
        const int mid=int(result.vertices.size())-1;
        mids.push_back(mid);
        midpointByEdge.push_back({edgeKey(a,b),mid});
    }
    for(size_t fi=0;fi<topo.faces.size();++fi) {
        if(int(fi)==selection) {
            for(size_t i=0;i<face.vertices.size();++i) {
                const size_t prev=(i+face.vertices.size()-1)%face.vertices.size();
                result.faces.push_back({{face.vertices[i],mids[i],centerIndex,mids[prev]}});
            }
            continue;
        }
        std::vector<int> expanded;
        const auto& adjacent=topo.faces[fi].vertices;
        for(size_t i=0;i<adjacent.size();++i) {
            const int a=adjacent[i],b=adjacent[(i+1)%adjacent.size()];
            expanded.push_back(a);
            const auto key=edgeKey(a,b);
            for(const auto& entry:midpointByEdge) {
                if(entry.first==key){expanded.push_back(entry.second);break;}
            }
        }
        result.faces.push_back({expanded});
    }
    if(!validateTopology(result))return false;
    rebuildMeshFromTopology(obj,result);
    // The first replacement face occupies the original selected face slot.
    // Keep it selected so the user can immediately continue editing.
    return true;
}
int findEdge(const EditTopology& topo,int a,int b) {
    if(a>b)std::swap(a,b);
    for(size_t i=0;i<topo.edges.size();++i) {
        int x=topo.edges[i].a,y=topo.edges[i].b;
        if(x>y)std::swap(x,y);
        if(x==a&&y==b)return int(i);
    }
    return -1;
}
std::vector<size_t> edgeFaces(const EditTopology& topo,int a,int b) {
    std::vector<size_t> found;
    for(size_t fi=0;fi<topo.faces.size();++fi) {
        const auto& v=topo.faces[fi].vertices;
        for(size_t i=0;i<v.size();++i) {
            int x=v[i],y=v[(i+1)%v.size()];
            if((x==a&&y==b)||(x==b&&y==a)){found.push_back(fi);break;}
        }
    }
    return found;
}

EditTopology subdivideTopologyOnce(const EditTopology& source) {
    if(source.faces.empty())return source;
    EditTopology out;
    const size_t vertexCount=source.vertices.size(),faceCount=source.faces.size();
    std::vector<Vec3> facePoints(faceCount,{0,0,0});
    std::vector<std::vector<int>> vertexFaces(vertexCount),vertexEdges(vertexCount);
    std::vector<std::pair<int,int>> edges;
    std::vector<std::vector<int>> edgeFacesList;
    auto key=[](int a,int b){if(a>b)std::swap(a,b);return std::pair<int,int>{a,b};};
    auto edgeIndex=[&](int a,int b) {
        const auto k=key(a,b);
        for(size_t i=0;i<edges.size();++i)if(edges[i]==k)return int(i);
        edges.push_back(k);edgeFacesList.push_back({});
        return int(edges.size())-1;
    };
    for(size_t fi=0;fi<faceCount;++fi) {
        const auto& face=source.faces[fi].vertices;
        if(face.size()<3)return source;
        for(int v:face) {
            if(v<0||v>=int(vertexCount))return source;
            facePoints[fi].x+=source.vertices[size_t(v)].x;
            facePoints[fi].y+=source.vertices[size_t(v)].y;
            facePoints[fi].z+=source.vertices[size_t(v)].z;
            vertexFaces[size_t(v)].push_back(int(fi));
        }
        const float inv=1.0f/float(face.size());
        facePoints[fi].x*=inv;facePoints[fi].y*=inv;facePoints[fi].z*=inv;
        for(size_t i=0;i<face.size();++i) {
            int a=face[i],b=face[(i+1)%face.size()];
            int ei=edgeIndex(a,b);
            edgeFacesList[size_t(ei)].push_back(int(fi));
        }
    }
    std::vector<Vec3> edgePoints(edges.size());
    for(size_t ei=0;ei<edges.size();++ei) {
        const auto [a,b]=edges[ei];
        const Vec3& p=source.vertices[size_t(a)];const Vec3& q=source.vertices[size_t(b)];
        Vec3 value{(p.x+q.x)*.5f,(p.y+q.y)*.5f,(p.z+q.z)*.5f};
        const auto& adjacent=edgeFacesList[ei];
        if(adjacent.size()==2) {
            const Vec3& f0=facePoints[size_t(adjacent[0])];const Vec3& f1=facePoints[size_t(adjacent[1])];
            value={(p.x+q.x+f0.x+f1.x)*.25f,(p.y+q.y+f0.y+f1.y)*.25f,(p.z+q.z+f0.z+f1.z)*.25f};
        }
        edgePoints[ei]=value;
        vertexEdges[size_t(a)].push_back(int(ei));vertexEdges[size_t(b)].push_back(int(ei));
    }
    std::vector<std::vector<int>> boundaryNeighbors(vertexCount);
    for(size_t ei=0;ei<edges.size();++ei)if(edgeFacesList[ei].size()==1) {
        boundaryNeighbors[size_t(edges[ei].first)].push_back(edges[ei].second);
        boundaryNeighbors[size_t(edges[ei].second)].push_back(edges[ei].first);
    }
    out.vertices.resize(vertexCount);
    for(size_t vi=0;vi<vertexCount;++vi) {
        const Vec3& p=source.vertices[vi];
        const auto& boundary=boundaryNeighbors[vi];
        if(boundary.size()==2) {
            const Vec3& a=source.vertices[size_t(boundary[0])];const Vec3& b=source.vertices[size_t(boundary[1])];
            out.vertices[vi]={(6*p.x+a.x+b.x)/8.0f,(6*p.y+a.y+b.y)/8.0f,(6*p.z+a.z+b.z)/8.0f};
            continue;
        }
        const size_t n=vertexFaces[vi].size();
        if(n==0||vertexEdges[vi].empty()){out.vertices[vi]=p;continue;}
        Vec3 F{0,0,0},R{0,0,0};
        for(int fi:vertexFaces[vi]) {
            const Vec3& q=facePoints[size_t(fi)];F.x+=q.x;F.y+=q.y;F.z+=q.z;
        }
        for(int ei:vertexEdges[vi]) {
            const auto [a,b]=edges[size_t(ei)];
            const Vec3& q=source.vertices[size_t(a)];const Vec3& r=source.vertices[size_t(b)];
            R.x+=(q.x+r.x)*.5f;R.y+=(q.y+r.y)*.5f;R.z+=(q.z+r.z)*.5f;
        }
        const float inv=1.0f/float(n);
        F.x*=inv;F.y*=inv;F.z*=inv;R.x*=inv;R.y*=inv;R.z*=inv;
        const float nf=float(n);
        out.vertices[vi]={(F.x+2*R.x+(nf-3)*p.x)*inv,(F.y+2*R.y+(nf-3)*p.y)*inv,(F.z+2*R.z+(nf-3)*p.z)*inv};
    }
    std::vector<int> facePointIndices(faceCount);
    for(size_t fi=0;fi<faceCount;++fi) {
        facePointIndices[fi]=int(out.vertices.size());out.vertices.push_back(facePoints[fi]);
    }
    std::vector<int> edgePointIndices(edges.size());
    for(size_t ei=0;ei<edges.size();++ei) {
        edgePointIndices[ei]=int(out.vertices.size());out.vertices.push_back(edgePoints[ei]);
    }
    for(size_t fi=0;fi<faceCount;++fi) {
        const auto& face=source.faces[fi].vertices;
        for(size_t i=0;i<face.size();++i) {
            const int current=face[i],next=face[(i+1)%face.size()],previous=face[(i+face.size()-1)%face.size()];
            const int eNext=edgeIndex(current,next),ePrev=edgeIndex(previous,current);
            if(eNext<0||ePrev<0)return source;
            out.faces.push_back({{current,edgePointIndices[size_t(eNext)],facePointIndices[fi],edgePointIndices[size_t(ePrev)]}});
        }
    }
    if(!validateTopology(out))return source;
    rebuildTopologyEdges(out);
    return out;
}
EditTopology mirrorTopologyX(const EditTopology& source) {
    if(source.faces.empty())return source;
    EditTopology out;
    out.vertices=source.vertices;
    std::vector<int> mirrored(source.vertices.size(),-1);
    for(size_t i=0;i<source.vertices.size();++i) {
        const Vec3& p=source.vertices[i];
        if(std::abs(p.x)<1e-5f)mirrored[i]=int(i);
        else {
            mirrored[i]=int(out.vertices.size());
            out.vertices.push_back({-p.x,p.y,p.z});
        }
    }
    for(const auto& face:source.faces) {
        bool liesOnMirrorPlane=true;
        for(int index:face.vertices) {
            if(index<0||index>=int(mirrored.size()))return source;
            if(std::abs(source.vertices[size_t(index)].x)>=1e-5f)liesOnMirrorPlane=false;
        }
        // The center cap is an internal face after mirroring; remove it from both halves.
        if(liesOnMirrorPlane)continue;
        out.faces.push_back(face);
        std::vector<int> reflected;reflected.reserve(face.vertices.size());
        for(auto it=face.vertices.rbegin();it!=face.vertices.rend();++it)
            reflected.push_back(mirrored[size_t(*it)]);
        out.faces.push_back({reflected});
    }
    if(!validateTopology(out))return source;
    rebuildTopologyEdges(out);
    return out;
}
EditTopology solidifyTopology(const EditTopology& source,float thickness) {
    if(source.faces.empty()||std::abs(thickness)<1e-6f)return source;
    std::vector<Vec3> normals(source.vertices.size(),{0,0,0});
    for(const auto& face:source.faces) {
        const Vec3 n=faceNormal(source,face);
        for(int v:face.vertices){auto& sum=normals[size_t(v)];sum.x+=n.x;sum.y+=n.y;sum.z+=n.z;}
    }
    EditTopology out=source;
    std::vector<int> back(source.vertices.size());
    for(size_t i=0;i<source.vertices.size();++i) {
        Vec3 n=normals[i];float len=std::sqrt(n.x*n.x+n.y*n.y+n.z*n.z);
        if(len>1e-8f){n.x/=len;n.y/=len;n.z/=len;}
        const Vec3& p=source.vertices[i];
        back[i]=int(out.vertices.size());
        out.vertices.push_back({p.x-n.x*thickness,p.y-n.y*thickness,p.z-n.z*thickness});
    }
    for(const auto& face:source.faces) {
        std::vector<int> reversed;reversed.reserve(face.vertices.size());
        for(auto it=face.vertices.rbegin();it!=face.vertices.rend();++it)reversed.push_back(back[size_t(*it)]);
        out.faces.push_back({reversed});
    }
    for(const auto& edge:source.edges) {
        if(edgeFaces(source,edge.a,edge.b).size()!=1)continue;
        out.faces.push_back({{edge.a,edge.b,back[size_t(edge.b)],back[size_t(edge.a)]}});
    }
    if(!validateTopology(out))return source;
    rebuildTopologyEdges(out);
    return out;
}
const std::vector<Vec3>& evaluatedMeshTriangles(const MeshObject& obj) {
    if(!obj.evaluationDirty)return obj.evaluatedTriangles;
    EditTopology evaluated=buildEditTopology(obj);
    for(const auto& modifier:obj.modifiers)if(modifier.enabled) {
        if(modifier.type==ModifierType::Subdivision) {
            const int levels=std::clamp(modifier.levels,1,2);
            for(int i=0;i<levels;++i)evaluated=subdivideTopologyOnce(evaluated);
        } else if(modifier.type==ModifierType::Solidify) {
            evaluated=solidifyTopology(evaluated,modifier.thickness);
        } else if(modifier.type==ModifierType::Mirror) {
            evaluated=mirrorTopologyX(evaluated);
        } else if(modifier.type==ModifierType::Bevel) {
            evaluated=bevelTopologyAll(evaluated,modifier.width,modifier.segments);
        }
    }
    obj.evaluatedTriangles.clear();
    for(const auto& face:evaluated.faces)if(face.vertices.size()>=3) {
        const Vec3& a=evaluated.vertices[size_t(face.vertices[0])];
        for(size_t i=1;i+1<face.vertices.size();++i) {
            obj.evaluatedTriangles.push_back(a);
            obj.evaluatedTriangles.push_back(evaluated.vertices[size_t(face.vertices[i])]);
            obj.evaluatedTriangles.push_back(evaluated.vertices[size_t(face.vertices[i+1])]);
        }
    }
    obj.evaluationDirty=false;
    return obj.evaluatedTriangles;
}
bool loopCutSelectedEdge(MeshObject& obj,int& selection,int cuts=1) {
    EditTopology topo=buildEditTopology(obj);
    if(selection<0||selection>=int(topo.edges.size()))return false;
    cuts=std::clamp(cuts,1,32);
    const EditEdge initial=topo.edges[size_t(selection)];
    if(edgeFaces(topo,initial.a,initial.b).size()!=2)return false;

    std::vector<std::pair<int,int>> cutEdges,processedEdges;
    std::vector<bool> faceMarked(topo.faces.size(),false);
    std::vector<int> queueA{initial.a},queueB{initial.b};
    for(size_t q=0;q<queueA.size();++q) {
        const int ea=queueA[q],eb=queueB[q];
        auto sameEdge=[&](const auto& e) {
            return (e.first==ea&&e.second==eb)||(e.first==eb&&e.second==ea);
        };
        if(std::any_of(processedEdges.begin(),processedEdges.end(),sameEdge))continue;
        processedEdges.push_back({ea,eb});
        if(!std::any_of(cutEdges.begin(),cutEdges.end(),sameEdge))cutEdges.push_back({ea,eb});
        const auto adjacent=edgeFaces(topo,ea,eb);
        if(adjacent.empty()||adjacent.size()>2)return false;
        for(size_t fi:adjacent) {
            const auto& v=topo.faces[fi].vertices;
            if(v.size()!=4)return false;
            size_t edgeIndex=0;
            while(edgeIndex<4&&!((v[edgeIndex]==ea&&v[(edgeIndex+1)%4]==eb)||
                                  (v[edgeIndex]==eb&&v[(edgeIndex+1)%4]==ea)))++edgeIndex;
            if(edgeIndex==4)return false;
            const int oa=v[(edgeIndex+2)%4],ob=v[(edgeIndex+3)%4];
            faceMarked[fi]=true;
            auto sameOpposite=[&](const auto& e) {
                return (e.first==oa&&e.second==ob)||(e.first==ob&&e.second==oa);
            };
            if(!std::any_of(cutEdges.begin(),cutEdges.end(),sameOpposite))
                cutEdges.push_back({oa,ob});
            if(edgeFaces(topo,oa,ob).size()==2) {
                bool queued=false;
                for(size_t k=0;k<queueA.size();++k)
                    if((queueA[k]==oa&&queueB[k]==ob)||(queueA[k]==ob&&queueB[k]==oa))queued=true;
                if(!queued){queueA.push_back(oa);queueB.push_back(ob);}
            }
        }
    }

    EditTopology result;
    result.vertices=topo.vertices;
    std::vector<std::vector<int>> edgePoints(topo.edges.size());
    for(const auto& edge:cutEdges) {
        const int ei=findEdge(topo,edge.first,edge.second);
        if(ei<0)return false;
        const EditEdge& canonical=topo.edges[size_t(ei)];
        const Vec3& p=topo.vertices[size_t(canonical.a)];
        const Vec3& q=topo.vertices[size_t(canonical.b)];
        for(int k=1;k<=cuts;++k) {
            const float t=float(k)/float(cuts+1);
            edgePoints[size_t(ei)].push_back(int(result.vertices.size()));
            result.vertices.push_back({
                p.x+(q.x-p.x)*t,
                p.y+(q.y-p.y)*t,
                p.z+(q.z-p.z)*t
            });
        }
    }

    auto pointsAlong=[&](int from,int to)->std::vector<int> {
        const int ei=findEdge(topo,from,to);
        if(ei<0||edgePoints[size_t(ei)].size()!=size_t(cuts))return {};
        std::vector<int> points=edgePoints[size_t(ei)];
        if(topo.edges[size_t(ei)].a!=from)std::reverse(points.begin(),points.end());
        return points;
    };

    for(size_t fi=0;fi<topo.faces.size();++fi) {
        const auto& v=topo.faces[fi].vertices;
        if(!faceMarked[fi]) {
            result.faces.push_back(topo.faces[fi]);
            continue;
        }
        if(v.size()!=4)return false;
        int edgeIndex=-1;
        for(int i=0;i<4;++i) {
            const int ei=findEdge(topo,v[size_t(i)],v[size_t((i+1)%4)]);
            if(ei>=0&&!edgePoints[size_t(ei)].empty()){edgeIndex=i;break;}
        }
        if(edgeIndex<0)return false;

        const int next=(edgeIndex+1)%4;
        const int opposite=(edgeIndex+2)%4;
        const int previous=(edgeIndex+3)%4;
        std::vector<int> alongA=pointsAlong(v[size_t(edgeIndex)],v[size_t(next)]);
        // Reverse the opposite face edge so both rows have matching directions.
        std::vector<int> alongB=pointsAlong(v[size_t(previous)],v[size_t(opposite)]);
        if(alongA.size()!=size_t(cuts)||alongB.size()!=size_t(cuts))return false;

        std::vector<int> rowA{v[size_t(edgeIndex)]};
        std::vector<int> rowB{v[size_t(previous)]};
        rowA.insert(rowA.end(),alongA.begin(),alongA.end());
        rowB.insert(rowB.end(),alongB.begin(),alongB.end());
        rowA.push_back(v[size_t(next)]);
        rowB.push_back(v[size_t(opposite)]);

        for(int k=0;k<=cuts;++k) {
            result.faces.push_back({{
                rowA[size_t(k)],
                rowA[size_t(k+1)],
                rowB[size_t(k+1)],
                rowB[size_t(k)]
            }});
        }
    }

    if(!validateTopology(result))return false;
    rebuildMeshFromTopology(obj,result);
    selection=-1;
    return true;
}
bool bevelSelectedEdge(MeshObject& obj,int& selection,int segments=1,float width=.20f) {
    EditTopology topo=buildEditTopology(obj);
    if(selection<0||selection>=int(topo.edges.size()))return false;
    const EditEdge edge=topo.edges[size_t(selection)];
    const auto adjacent=edgeFaces(topo,edge.a,edge.b);
    if(adjacent.size()!=2)return false;
    segments=std::clamp(segments,1,8);
    width=std::clamp(width,.01f,.45f);
    EditTopology result;result.vertices=topo.vertices;
    std::array<std::array<int,2>,2> cuts{};
    std::vector<std::pair<std::pair<int,int>,int>> edgeCuts;
    auto key=[](int a,int b){if(a>b)std::swap(a,b);return std::pair<int,int>{a,b};};
    for(size_t side=0;side<2;++side) {
        const auto& v=topo.faces[adjacent[side]].vertices;
        size_t i=0;while(i<v.size()&&!((v[i]==edge.a&&v[(i+1)%v.size()]==edge.b)||(v[i]==edge.b&&v[(i+1)%v.size()]==edge.a)))++i;
        if(i==v.size()||v.size()<3)return false;
        int a=v[i],b=v[(i+1)%v.size()],prev=v[(i+v.size()-1)%v.size()],next=v[(i+2)%v.size()];
        const Vec3& pa=topo.vertices[size_t(a)];const Vec3& pb=topo.vertices[size_t(b)];
        const Vec3& pp=topo.vertices[size_t(prev)];const Vec3& pn=topo.vertices[size_t(next)];
        result.vertices.push_back({pa.x+(pp.x-pa.x)*width,pa.y+(pp.y-pa.y)*width,pa.z+(pp.z-pa.z)*width});
        int ca=int(result.vertices.size())-1;
        result.vertices.push_back({pb.x+(pn.x-pb.x)*width,pb.y+(pn.y-pb.y)*width,pb.z+(pn.z-pb.z)*width});
        int cb=int(result.vertices.size())-1;
        const int nearA=a==edge.a?ca:cb;
        const int nearB=a==edge.a?cb:ca;
        cuts[side]={{nearA,nearB}};
        edgeCuts.push_back({key(a,prev),ca});edgeCuts.push_back({key(b,next),cb});
    }
    for(size_t fi=0;fi<topo.faces.size();++fi) {
        int side=-1;for(int k=0;k<2;++k)if(adjacent[size_t(k)]==fi)side=k;
        const auto& v=topo.faces[fi].vertices;
        std::vector<int> rebuilt;
        if(side>=0) {
            size_t edgeIndex=0;
            while(edgeIndex<v.size()&&!((v[edgeIndex]==edge.a&&v[(edgeIndex+1)%v.size()]==edge.b)||
                                         (v[edgeIndex]==edge.b&&v[(edgeIndex+1)%v.size()]==edge.a)))++edgeIndex;
            if(edgeIndex==v.size()||v.size()<3)return false;
            const bool forward=v[edgeIndex]==edge.a;
            rebuilt.push_back(forward?cuts[size_t(side)][0]:cuts[size_t(side)][1]);
            rebuilt.push_back(forward?cuts[size_t(side)][1]:cuts[size_t(side)][0]);
            for(size_t step=2;step<v.size();++step)rebuilt.push_back(v[(edgeIndex+step)%v.size()]);
        } else {
            for(size_t i=0;i<v.size();++i) {
                const int a=v[i],b=v[(i+1)%v.size()];rebuilt.push_back(a);
                for(const auto& cut:edgeCuts)if(cut.first==key(a,b)){rebuilt.push_back(cut.second);break;}
            }
        }
        result.faces.push_back({rebuilt});
    }
    const Vec3 n0=faceNormal(topo,topo.faces[adjacent[0]]);
    const Vec3 n1=faceNormal(topo,topo.faces[adjacent[1]]);
    Vec3 bulge{n0.x+n1.x,n0.y+n1.y,n0.z+n1.z};
    const float bl=std::sqrt(bulge.x*bulge.x+bulge.y*bulge.y+bulge.z*bulge.z);
    if(bl>1e-6f){bulge.x/=bl;bulge.y/=bl;bulge.z/=bl;}
    // Each row follows one adjacent face's cut edge from endpoint A to B.
    std::vector<int> rowA{cuts[0][0]},rowB{cuts[1][0]};
    for(int step=1;step<segments;++step) {
        const float t=float(step)/float(segments);
        const float offset=std::sin(PI*t)*width*.12f;
        const Vec3& a0=result.vertices[size_t(cuts[0][0])];
        const Vec3& a1=result.vertices[size_t(cuts[0][1])];
        const Vec3& b0=result.vertices[size_t(cuts[1][0])];
        const Vec3& b1=result.vertices[size_t(cuts[1][1])];
        result.vertices.push_back({a0.x+(a1.x-a0.x)*t+bulge.x*offset,a0.y+(a1.y-a0.y)*t+bulge.y*offset,a0.z+(a1.z-a0.z)*t+bulge.z*offset});
        rowA.push_back(int(result.vertices.size())-1);
        result.vertices.push_back({b0.x+(b1.x-b0.x)*t+bulge.x*offset,b0.y+(b1.y-b0.y)*t+bulge.y*offset,b0.z+(b1.z-b0.z)*t+bulge.z*offset});
        rowB.push_back(int(result.vertices.size())-1);
    }
    rowA.push_back(cuts[0][1]);rowB.push_back(cuts[1][1]);
    for(int i=0;i<segments;++i)
        result.faces.push_back({{rowA[size_t(i)],rowB[size_t(i)],rowB[size_t(i+1)],rowA[size_t(i+1)]}});
    if(!validateTopology(result))return false;
    rebuildMeshFromTopology(obj,result);selection=-1;return true;
}
EditTopology bevelTopologyAll(const EditTopology& source,float width,int segments) {
    if(source.faces.empty()||source.edges.size()>256)return source;
    const auto originalEdges=source.edges;
    MeshObject working;working.topology=source;working.topologyInitialized=true;
    for(const auto& edge:originalEdges) {
        EditTopology current=buildEditTopology(working);
        int selectedEdge=-1;
        for(size_t i=0;i<current.edges.size();++i) {
            const auto& candidate=current.edges[i];
            if((candidate.a==edge.a&&candidate.b==edge.b)||(candidate.a==edge.b&&candidate.b==edge.a)) {selectedEdge=int(i);break;}
        }
        if(selectedEdge<0)continue;
        if(edgeFaces(current,edge.a,edge.b).size()!=2)continue;
        bevelSelectedEdge(working,selectedEdge,segments,width);
    }
    EditTopology result=buildEditTopology(working);
    return validateTopology(result)?result:source;
}
bool knifeCutFaceBetweenScreenPoints(MeshObject& obj,int& selection,double sx,double sy,double ex,double ey) {
    EditTopology topo=buildEditTopology(obj);
    if(selection<0||selection>=int(topo.faces.size()))return false;
    const EditFace chosen=topo.faces[size_t(selection)];
    if(chosen.vertices.size()<3)return false;
    auto nearestBoundary=[&](double x,double y,int& edgeIndex,float& t) {
        double best=18.0*18.0;edgeIndex=-1;t=0;
        for(size_t i=0;i<chosen.vertices.size();++i) {
            float ax,ay,bx,by;
            projectEditPoint(obj,topo.vertices[size_t(chosen.vertices[i])],ax,ay,viewportWidth,viewportHeight);
            projectEditPoint(obj,topo.vertices[size_t(chosen.vertices[(i+1)%chosen.vertices.size()])],bx,by,viewportWidth,viewportHeight);
            if(ax<0||bx<0)continue;
            double dx=bx-ax,dy=by-ay,len=dx*dx+dy*dy;
            double u=len>0?std::clamp(((x-ax)*dx+(y-ay)*dy)/len,0.0,1.0):0.0;
            double px=ax+u*dx,py=ay+u*dy,d=std::hypot(x-px,y-py);
            if(d<best){best=d;edgeIndex=int(i);t=float(u);}
        }
        return edgeIndex>=0;
    };
    int e0=-1,e1=-1;float t0=0,t1=0;
    if(!nearestBoundary(sx,sy,e0,t0)||!nearestBoundary(ex,ey,e1,t1)||e0==e1)return false;
    if(t0<.02f||t0>.98f||t1<.02f||t1>.98f)return false;
    EditTopology result;result.vertices=topo.vertices;
    auto pointOn=[&](int a,int b,float t) {
        const Vec3& p=topo.vertices[size_t(a)];const Vec3& q=topo.vertices[size_t(b)];
        result.vertices.push_back({p.x+(q.x-p.x)*t,p.y+(q.y-p.y)*t,p.z+(q.z-p.z)*t});
        return int(result.vertices.size())-1;
    };
    int c0=pointOn(chosen.vertices[size_t(e0)],chosen.vertices[(size_t(e0)+1)%chosen.vertices.size()],t0);
    int c1=pointOn(chosen.vertices[size_t(e1)],chosen.vertices[(size_t(e1)+1)%chosen.vertices.size()],t1);
    std::vector<int> boundary;
    for(size_t i=0;i<chosen.vertices.size();++i) {
        boundary.push_back(chosen.vertices[i]);
        if(int(i)==e0)boundary.push_back(c0);
        if(int(i)==e1)boundary.push_back(c1);
    }
    size_t p0=size_t(std::find(boundary.begin(),boundary.end(),c0)-boundary.begin());
    size_t p1=size_t(std::find(boundary.begin(),boundary.end(),c1)-boundary.begin());
    auto path=[&](size_t from,size_t to) {
        std::vector<int> v;size_t i=from;
        for(;;){v.push_back(boundary[i]);if(i==to)break;i=(i+1)%boundary.size();}
        return v;
    };
    auto a=path(p0,p1),b=path(p1,p0);
    if(a.size()<3||b.size()<3)return false;
    for(size_t fi=0;fi<topo.faces.size();++fi) {
        if(int(fi)==selection){result.faces.push_back({a});result.faces.push_back({b});continue;}
        const auto& face=topo.faces[fi].vertices;std::vector<int> expanded;
        for(size_t i=0;i<face.size();++i) {
            int u=face[i],v=face[(i+1)%face.size()];expanded.push_back(u);
            auto insert=[&](int x,int y,int c){if((u==x&&v==y)||(u==y&&v==x))expanded.push_back(c);};
            insert(chosen.vertices[size_t(e0)],chosen.vertices[(size_t(e0)+1)%chosen.vertices.size()],c0);
            insert(chosen.vertices[size_t(e1)],chosen.vertices[(size_t(e1)+1)%chosen.vertices.size()],c1);
        }
        result.faces.push_back({expanded});
    }
    if(!validateTopology(result))return false;
    rebuildMeshFromTopology(obj,result);selection=-1;return true;
}

bool knifeSplitSelectedFace(MeshObject& obj,int& selection) {
    EditTopology topo=buildEditTopology(obj);
    if(selection<0||selection>=int(topo.faces.size()))return false;
    const auto chosen=topo.faces[size_t(selection)];const size_t n=chosen.vertices.size();
    if(n<4)return false;
    const size_t e0=0,e1=n/2;
    const int a0=chosen.vertices[e0],a1=chosen.vertices[(e0+1)%n];
    const int b0=chosen.vertices[e1],b1=chosen.vertices[(e1+1)%n];
    if(a0==b0||a0==b1||a1==b0||a1==b1)return false;
    EditTopology result;result.vertices=topo.vertices;
    auto midpoint=[&](int a,int b) {
        const Vec3& p=topo.vertices[size_t(a)];const Vec3& q=topo.vertices[size_t(b)];
        result.vertices.push_back({(p.x+q.x)*.5f,(p.y+q.y)*.5f,(p.z+q.z)*.5f});
        return int(result.vertices.size())-1;
    };
    const int m0=midpoint(a0,a1),m1=midpoint(b0,b1);
    for(size_t fi=0;fi<topo.faces.size();++fi) {
        if(int(fi)!=selection) {
            auto v=topo.faces[fi].vertices;std::vector<int> expanded;
            for(size_t i=0;i<v.size();++i) {
                expanded.push_back(v[i]);int x=v[i],y=v[(i+1)%v.size()];
                if((x==a0&&y==a1)||(x==a1&&y==a0))expanded.push_back(m0);
                if((x==b0&&y==b1)||(x==b1&&y==b0))expanded.push_back(m1);
            }
            result.faces.push_back({expanded});continue;
        }
        std::vector<int> expanded;
        for(size_t i=0;i<n;++i) {
            expanded.push_back(chosen.vertices[i]);
            if(i==e0)expanded.push_back(m0);
            if(i==e1)expanded.push_back(m1);
        }
        const size_t im0=size_t(std::find(expanded.begin(),expanded.end(),m0)-expanded.begin());
        const size_t im1=size_t(std::find(expanded.begin(),expanded.end(),m1)-expanded.begin());
        auto path=[&](size_t from,size_t to) {
            std::vector<int> p;size_t i=from;
            for(;;){p.push_back(expanded[i]);if(i==to)break;i=(i+1)%expanded.size();}
            return p;
        };
        auto p1=path(im0,im1),p2=path(im1,im0);
        if(p1.size()<3||p2.size()<3)return false;
        result.faces.push_back({p1});result.faces.push_back({p2});
    }
    if(!validateTopology(result))return false;
    rebuildMeshFromTopology(obj,result);selection=int(result.faces.size())-2;return true;
}
bool bridgeBoundaryLoops(MeshObject& obj,int& selection) {
    EditTopology topo=buildEditTopology(obj);
    std::vector<std::pair<int,int>> boundary;
    for(const auto& edge:topo.edges)if(edgeFaces(topo,edge.a,edge.b).size()==1)boundary.push_back({edge.a,edge.b});
    std::vector<std::vector<int>> adjacency(topo.vertices.size());
    for(const auto& e:boundary){adjacency[size_t(e.first)].push_back(e.second);adjacency[size_t(e.second)].push_back(e.first);}
    std::vector<bool> seen(topo.vertices.size(),false);std::vector<std::vector<int>> loops;
    for(size_t start=0;start<adjacency.size();++start)if(!seen[start]&&!adjacency[start].empty()) {
        std::vector<int> component,stack{int(start)};seen[start]=true;
        while(!stack.empty()){int v=stack.back();stack.pop_back();component.push_back(v);
            for(int next:adjacency[size_t(v)])if(!seen[size_t(next)]){seen[size_t(next)]=true;stack.push_back(next);}
        }
        for(int v:component)if(adjacency[size_t(v)].size()!=2)return false;
        std::vector<int> loop;int previous=-1,current=component[0],first=current;
        do {loop.push_back(current);const auto& n=adjacency[size_t(current)];int next=n[0]==previous?n[1]:n[0];previous=current;current=next;}
        while(current!=first&&loop.size()<=component.size());
        if(current!=first||loop.size()!=component.size())return false;
        loops.push_back(loop);
    }
    if(loops.size()!=2||loops[0].size()<3||loops[1].size()<3)return false;
    auto& A=loops[0];auto& B=loops[1];
    float best=std::numeric_limits<float>::max();size_t offsetBest=0;bool reverseBest=false;
    for(int rev=0;rev<2;++rev)for(size_t offset=0;offset<B.size();++offset) {
        float cost=0;
        for(size_t i=0;i<A.size();++i) {
            size_t j=rev?(offset+B.size()-(i%B.size()))%B.size():(offset+i)%B.size();
            const Vec3& p=topo.vertices[size_t(A[i])];const Vec3& q=topo.vertices[size_t(B[j])];
            float dx=p.x-q.x,dy=p.y-q.y,dz=p.z-q.z;cost+=dx*dx+dy*dy+dz*dz;
        }
        if(cost<best){best=cost;offsetBest=offset;reverseBest=rev!=0;}
    }
    auto bIndex=[&](size_t i) {
        return reverseBest?(offsetBest+B.size()-(i%B.size()))%B.size():(offsetBest+i)%B.size();
    };
    EditTopology result=topo;
    // Zipper bridge supports different loop counts by advancing whichever loop
    // reaches its next normalized perimeter step first.
    size_t i=0,j=0;
    while(i<A.size()||j<B.size()) {
        const double nextA=double(i+1)/double(A.size());
        const double nextB=double(j+1)/double(B.size());
        int a0=A[i%A.size()],b0=B[bIndex(j)];
        if(std::abs(nextA-nextB)<1e-9) {
            int a1=A[(i+1)%A.size()],b1=B[bIndex(j+1)];
            result.faces.push_back({{a0,a1,b1,b0}});++i;++j;
        } else if(nextA<nextB) {
            int a1=A[(i+1)%A.size()],b1=B[bIndex(j)];
            result.faces.push_back({{a0,a1,b1}});++i;
        } else {
            int a1=A[i%A.size()],b1=B[bIndex(j+1)];
            result.faces.push_back({{a1,bIndex(j+1)<B.size()?B[bIndex(j+1)]:B[0],b0}});
            ++j;
        }
    }
    if(!validateTopology(result))return false;
    rebuildMeshFromTopology(obj,result);selection=-1;return true;
}

Vec3 editPointWorld(const MeshObject& obj,const Vec3& p) {
    const float rx=obj.rotationX*PI/180.0f,ry=obj.rotationY*PI/180.0f,rz=obj.rotationZ*PI/180.0f;
    Vec3 v{p.x*obj.scale,p.y*obj.scale,p.z*obj.scale};
    const float cx=std::cos(rx),sx=std::sin(rx),cy=std::cos(ry),sy=std::sin(ry),cz=std::cos(rz),sz=std::sin(rz);
    v={v.x,cx*v.y-sx*v.z,sx*v.y+cx*v.z};v={cy*v.x+sy*v.z,v.y,-sy*v.x+cy*v.z};v={cz*v.x-sz*v.y,sz*v.x+cz*v.y,v.z};
    return {obj.position.x+v.x,obj.position.y+v.y,obj.position.z+v.z};
}
void projectEditPoint(const MeshObject& obj,const Vec3& p,float& x,float& y,int w,int h) {
    projectObject(editPointWorld(obj,p),x,y,w,h);
}
bool applySculptStroke(MeshObject& obj,double cx,double cy,double dx,double dy,SculptBrush brush,float radius,float strength) {
    if(!obj.topologyInitialized){obj.topology=buildEditTopology(obj);obj.topologyInitialized=true;}
    EditTopology& topo=obj.topology;
    if(topo.vertices.empty()||radius<2.0f)return false;
    strength=std::clamp(strength,0.0f,1.0f);
    const float moveLength=std::sqrt(float(dx*dx+dy*dy));
    if(moveLength<0.05f||strength<=0.0f)return false;
    const bool needsNormals=brush==SculptBrush::Draw||brush==SculptBrush::Inflate;
    std::vector<Vec3> normals;
    if(needsNormals) {
        normals.assign(topo.vertices.size(),Vec3{0,0,0});
        for(const auto& face:topo.faces) {
            if(face.vertices.size()<3)continue;
            Vec3 n{0,0,0};
            for(size_t i=0;i<face.vertices.size();++i) {
                const Vec3& a=topo.vertices[size_t(face.vertices[i])];
                const Vec3& b=topo.vertices[size_t(face.vertices[(i+1)%face.vertices.size()])];
                n.x+=(a.y-b.y)*(a.z+b.z);n.y+=(a.z-b.z)*(a.x+b.x);n.z+=(a.x-b.x)*(a.y+b.y);
            }
            for(int index:face.vertices){auto& v=normals[size_t(index)];v.x+=n.x;v.y+=n.y;v.z+=n.z;}
        }
    }
    std::vector<std::vector<int>> neighbors;
    std::vector<Vec3> original;
    if(brush==SculptBrush::Smooth) {
        original=topo.vertices;neighbors.resize(topo.vertices.size());
        for(const auto& edge:topo.edges) {
            if(edge.a<0||edge.b<0||size_t(edge.a)>=neighbors.size()||size_t(edge.b)>=neighbors.size())continue;
            neighbors[size_t(edge.a)].push_back(edge.b);neighbors[size_t(edge.b)].push_back(edge.a);
        }
    }
    const float yr=yaw*PI/180.0f,pr=pitch*PI/180.0f;
    const Vec3 cameraRight{std::cos(yr),0,std::sin(yr)};
    const Vec3 cameraUp{-std::sin(yr)*std::sin(pr),std::cos(pr),std::cos(yr)*std::sin(pr)};
    bool changed=false;
    for(size_t i=0;i<topo.vertices.size();++i) {
        const Vec3 p=brush==SculptBrush::Smooth?original[i]:topo.vertices[i];
        float sx,sy;projectEditPoint(obj,p,sx,sy,viewportWidth,viewportHeight);
        if(sx<0||sx>viewportX+viewportWidth||sy<viewportY||sy>viewportY+viewportHeight)continue;
        const float d=std::hypot(float(sx-cx),float(sy-cy));
        if(d>=radius)continue;
        const float t=1.0f-d/radius,weight=t*t*(3.0f-2.0f*t)*strength;
        if(weight<=0.0001f)continue;
        Vec3 deltaLocal{0,0,0};
        if(brush==SculptBrush::Grab) {
            const Vec3 world=editPointWorld(obj,p);
            const float z1=-std::sin(yr)*world.x+std::cos(yr)*world.z;
            const float z2=std::sin(pr)*world.y+std::cos(pr)*z1-distance;
            const float depth=std::max(.2f,-z2);
            const float worldPerPixel=2.0f*depth*std::tan(22.5f*PI/180.0f)/float(std::max(viewportHeight,1));
            Vec3 dw{(cameraRight.x*float(dx)-cameraUp.x*float(dy))*worldPerPixel*weight,
                    (cameraRight.y*float(dx)-cameraUp.y*float(dy))*worldPerPixel*weight,
                    (cameraRight.z*float(dx)-cameraUp.z*float(dy))*worldPerPixel*weight};
            const float rx=-obj.rotationX*PI/180.0f,ry=-obj.rotationY*PI/180.0f,rz=-obj.rotationZ*PI/180.0f,scale=std::max(obj.scale,.001f);
            const float cx=std::cos(rx),sx=std::sin(rx),cy=std::cos(ry),sy=std::sin(ry),cz=std::cos(rz),sz=std::sin(rz);
            Vec3 local{cz*dw.x-sz*dw.y,sz*dw.x+cz*dw.y,dw.z};
            local={cy*local.x-sy*local.z,local.y,sy*local.x+cy*local.z};
            local={local.x,cx*local.y-sx*local.z,sx*local.y+cx*local.z};
            deltaLocal={local.x/scale,local.y/scale,local.z/scale};
        } else if(brush==SculptBrush::Draw||brush==SculptBrush::Inflate) {
            Vec3 n=normals[i];float len=std::sqrt(n.x*n.x+n.y*n.y+n.z*n.z);
            if(len<1e-8f)continue;
            const float step=std::clamp(moveLength,.5f,24.0f)*.006f*weight/std::max(obj.scale,.001f);
            deltaLocal={n.x/len*step,n.y/len*step,n.z/len*step};
        } else if(brush==SculptBrush::Smooth) {
            const auto& adjacent=neighbors[i];if(adjacent.empty())continue;
            Vec3 average{0,0,0};
            for(int index:adjacent){const Vec3& v=original[size_t(index)];average.x+=v.x;average.y+=v.y;average.z+=v.z;}
            const float inv=1.0f/float(adjacent.size());average.x*=inv;average.y*=inv;average.z*=inv;
            const float amount=std::clamp(moveLength*.01f,.02f,.25f)*weight;
            deltaLocal={(average.x-p.x)*amount,(average.y-p.y)*amount,(average.z-p.z)*amount};
        } else return false;
        topo.vertices[i].x+=deltaLocal.x;topo.vertices[i].y+=deltaLocal.y;topo.vertices[i].z+=deltaLocal.z;changed=true;
    }
    if(changed)obj.evaluationDirty=true;
    return changed;
}
void drawEditComponents(int width,int height) {
    if(!editMode||selected<0||selected>=int(objects.size()))return;
    const auto& obj=objects[size_t(selected)];const auto topo=buildEditTopology(obj);
    // Render edit components in the same 3D camera/depth space as the mesh.
    // A screen-space overlay without depth testing exposes rear-side geometry.
    glMatrixMode(GL_PROJECTION);glPushMatrix();
    glMatrixMode(GL_MODELVIEW);glPushMatrix();
    nwras::view::gl::beginSceneViewport(viewportX,viewportY,viewportWidth,viewportHeight,
        {yaw,pitch,distance,-.25f,45.0f,.1f,100.0f});
    glTranslatef(obj.position.x,obj.position.y,obj.position.z);
    glRotatef(obj.rotationZ,0,0,1);glRotatef(obj.rotationY,0,1,0);glRotatef(obj.rotationX,1,0,0);glScalef(obj.scale,obj.scale,obj.scale);
    glEnable(GL_DEPTH_TEST);glDepthFunc(GL_LEQUAL);
    if(editSelectionMode==EditSelectionMode::Vertex) {
        glPointSize(8);glBegin(GL_POINTS);
        for(size_t i=0;i<topo.vertices.size();++i) {
            if(int(i)==editSelection)glColor3f(1.0f,.82f,.18f);
            else glColor3f(.22f,.82f,1.0f);
            const Vec3& p=topo.vertices[i];glVertex3f(p.x,p.y,p.z);
        }
        glEnd();
    } else if(editSelectionMode==EditSelectionMode::Edge) {
        glLineWidth(2.2f);glBegin(GL_LINES);
        for(size_t i=0;i<topo.edges.size();++i) {
            if(int(i)==editSelection)glColor3f(1.0f,.82f,.18f);
            else glColor3f(.22f,.82f,1.0f);
            const Vec3& a=topo.vertices[size_t(topo.edges[i].a)];
            const Vec3& b=topo.vertices[size_t(topo.edges[i].b)];
            glVertex3f(a.x,a.y,a.z);glVertex3f(b.x,b.y,b.z);
        }
        glEnd();
    } else if(editSelection>=0&&editSelection<int(topo.faces.size())) {
        const auto& face=topo.faces[size_t(editSelection)];
        glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glEnable(GL_POLYGON_OFFSET_FILL);glPolygonOffset(-1.0f,-1.0f);
        glColor4f(1.0f,.58f,.08f,.32f);glBegin(GL_POLYGON);
        for(int index:face.vertices) {
            const Vec3& p=topo.vertices[size_t(index)];glVertex3f(p.x,p.y,p.z);
        }
        glEnd();
        glDisable(GL_POLYGON_OFFSET_FILL);glDisable(GL_BLEND);
    }
    nwras::view::gl::restoreOverlayDepthState();glViewport(0,0,width,height);
    glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GL_MODELVIEW);
}
bool pointInProjectedPolygon(double x,double y,const std::vector<std::array<double,2>>& polygon) {
    bool inside=false;
    if(polygon.size()<3)return false;
    for(size_t i=0,j=polygon.size()-1;i<polygon.size();j=i++) {
        const double xi=polygon[i][0],yi=polygon[i][1];
        const double xj=polygon[j][0],yj=polygon[j][1];
        const bool crosses=((yi>y)!=(yj>y)) &&
            (x<(xj-xi)*(y-yi)/(yj-yi)+xi);
        if(crosses)inside=!inside;
    }
    return inside;
}
bool selectEditComponentAt(double x,double y,int width,int height) {
    if(!editMode||selected<0||selected>=int(objects.size()))return false;
    const auto& obj=objects[size_t(selected)];const auto topo=buildEditTopology(obj);
    auto cameraDepth=[](const Vec3& p) {
        return nwras::view::toCameraSpace({yaw,pitch,distance},{p.x,p.y,p.z}).z;
    };
    struct PickTriangle {double ax,ay,bx,by,cx,cy,da,db,dc;};
    constexpr int pickCellSize=32;
    const int pickCols=std::max(1,(width+pickCellSize-1)/pickCellSize);
    const int pickRows=std::max(1,(height+pickCellSize-1)/pickCellSize);
    std::vector<std::vector<PickTriangle>> pickBins(size_t(pickCols*pickRows));
    for(const auto& face:topo.faces) {
        if(face.vertices.size()<3)continue;
        const Vec3& a=topo.vertices[size_t(face.vertices[0])];
        for(size_t j=1;j+1<face.vertices.size();++j) {
            const Vec3& b=topo.vertices[size_t(face.vertices[j])];
            const Vec3& c=topo.vertices[size_t(face.vertices[j+1])];
            float ax,ay,bx,by,cx,cy;
            projectEditPoint(obj,a,ax,ay,width,height);
            projectEditPoint(obj,b,bx,by,width,height);
            projectEditPoint(obj,c,cx,cy,width,height);
            if(ax<0||bx<0||cx<0)continue;
            const Vec3 wa=editPointWorld(obj,a),wb=editPointWorld(obj,b),wc=editPointWorld(obj,c);
            const PickTriangle tri{ax,ay,bx,by,cx,cy,cameraDepth(wa),cameraDepth(wb),cameraDepth(wc)};
            const double minX=std::min({double(ax),double(bx),double(cx)}),maxX=std::max({double(ax),double(bx),double(cx)});
            const double minY=std::min({double(ay),double(by),double(cy)}),maxY=std::max({double(ay),double(by),double(cy)});
            if(maxX<viewportX||minX>viewportX+width||maxY<viewportY||minY>viewportY+height)continue;
            const int c0=std::clamp(int(std::floor((minX-viewportX)/pickCellSize)),0,pickCols-1);
            const int c1=std::clamp(int(std::floor((maxX-viewportX)/pickCellSize)),0,pickCols-1);
            const int r0=std::clamp(int(std::floor((minY-viewportY)/pickCellSize)),0,pickRows-1);
            const int r1=std::clamp(int(std::floor((maxY-viewportY)/pickCellSize)),0,pickRows-1);
            for(int row=r0;row<=r1;++row)for(int col=c0;col<=c1;++col)
                pickBins[size_t(row*pickCols+col)].push_back(tri);
        }
    }
    auto occludedAt=[&](double px,double py,double componentDepth) {
        const int col=int(std::floor((px-viewportX)/pickCellSize));
        const int row=int(std::floor((py-viewportY)/pickCellSize));
        if(col<0||col>=pickCols||row<0||row>=pickRows)return false;
        for(const auto& tri:pickBins[size_t(row*pickCols+col)]) {
            const double den=(tri.by-tri.cy)*(tri.ax-tri.cx)+(tri.cx-tri.bx)*(tri.ay-tri.cy);
            if(std::abs(den)<1e-9)continue;
            const double u=((tri.by-tri.cy)*(px-tri.cx)+(tri.cx-tri.bx)*(py-tri.cy))/den;
            const double v=((tri.cy-tri.ay)*(px-tri.cx)+(tri.ax-tri.cx)*(py-tri.cy))/den;
            const double w=1.0-u-v;
            if(u<-1e-5||v<-1e-5||w<-1e-5)continue;
            if(tri.da>=-0.0001||tri.db>=-0.0001||tri.dc>=-0.0001)continue;
            const double inverseDepth=u/(-tri.da)+v/(-tri.db)+w/(-tri.dc);
            if(inverseDepth<=0.0)continue;
            if(-1.0/inverseDepth>componentDepth+0.002)return true;
        }
        return false;
    };
    double bestPixel=editSelectionMode==EditSelectionMode::Vertex?14.0*14.0:12.0*12.0;
    double bestDepth=-std::numeric_limits<double>::infinity();
    int hit=-1;
    if(editSelectionMode==EditSelectionMode::Vertex) {
        for(size_t i=0;i<topo.vertices.size();++i) {
            float sx,sy;projectEditPoint(obj,topo.vertices[i],sx,sy,width,height);
            const double dx=x-sx,dy=y-sy,d=dx*dx+dy*dy;
            const double depth=cameraDepth(editPointWorld(obj,topo.vertices[i]));
            if(sx>=0&&!occludedAt(sx,sy,depth)&&(d<bestPixel-1e-5||(std::abs(d-bestPixel)<1e-5&&depth>bestDepth))) {
                bestPixel=d;bestDepth=depth;hit=int(i);
            }
        }
    } else if(editSelectionMode==EditSelectionMode::Edge) {
        for(size_t i=0;i<topo.edges.size();++i) {
            const auto& edge=topo.edges[i];
            const Vec3& va=topo.vertices[size_t(edge.a)];const Vec3& vb=topo.vertices[size_t(edge.b)];
            float ax,ay,bx,by;projectEditPoint(obj,va,ax,ay,width,height);
            projectEditPoint(obj,vb,bx,by,width,height);
            const double vx=bx-ax,vy=by-ay,len=vx*vx+vy*vy;
            const double t=len>0?std::clamp(((x-ax)*vx+(y-ay)*vy)/len,0.0,1.0):0.0;
            const double dx=x-(ax+t*vx),dy=y-(ay+t*vy),d=dx*dx+dy*dy;
            const Vec3 wa=editPointWorld(obj,va),wb=editPointWorld(obj,vb);
            const double depthA=cameraDepth(wa),depthB=cameraDepth(wb);
            const double inverseEdgeDepth=(depthA<-0.0001&&depthB<-0.0001)?(1.0-t)/(-depthA)+t/(-depthB):0.0;
            const double depth=inverseEdgeDepth>0.0?-1.0/inverseEdgeDepth:std::min(depthA,depthB);
            if(ax>=0&&bx>=0&&!occludedAt(ax+t*vx,ay+t*vy,depth)&&(d<bestPixel-1e-5||(std::abs(d-bestPixel)<1e-5&&depth>bestDepth))) {
                bestPixel=d;bestDepth=depth;hit=int(i);
            }
        }
    } else {
        for(size_t i=0;i<topo.faces.size();++i) {
            const auto& face=topo.faces[i];
            std::vector<std::array<double,2>> projected;projected.reserve(face.vertices.size());
            std::vector<double> depths;depths.reserve(face.vertices.size());
            bool visible=true;
            for(int index:face.vertices) {
                const Vec3& p=topo.vertices[size_t(index)];
                float sx,sy;projectEditPoint(obj,p,sx,sy,width,height);
                if(sx<0){visible=false;break;}
                projected.push_back({double(sx),double(sy)});
                depths.push_back(cameraDepth(editPointWorld(obj,p)));
            }
            if(visible&&pointInProjectedPolygon(x,y,projected)) {
                double faceDepth=-std::numeric_limits<double>::infinity();
                // Use the clicked point's perspective-correct depth, not the
                // face centroid: large or tilted faces can overlap in screen space.
                for(size_t j=1;j+1<projected.size();++j) {
                    const auto& a=projected[0];const auto& b=projected[j];const auto& c=projected[j+1];
                    const double den=(b[1]-c[1])*(a[0]-c[0])+(c[0]-b[0])*(a[1]-c[1]);
                    if(std::abs(den)<1e-9)continue;
                    const double u=((b[1]-c[1])*(x-c[0])+(c[0]-b[0])*(y-c[1]))/den;
                    const double v=((c[1]-a[1])*(x-c[0])+(a[0]-c[0])*(y-c[1]))/den;
                    const double w=1.0-u-v;
                    if(u<-1e-5||v<-1e-5||w<-1e-5)continue;
                    const double da=depths[0],db=depths[j],dc=depths[j+1];
                    if(da>=-0.0001||db>=-0.0001||dc>=-0.0001)continue;
                    const double inverseDepth=u/(-da)+v/(-db)+w/(-dc);
                    if(inverseDepth>0.0)faceDepth=std::max(faceDepth,-1.0/inverseDepth);
                }
                if(std::isfinite(faceDepth)&&!occludedAt(x,y,faceDepth)&&faceDepth>bestDepth) {
                    bestDepth=faceDepth;hit=int(i);
                }
            }
        }
    }
    editSelection=hit;return hit>=0;
}

void drawSelectionModeIcon(float cx,float cy,int mode,bool active) {
    const float goldR=1.0f,goldG=.72f,goldB=.20f;
    const float idle=.72f;
    glColor3f(active?goldR:idle,active?goldG:idle,active?goldB:idle);
    if(mode==0) {
        glPointSize(active?10.0f:8.0f);glBegin(GL_POINTS);glVertex2f(cx,cy);glEnd();
        glPointSize(1.0f);
    } else if(mode==1) {
        glLineWidth(active?3.0f:2.0f);glBegin(GL_LINES);
        glVertex2f(cx-10,cy+7);glVertex2f(cx+10,cy-7);glEnd();glLineWidth(1.0f);
    } else {
        glLineWidth(active?2.8f:1.8f);glBegin(GL_LINE_LOOP);
        glVertex2f(cx-10,cy-9);glVertex2f(cx+10,cy-9);
        glVertex2f(cx+10,cy+9);glVertex2f(cx-10,cy+9);
        glEnd();glLineWidth(1.0f);
    }
}
void drawSculptBrushIcon(float cx,float cy,SculptBrush brush,bool active) {
    const float r=active?1.0f:.72f,g=active?.72f:.76f,b=active?.18f:.82f;
    glColor3f(r,g,b);glLineWidth(active?2.2f:1.7f);
    if(brush==SculptBrush::Draw) {
        // Brush tip pressing into a sculpt surface, with a small raised stroke.
        glBegin(GL_LINES);
        glVertex2f(cx-8,cy+7);glVertex2f(cx-2,cy+1);
        glVertex2f(cx-2,cy+1);glVertex2f(cx+2,cy-5);
        glVertex2f(cx+2,cy-5);glVertex2f(cx+7,cy-8);
        glVertex2f(cx-9,cy+8);glVertex2f(cx+9,cy+8);
        glEnd();
        glBegin(GL_LINE_STRIP);glVertex2f(cx-7,cy+4);glVertex2f(cx-2,cy+1);glVertex2f(cx+2,cy+2);glVertex2f(cx+7,cy-2);glEnd();
    } else if(brush==SculptBrush::Smooth) {
        // Three gently converging contour lines represent surface smoothing.
        glBegin(GL_LINE_STRIP);glVertex2f(cx-9,cy-5);glVertex2f(cx-4,cy-2);glVertex2f(cx,cy-1);glVertex2f(cx+4,cy-2);glVertex2f(cx+9,cy-5);glEnd();
        glBegin(GL_LINE_STRIP);glVertex2f(cx-9,cy);glVertex2f(cx-4,cy+2);glVertex2f(cx,cy+3);glVertex2f(cx+4,cy+2);glVertex2f(cx+9,cy);glEnd();
        glBegin(GL_LINE_STRIP);glVertex2f(cx-7,cy+6);glVertex2f(cx-3,cy+7);glVertex2f(cx,cy+7);glVertex2f(cx+3,cy+7);glVertex2f(cx+7,cy+6);glEnd();
    } else if(brush==SculptBrush::Grab) {
        // Four-way hand-move glyph: a central point with outward arrows.
        glBegin(GL_LINES);
        glVertex2f(cx,cy);glVertex2f(cx,cy-9);
        glVertex2f(cx,cy-9);glVertex2f(cx-3,cy-5);glVertex2f(cx,cy-9);glVertex2f(cx+3,cy-5);
        glVertex2f(cx,cy);glVertex2f(cx,cy+9);
        glVertex2f(cx,cy+9);glVertex2f(cx-3,cy+5);glVertex2f(cx,cy+9);glVertex2f(cx+3,cy+5);
        glVertex2f(cx,cy);glVertex2f(cx-9,cy);
        glVertex2f(cx-9,cy);glVertex2f(cx-5,cy-3);glVertex2f(cx-9,cy);glVertex2f(cx-5,cy+3);
        glVertex2f(cx,cy);glVertex2f(cx+9,cy);
        glVertex2f(cx+9,cy);glVertex2f(cx+5,cy-3);glVertex2f(cx+9,cy);glVertex2f(cx+5,cy+3);
        glEnd();
    } else {
        // Inflate: a rounded surface profile with outward normal arrows.
        glBegin(GL_LINE_LOOP);
        for(int i=0;i<32;++i){float a=2*PI*float(i)/32;glVertex2f(cx+5.5f*std::cos(a),cy+5.5f*std::sin(a));}
        glEnd();
        glBegin(GL_LINES);
        glVertex2f(cx,cy-6);glVertex2f(cx,cy-11);
        glVertex2f(cx-2.5f,cy-8.5f);glVertex2f(cx,cy-11);glVertex2f(cx+2.5f,cy-8.5f);glVertex2f(cx,cy-11);
        glVertex2f(cx,cy+6);glVertex2f(cx,cy+11);
        glVertex2f(cx-2.5f,cy+8.5f);glVertex2f(cx,cy+11);glVertex2f(cx+2.5f,cy+8.5f);glVertex2f(cx,cy+11);
        glEnd();
    }
    glLineWidth(1.0f);
}
void drawUiIcon(float cx,float cy,int kind,bool active=false) {
    const float r=active?1.0f:.76f,g=active?.72f:.78f,b=active?.18f:.82f;
    glColor3f(r,g,b);glLineWidth(active?2.2f:1.7f);
    if(kind==0) { glBegin(GL_LINE_LOOP);glVertex2f(cx-8,cy+7);glVertex2f(cx+8,cy+7);glVertex2f(cx,cy-8);glEnd(); }
    else if(kind==1) { glBegin(GL_LINES);glVertex2f(cx-9,cy+7);glVertex2f(cx+9,cy-7);glEnd();glPointSize(5);glBegin(GL_POINTS);glVertex2f(cx-9,cy+7);glVertex2f(cx+9,cy-7);glEnd(); }
    else if(kind==2) { glBegin(GL_LINE_LOOP);glVertex2f(cx-8,cy-7);glVertex2f(cx+8,cy-7);glVertex2f(cx+8,cy+7);glVertex2f(cx-8,cy+7);glEnd(); }
    else if(kind==3) { glBegin(GL_LINES);glVertex2f(cx-8,cy);glVertex2f(cx+8,cy);glVertex2f(cx,cy-8);glVertex2f(cx,cy+8);glEnd(); }
    else if(kind==4) { glBegin(GL_LINE_LOOP);for(int i=0;i<24;++i){float a=2*PI*i/24;glVertex2f(cx+8*std::cos(a),cy+8*std::sin(a));}glEnd(); }
    else if(kind==5) { glBegin(GL_LINE_LOOP);glVertex2f(cx-8,cy-6);glVertex2f(cx,cy-10);glVertex2f(cx+8,cy-6);glVertex2f(cx+8,cy+5);glVertex2f(cx,cy+10);glVertex2f(cx-8,cy+5);glEnd(); }
    else if(kind==6) { glBegin(GL_LINES);glVertex2f(cx-8,cy+8);glVertex2f(cx+8,cy-8);glVertex2f(cx-8,cy-8);glVertex2f(cx+8,cy+8);glEnd(); }
    else if(kind==7) { glBegin(GL_LINE_LOOP);glVertex2f(cx-8,cy+8);glVertex2f(cx+8,cy+8);glVertex2f(cx+8,cy-8);glVertex2f(cx-8,cy-8);glEnd();glBegin(GL_LINES);glVertex2f(cx-5,cy+5);glVertex2f(cx+5,cy-5);glEnd(); }
    else if(kind==8) { glBegin(GL_LINE_LOOP);glVertex2f(cx,cy-9);glVertex2f(cx+8,cy+7);glVertex2f(cx-8,cy+7);glEnd(); }
    else if(kind==9) { glBegin(GL_LINE_LOOP);for(int i=0;i<32;++i){float a=2*PI*i/32;glVertex2f(cx+7*std::cos(a),cy+7*std::sin(a));}glEnd(); }
    else if(kind==10) { glBegin(GL_LINES);glVertex2f(cx-8,cy-7);glVertex2f(cx+8,cy+7);glVertex2f(cx-8,cy+7);glVertex2f(cx+8,cy-7);glEnd(); }
    else { glBegin(GL_LINE_LOOP);glVertex2f(cx-8,cy-8);glVertex2f(cx+8,cy-8);glVertex2f(cx+8,cy+8);glVertex2f(cx-8,cy+8);glEnd();glBegin(GL_LINES);glVertex2f(cx-8,cy);glVertex2f(cx+8,cy);glVertex2f(cx,cy-8);glVertex2f(cx,cy+8);glEnd(); }
    glLineWidth(1.0f);
}
void drawBrandCube(float cx,float cy) {
    glColor3f(1.0f,.70f,.12f);glLineWidth(2.0f);
    glBegin(GL_LINES);
    glVertex2f(cx,cy-14);glVertex2f(cx+13,cy-7);glVertex2f(cx+13,cy-7);glVertex2f(cx+13,cy+8);
    glVertex2f(cx+13,cy+8);glVertex2f(cx,cy+15);glVertex2f(cx,cy+15);glVertex2f(cx-13,cy+8);
    glVertex2f(cx-13,cy+8);glVertex2f(cx-13,cy-7);glVertex2f(cx-13,cy-7);glVertex2f(cx,cy-14);
    glVertex2f(cx,cy-14);glVertex2f(cx,cy+1);glVertex2f(cx,cy+1);glVertex2f(cx+13,cy-7);
    glVertex2f(cx,cy+1);glVertex2f(cx-13,cy-7);glEnd();glLineWidth(1.0f);
}
void drawViewportHeader(int width,int height) {
    glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();glOrtho(0,width,height,0,-1,1);
    glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();glDisable(GL_DEPTH_TEST);
    // App identity strip, matching the supplied Blender-inspired reference.
    rect(0,0,float(width),43,.018f,.019f,.021f);
    drawBrandCube(35,21);
    drawText(68,15,"NWRAS IMATOR MODELING APP",1.85f,1.0f,.72f,.18f);
    rect(0,43,float(width),1,.17f,.15f,.10f);
    rect(0,44,float(width),42,.030f,.032f,.035f);
    drawText(24,58,"FILE",1.42f,.88f,.89f,.90f);
    drawText(96,58,"EDIT",1.42f,.88f,.89f,.90f);
    drawText(171,58,"VIEW",1.42f,.88f,.89f,.90f);
    drawText(249,58,"SELECT",1.42f,.88f,.89f,.90f);
    drawText(339,58,"MESH",1.42f,.88f,.89f,.90f);
    drawText(419,58,"TOOLS",1.42f,.88f,.89f,.90f);
    drawText(501,58,"MODIFIERS",1.42f,.88f,.89f,.90f);
    drawText(620,58,"RENDER",1.42f,.88f,.89f,.90f);
    drawText(718,58,"HELP",1.42f,.88f,.89f,.90f);
    rect(0,86,float(width),54,.052f,.054f,.057f);
    rect(0,139,float(width),1,.18f,.15f,.09f);
    // Compact Blender-style mode selector with a contextual dropdown.
    rect(17,92,224,42,.16f,.125f,.045f);rect(19,94,220,38,.065f,.068f,.072f);
    drawBrandCube(39,113);
    drawText(63,107,appModeLabel(appMode),1.18f,.94f,.90f,.78f);
    drawText(218,106,modeDropdownOpen?"^":"V",1.25f,1.0f,.75f,.18f);
    if(modeDropdownOpen) {
        const char* modes[6]={"OBJECT MODE","EDIT MODE","SCULPT MODE","WEIGHT PAINT","TEXTURE PAINT","VERTEX PAINT"};
        for(int i=0;i<6;++i) {
            const float y=139.0f+float(i)*31.0f;
            rect(17,y,224,30,.055f,.057f,.061f);
            if(appMode==static_cast<AppMode>(i))rect(19,y+2,220,26,.25f,.17f,.045f);
            drawText(31,y+10,modes[i],1.10f,appMode==static_cast<AppMode>(i)?1.0f:.84f,
                     appMode==static_cast<AppMode>(i)?.82f:.86f,appMode==static_cast<AppMode>(i)?.35f:.88f);
        }
    }
    if(appMode==AppMode::Edit) {
        for(int i=0;i<3;++i) {
            float x=250.0f+float(i)*43.0f;
            bool active=(i==0&&editSelectionMode==EditSelectionMode::Vertex)||
                        (i==1&&editSelectionMode==EditSelectionMode::Edge)||
                        (i==2&&editSelectionMode==EditSelectionMode::Face);
            rect(x,92,38,42,active?.22f:.075f,active?.155f:.080f,active?.045f:.09f);
            drawSelectionModeIcon(x+19,113,i,active);
        }
    }
    const int objectHeader[8]={3,4,5,10,6,8,1,11};
    const int editHeader[8]={0,1,2,7,8,9,10,11};
    const int sculptHeader[8]={0,4,9,8,2,7,10,1};
    const int weightHeader[8]={0,1,4,9,8,7,10,11};
    const int textureHeader[8]={0,1,8,9,4,7,10,11};
    const int vertexHeader[8]={0,1,8,9,4,7,10,11};
    const int* headerTools=objectHeader;
    if(appMode==AppMode::Edit)headerTools=editHeader;
    else if(appMode==AppMode::Sculpt)headerTools=sculptHeader;
    else if(appMode==AppMode::WeightPaint)headerTools=weightHeader;
    else if(appMode==AppMode::TexturePaint)headerTools=textureHeader;
    else if(appMode==AppMode::VertexPaint)headerTools=vertexHeader;
    const int headerCount=appMode==AppMode::Object?8:8;
    const float headerStart=appMode==AppMode::Edit?390.0f:270.0f;
    for(int i=0;i<headerCount;++i) {
        float x=headerStart+float(i)*47.0f;
        if(x+39>float(width)-285.0f)break;
        rect(x,92,39,42,.075f,.078f,.082f);
        drawUiIcon(x+19.5f,113,headerTools[i],false);
    }
    if(appMode==AppMode::Sculpt||appMode==AppMode::WeightPaint||
       appMode==AppMode::TexturePaint||appMode==AppMode::VertexPaint) {
        const char* controls=appMode==AppMode::Sculpt?"RADIUS  STRENGTH  FALLOFF  SYMMETRY":
            appMode==AppMode::WeightPaint?"RADIUS  STRENGTH  WEIGHT  BLEND":
            appMode==AppMode::TexturePaint?"RADIUS  STRENGTH  COLOR  TEXTURE":
            "RADIUS  STRENGTH  COLOR  BLEND";
        drawText(headerStart+8,127,controls,.72f,.72f,.74f,.76f);
    }
    // View controls on the right of the toolbar (visual controls).
    float right=float(width)-285.0f;
    for(int i=0;i<5;++i) {
        rect(right+float(i)*48,92,40,42,.075f,.078f,.082f);
        drawUiIcon(right+20+float(i)*48,113,(i+4)%12,false);
    }
    drawText(viewportX+20,viewportY+20,appModeLabel(appMode),1.35f,.84f,.85f,.86f);
    drawText(viewportX+20,viewportY+42,"USER PERSPECTIVE",1.15f,.66f,.68f,.70f);
    if(appMode==AppMode::Sculpt&&sculptCursorX>=viewportX&&sculptCursorX<=viewportX+viewportWidth&&
       sculptCursorY>=viewportY&&sculptCursorY<=viewportY+viewportHeight) {
        glColor3f(1.0f,.76f,.20f);glLineWidth(1.4f);glBegin(GL_LINE_LOOP);
        for(int i=0;i<48;++i){float a=2*PI*float(i)/48;glVertex2d(sculptCursorX+sculptBrushRadius*std::cos(a),sculptCursorY+sculptBrushRadius*std::sin(a));}
        glEnd();glLineWidth(1.0f);
    }
    if(knifeDrawing) {
        glColor3f(1.0f,.72f,.12f);glLineWidth(2.5f);glBegin(GL_LINES);
        glVertex2d(knifeStartX,knifeStartY);glVertex2d(knifeEndX,knifeEndY);glEnd();
        rect(viewportX+220,viewportY+5,196,28,.12f,.095f,.035f);
        drawText(viewportX+231,viewportY+14,"KNIFE DRAW",1.15f,.98f,.78f,.28f);
    }
    if(bevelModal||loopCutModal) {
        rect(viewportX+220,viewportY+5,196,28,.12f,.095f,.035f);
        drawText(viewportX+231,viewportY+14,bevelModal?"BEVEL SEGMENTS":"LOOP CUTS",1.12f,.98f,.78f,.28f);
        drawText(viewportX+365,viewportY+14,std::to_string(bevelModal?bevelSegments:loopCutCount),1.35f,1.0f,.90f,.48f);
        drawText(viewportX+220,viewportY+39,"SCROLL  ENTER  ESC",.92f,.78f,.79f,.80f);
    }
    glEnable(GL_DEPTH_TEST);glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GL_MODELVIEW);
}
void drawToolShelf(int width,int height) {
    glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();glOrtho(0,width,height,0,-1,1);
    glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();glDisable(GL_DEPTH_TEST);
    rect(8,viewportY,77,float(height)-viewportY-55,.032f,.034f,.037f);
    const int objectTools[11]={0,7,3,4,5,10,6,8,1,11,9};
    const int editTools[11]={0,1,7,3,4,5,8,10,6,9,11};
    const SculptBrush sculptTools[4]={SculptBrush::Draw,SculptBrush::Smooth,SculptBrush::Grab,SculptBrush::Inflate};
    const int weightTools[8]={0,1,4,9,8,7,10,11};
    const int textureTools[8]={0,1,8,9,4,7,10,11};
    const int vertexTools[8]={0,1,8,9,4,7,10,11};
    const int* kinds=objectTools;int count=11;
    if(appMode==AppMode::Edit)kinds=editTools;
    else if(appMode==AppMode::Sculpt)count=4;
    else if(appMode==AppMode::WeightPaint){kinds=weightTools;count=8;}
    else if(appMode==AppMode::TexturePaint){kinds=textureTools;count=8;}
    else if(appMode==AppMode::VertexPaint){kinds=vertexTools;count=8;}
    for(int i=0;i<count;++i) {
        float y=float(viewportY)+12.0f+float(i)*54.0f;
        bool active=appMode==AppMode::Object&&
            ((i==2&&activeTool==TransformTool::Move)||(i==3&&activeTool==TransformTool::Rotate)||(i==4&&activeTool==TransformTool::Scale));
        if(appMode==AppMode::Sculpt) {
            const SculptBrush brush=sculptTools[i];
            active=(activeSculptBrush==brush);
            rect(15,y,63,46,active?.22f:.065f,active?.15f:.073f,active?.04f:.085f);
            drawSculptBrushIcon(46.5f,y+16,brush,active);
            const char* brushName=brush==SculptBrush::Draw?"DRAW":brush==SculptBrush::Smooth?"SMOOTH":brush==SculptBrush::Grab?"GRAB":"INFLATE";
            drawText(25,y+29,brushName,.82f,
                     active?1.0f:.70f,active?.78f:.73f,active?.30f:.76f);
        } else {
            rect(15,y,63,46,active?.22f:.065f,active?.15f:.073f,active?.04f:.085f);
            drawUiIcon(46.5f,y+20,kinds[i],active);
            if(appMode==AppMode::Object&&i>=2&&i<=4) {
                const char* toolName=i==2?"MOVE":i==3?"ROTATE":"SCALE";
                drawText(25,y+34,toolName,.78f,active?1.0f:.72f,active?.78f:.74f,active?.30f:.78f);
            }
        }
    }
    glEnable(GL_DEPTH_TEST);glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GL_MODELVIEW);
}
bool selectToolShelfAt(double x,double y) {
    if(x<15.0||x>78.0||appMode!=AppMode::Object)return false;
    const float firstY=float(viewportY)+12.0f;
    const int index=int((y-firstY)/54.0f);
    if(index<2||index>4)return false;
    const float top=firstY+float(index)*54.0f;
    if(y<top||y>top+46.0f)return false;
    activeTool=index==2?TransformTool::Move:
               index==3?TransformTool::Rotate:TransformTool::Scale;
    return true;
}
bool selectSculptBrushAt(double x,double y) {
    if(appMode!=AppMode::Sculpt||x<15||x>78)return false;
    const float firstY=float(viewportY)+12.0f;
    for(int i=0;i<4;++i) {
        const float top=firstY+float(i)*54.0f;
        if(y>=top&&y<=top+46.0f) {
            activeSculptBrush=static_cast<SculptBrush>(i);
            const char* names[4]={"Draw","Smooth","Grab","Inflate"};
            std::cout<<"Sculpt brush: "<<names[i]<<" (UI selection only)\\n";
            return true;
        }
    }
    return false;
}
bool selectEditModeAt(double x,double y,int) {
    if(y>=92&&y<=134&&x>=17&&x<=241){modeDropdownOpen=!modeDropdownOpen;return true;}
    if(modeDropdownOpen&&x>=17&&x<=241&&y>=139&&y<325) {
        const int index=std::clamp(int((y-139.0)/31.0),0,5);
        setAppMode(static_cast<AppMode>(index));return true;
    }
    if(appMode==AppMode::Edit&&y>=92&&y<=134&&x>=250&&x<=374) {
        const int index=int((x-250.0)/43.0);
        if(index>=0&&index<=2) {
            editSelectionMode=index==0?EditSelectionMode::Vertex:index==1?EditSelectionMode::Edge:EditSelectionMode::Face;
            editSelection=-1;return true;
        }
    }
    if(modeDropdownOpen){modeDropdownOpen=false;return true;}
    return false;
}
void drawBrandFooter(int width,int height) {
    glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();glOrtho(0,width,height,0,-1,1);
    glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();glDisable(GL_DEPTH_TEST);
    const float y=float(height)-43.0f;
    rect(0,y,float(width),43,.020f,.022f,.024f);
    rect(0,y,float(width),1.2f,.62f,.42f,.09f);
    rect(0,y+2,float(width),1,.20f,.13f,.035f);
    drawBrandCube(36,y+21);
    drawText(80,y+15,"NWRAS IMATOR",1.55f,1.0f,.75f,.18f);
    // Reference-style viewport statistics on the right.
    int verts=0,edges=0,faces=0;
    if(selected>=0&&selected<int(objects.size())) {
        const auto& o=objects[size_t(selected)];const auto topo=buildEditTopology(o);
        verts=int(topo.vertices.size());edges=int(topo.edges.size());faces=int(topo.faces.size());
    }
    std::string stats="VERTS:"+std::to_string(verts)+"  |  EDGES:"+std::to_string(edges)+
        "  |  FACES:"+std::to_string(faces)+"  |  OBJECTS:"+std::to_string(objects.size())+"/"+std::to_string(objects.size());
    drawText(float(width)-410,y+15,stats,1.08f,.78f,.79f,.81f);
    rect(float(width)-45,y+8,30,27,.065f,.068f,.072f);
    glColor3f(.78f,.80f,.82f);glLineWidth(1.5f);glBegin(GL_LINES);
    glVertex2f(float(width)-30,y+14);glVertex2f(float(width)-30,y+29);
    glVertex2f(float(width)-37.5f,y+21.5f);glVertex2f(float(width)-22.5f,y+21.5f);glEnd();
    rect(float(width)*.43f,y+1,float(width)*.13f,1.4f,.98f,.65f,.10f);
    glEnable(GL_DEPTH_TEST);glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GL_MODELVIEW);
}
void drawOutliner(int width,int height) {
    const float panelW=380.0f,left=float(width)-panelW;
    const float outTop=viewportY;
    const float outH=std::max(184.0f,float(height)*.220f);
    const float transformTop=outTop+outH+7.0f;
    const float transformH=std::max(315.0f,float(height)*.385f);
    const float propTop=transformTop+transformH+7.0f;
    const float propH=std::max(130.0f,float(height)-43.0f-propTop);
    glMatrixMode(GL_PROJECTION);glPushMatrix();glLoadIdentity();glOrtho(0,width,height,0,-1,1);
    glMatrixMode(GL_MODELVIEW);glPushMatrix();glLoadIdentity();glDisable(GL_DEPTH_TEST);
    rect(left,outTop,panelW,float(height)-outTop-43,.035f,.037f,.040f);
    rect(left,outTop,panelW,outH,.047f,.049f,.052f);
    rect(left,outTop,panelW,35,.075f,.078f,.082f);
    drawUiIcon(left+20,outTop+17,5,true);
    drawText(left+45,outTop+12,"OUTLINER",1.5f,.88f,.89f,.90f);
    drawText(left+panelW-27,outTop+12,"X",1.25f,.72f,.73f,.75f);
    rect(left+10,outTop+43,panelW-20,25,.065f,.068f,.071f);
    drawText(left+20,outTop+51,"SEARCH",1.0f,.56f,.58f,.60f);
    drawUiIcon(left+panelW-90,outTop+55,4,false);
    drawUiIcon(left+panelW-58,outTop+55,6,false);
    drawUiIcon(left+panelW-27,outTop+55,9,false);
    drawText(left+20,outTop+86,"v",1.2f,.82f,.83f,.84f);
    drawUiIcon(left+42,outTop+84,2,false);
    drawText(left+59,outTop+79,"SCENE COLLECTION",1.14f,.78f,.80f,.82f);
    drawText(left+43,outTop+108,"v",1.2f,.82f,.83f,.84f);
    drawUiIcon(left+64,outTop+106,2,false);
    drawText(left+81,outTop+101,"COLLECTION",1.14f,.82f,.84f,.86f);
    for(size_t i=0;i<objects.size();++i) {
        float rowY=outTop+119.0f+float(i)*23.0f;
        if(rowY+21>outTop+outH-5)break;
        if(int(i)==selected)rect(left+8,rowY,panelW-16,22,.34f,.235f,.035f);
        drawUiIcon(left+104,rowY+11,5,int(i)==selected);
        drawText(left+124,rowY+7,objects[i].name,1.14f,
                 int(i)==selected?1.0f:.82f,int(i)==selected?.90f:.84f,int(i)==selected?.60f:.86f);
        drawUiIcon(left+panelW-54,rowY+11,4,false);
        drawUiIcon(left+panelW-25,rowY+11,9,false);
    }
    // Transform panel with Blender-like property tabs on the left.
    rect(left,transformTop,panelW,transformH,.047f,.049f,.052f);
    rect(left,transformTop,panelW,35,.075f,.078f,.082f);
    rect(left+3,transformTop+3,39,29,.19f,.145f,.045f);
    drawUiIcon(left+22,transformTop+17,5,true);
    drawText(left+58,transformTop+12,"TRANSFORM",1.48f,.91f,.92f,.93f);
    rect(left+3,transformTop+40,39,transformH-45,.035f,.037f,.040f);
    for(int i=0;i<7;++i)drawUiIcon(left+22,transformTop+59+float(i)*39,i==0?5:i+2,i==0);
    const float tx=left+55.0f,valueX=left+235.0f;
    if(appMode==AppMode::Object) {
        drawText(tx,transformTop+56,"LOCATION:",1.12f,.78f,.80f,.82f);
        if(selected>=0&&selected<int(objects.size())) {
            const auto& o=objects[size_t(selected)];
            const float vals[3]={o.position.x,o.position.y,o.position.z};
            for(int i=0;i<3;++i) {
                float yy=transformTop+77+float(i)*27;
                rect(tx+24,yy-4,220,23,.070f,.073f,.077f);
                drawText(tx+35,yy,std::string(1,"XYZ"[i]),1.12f,.84f,.85f,.87f);
                drawText(valueX,yy,std::to_string(vals[i]),1.12f,.94f,.95f,.96f);
                drawText(left+panelW-25,yy,"L",.95f,.62f,.64f,.66f);
            }
            drawText(tx,transformTop+157,"ROTATION:",1.12f,.78f,.80f,.82f);
            for(int i=0;i<3;++i) {
                float yy=transformTop+178+float(i)*25;
                rect(tx+24,yy-4,220,23,.070f,.073f,.077f);
                drawText(tx+35,yy,std::string(1,"XYZ"[i]),1.12f,.84f,.85f,.87f);
                float v=i==1?o.rotationY:0.0f;
                drawText(valueX,yy,std::to_string(v),1.12f,.94f,.95f,.96f);
                drawText(left+panelW-25,yy,"L",.95f,.62f,.64f,.66f);
            }
            drawText(tx,transformTop+260,"SCALE:",1.12f,.78f,.80f,.82f);
            for(int i=0;i<3;++i) {
                float yy=transformTop+281+float(i)*25;
                rect(tx+24,yy-4,220,23,.070f,.073f,.077f);
                drawText(tx+35,yy,std::string(1,"XYZ"[i]),1.12f,.84f,.85f,.87f);
                drawText(valueX,yy,std::to_string(o.scale),1.12f,.94f,.95f,.96f);
                drawText(left+panelW-25,yy,"L",.95f,.62f,.64f,.66f);
            }
        }
    } else if(appMode==AppMode::Edit) {
        drawText(tx,transformTop+56,"MESH SELECTION",1.12f,.96f,.76f,.28f);
        const auto topo=selected>=0&&selected<int(objects.size())?buildEditTopology(objects[size_t(selected)]):EditTopology{};
        drawText(tx,transformTop+88,"VERTICES: "+std::to_string(topo.vertices.size()),1.05f,.84f,.86f,.88f);
        drawText(tx,transformTop+118,"EDGES: "+std::to_string(topo.edges.size()),1.05f,.84f,.86f,.88f);
        drawText(tx,transformTop+148,"FACES: "+std::to_string(topo.faces.size()),1.05f,.84f,.86f,.88f);
        drawText(tx,transformTop+195,"SELECTION MODE",1.08f,.96f,.76f,.28f);
        drawText(tx,transformTop+224,editSelectionMode==EditSelectionMode::Vertex?"VERTEX":
            editSelectionMode==EditSelectionMode::Edge?"EDGE":"FACE",1.18f,.90f,.91f,.93f);
        drawText(tx,transformTop+274,"EXTRUDE  INSET  BEVEL  LOOP CUT",.86f,.70f,.72f,.74f);
    } else if(appMode==AppMode::Sculpt) {
        drawText(tx,transformTop+56,"BRUSH SETTINGS",1.12f,.96f,.76f,.28f);
        drawText(tx,transformTop+88,"RADIUS: "+std::to_string(int(sculptBrushRadius))+" PX",1.05f,.84f,.86f,.88f);
        drawText(tx,transformTop+116,"STRENGTH: "+std::to_string(sculptBrushStrength),1.05f,.84f,.86f,.88f);
        drawText(tx,transformTop+150,"[ ]  RADIUS",1.0f,.70f,.72f,.74f);
        drawText(tx,transformTop+176,", .  STRENGTH",1.0f,.70f,.72f,.74f);
        drawText(tx,transformTop+220,"FALLOFF: SMOOTH",.96f,.79f,.81f,.83f);
        drawText(tx,transformTop+250,"DRAW / INFLATE: NORMALS",.90f,.70f,.72f,.74f);
        drawText(tx,transformTop+280,"SMOOTH: LAPLACIAN",.92f,.70f,.72f,.74f);
        drawText(tx,transformTop+310,"GRAB: SCREEN PLANE",.92f,.70f,.72f,.74f);
    } else if(appMode==AppMode::WeightPaint) {
        drawText(tx,transformTop+56,"WEIGHT PAINT",1.12f,.96f,.76f,.28f);
        const char* rows[5]={"BRUSH RADIUS","STRENGTH","WEIGHT","BLEND MODE","VERTEX GROUP"};
        for(int i=0;i<5;++i) {
            float yy=transformTop+82+float(i)*39;
            drawText(tx,yy,rows[i],.94f,.79f,.81f,.83f);
            rect(tx+125,yy-5,165,22,.070f,.073f,.077f);
            drawText(tx+139,yy+1,i==0?"50 PX":i==1?"1.000":i==2?"1.000":i==3?"MIX":"NO GROUP",.90f,.92f,.93f,.94f);
        }
        drawText(tx,transformTop+286,"WEIGHT TOOLS  |  NORMALIZE",.88f,.94f,.75f,.28f);
    } else if(appMode==AppMode::TexturePaint) {
        drawText(tx,transformTop+56,"TEXTURE PAINT",1.12f,.96f,.76f,.28f);
        const char* rows[5]={"BRUSH RADIUS","STRENGTH","COLOR","BLEND MODE","ACTIVE IMAGE"};
        for(int i=0;i<5;++i) {
            float yy=transformTop+82+float(i)*39;
            drawText(tx,yy,rows[i],.94f,.79f,.81f,.83f);
            rect(tx+125,yy-5,165,22,.070f,.073f,.077f);
            drawText(tx+139,yy+1,i==0?"64 PX":i==1?"1.000":i==2?"COLOR":i==3?"MIX":"NONE",.90f,.92f,.93f,.94f);
        }
        drawText(tx,transformTop+286,"TEXTURE SLOTS  |  UV MAP",.90f,.94f,.75f,.28f);
    } else {
        drawText(tx,transformTop+56,"VERTEX PAINT",1.12f,.96f,.76f,.28f);
        const char* rows[5]={"BRUSH RADIUS","STRENGTH","COLOR","BLEND MODE","COLOR ATTRIBUTE"};
        for(int i=0;i<5;++i) {
            float yy=transformTop+82+float(i)*39;
            drawText(tx,yy,rows[i],.94f,.79f,.81f,.83f);
            rect(tx+125,yy-5,165,22,.070f,.073f,.077f);
            drawText(tx+139,yy+1,i==0?"64 PX":i==1?"1.000":i==2?"COLOR":i==3?"MIX":"NONE",.90f,.92f,.93f,.94f);
        }
        drawText(tx,transformTop+286,"COLOR ATTRIBUTES  |  MASK",.90f,.94f,.75f,.28f);
    }
    // Properties replaces the modifier-only panel; categories live in one tabbed area.
    rect(left,propTop,panelW,propH,.047f,.049f,.052f);
    rect(left,propTop,panelW,35,.075f,.078f,.082f);
    rect(left+3,propTop+3,39,29,.19f,.145f,.045f);
    drawUiIcon(left+22,propTop+17,5,true);
    drawText(left+58,propTop+12,"PROPERTIES",1.48f,.96f,.74f,.24f);
    rect(left+3,propTop+40,39,propH-44,.035f,.037f,.040f);
    const int tabIcons[6]={5,1,2,8,9,4};
    for(int i=0;i<6;++i)drawUiIcon(left+22,propTop+59+float(i)*31,tabIcons[i],i==0);
    if(!modifierPropertiesExpanded) {
        const char* categories[4]={
            appMode==AppMode::Sculpt?"BRUSH LIBRARY":appMode==AppMode::WeightPaint?"VERTEX GROUPS":
            appMode==AppMode::TexturePaint?"IMAGE SLOTS":appMode==AppMode::VertexPaint?"COLOR ATTRIBUTES":
            appMode==AppMode::Edit?"MESH DATA":"MODIFIERS",
            appMode==AppMode::Sculpt?"BRUSH TEXTURE":appMode==AppMode::WeightPaint?"WEIGHT TOOLS":
            appMode==AppMode::TexturePaint?"UV MAPS":appMode==AppMode::VertexPaint?"COLOR LAYERS":
            appMode==AppMode::Edit?"SELECTION":"MATERIAL",
            appMode==AppMode::Sculpt?"STROKE":appMode==AppMode::WeightPaint?"WEIGHT PAINT":
            appMode==AppMode::TexturePaint?"TEXTURE":appMode==AppMode::VertexPaint?"PALETTE":"TEXTURE",
            appMode==AppMode::Sculpt?"FALLOFF":appMode==AppMode::WeightPaint?"MIRROR":
            appMode==AppMode::TexturePaint?"STENCIL":appMode==AppMode::VertexPaint?"BLEND MODE":"WORLD"
        };
        for(int i=0;i<4;++i) {
            float rowY=propTop+44.0f+float(i)*23.0f;
            drawText(left+57,rowY+7,">",1.12f,.70f,.72f,.74f);
            drawText(left+79,rowY+7,categories[i],1.10f,.86f,.87f,.88f);
            drawUiIcon(left+220,rowY+7,i+1,false);
            drawUiIcon(left+panelW-22,rowY+7,3,false);
        }
    } else {
        drawText(left+57,propTop+52,appMode==AppMode::Sculpt?"<  BRUSH LIBRARY":
            appMode==AppMode::WeightPaint?"<  VERTEX GROUPS":
            appMode==AppMode::TexturePaint?"<  IMAGE SLOTS":
            appMode==AppMode::VertexPaint?"<  COLOR ATTRIBUTES":
            appMode==AppMode::Edit?"<  MESH DATA":"<  MODIFIERS",1.10f,.96f,.74f,.24f);
        if(appMode==AppMode::Object&&selected>=0&&selected<int(objects.size())) {
            const auto& o=objects[size_t(selected)];
            const float listTop=propTop+72.0f;
            for(size_t mi=0;mi<o.modifiers.size()&&mi<5;++mi) {
                const auto& mod=o.modifiers[mi];const float rowY=listTop+float(mi)*18.0f;
                if(rowY+16>propTop+propH-4)break;
                if(int(mi)==modifierSelection)rect(left+57,rowY-2,panelW-70,17,.20f,.145f,.045f);
                const std::string label=std::string(mod.enabled?"ON  ":"OFF ")+
                    (mod.type==ModifierType::Subdivision?"SUBDIVISION":
                     mod.type==ModifierType::Solidify?"SOLIDIFY":
                     mod.type==ModifierType::Mirror?"MIRROR X":"BEVEL");
                drawText(left+79,rowY+3,label,.98f,.82f,.84f,.86f);
                if(mod.type==ModifierType::Subdivision)drawText(left+panelW-105,rowY+3,"LVL "+std::to_string(mod.levels),.90f,.72f,.74f,.76f);
                else if(mod.type==ModifierType::Solidify)drawText(left+panelW-105,rowY+3,"TH "+std::to_string(mod.thickness),.90f,.72f,.74f,.76f);
                else if(mod.type==ModifierType::Bevel)drawText(left+panelW-105,rowY+3,"W "+std::to_string(mod.width),.90f,.72f,.74f,.76f);
            }
        } else {
            const char* entries[5]={
                appMode==AppMode::Sculpt?"DRAW  SMOOTH  CLAY  GRAB":
                appMode==AppMode::WeightPaint?"GROUP  1  GROUP  2":
                appMode==AppMode::TexturePaint?"BASE COLOR IMAGE  |  UV":
                appMode==AppMode::VertexPaint?"COLOR ATTRIBUTE  |  ACTIVE":
                "VERTEX  EDGE  FACE",
                appMode==AppMode::Sculpt?"CREASE  FLATTEN  PINCH":
                appMode==AppMode::WeightPaint?"ADD  SUBTRACT  BLUR":
                appMode==AppMode::TexturePaint?"IMAGE TEXTURE  |  STENCIL":
                appMode==AppMode::VertexPaint?"COLOR PICKER  |  BLEND":
                "EXTRUDE  INSET  BEVEL",
                "RADIUS  |  STRENGTH  |  FALLOFF",
                "SYMMETRY X  |  Y  |  Z",
                "ADVANCED SETTINGS"
            };
            for(int i=0;i<5;++i) {
                float yy=propTop+78+float(i)*22;
                if(yy+16>propTop+propH-3)break;
                drawText(left+70,yy,entries[i],.92f,.78f,.80f,.82f);
            }
        }
    }
    glEnable(GL_DEPTH_TEST);glPopMatrix();glMatrixMode(GL_PROJECTION);glPopMatrix();glMatrixMode(GL_MODELVIEW);
}
void selectAt(double x,double y,int width,int height) {
    const float panelLeft=float(width)-380.0f;
    if(x>=panelLeft) {
        const float outTop=viewportY;
        const float outH=std::max(184.0f,float(height)*.220f);
        const float transformTop=outTop+outH+7.0f;
        const float transformH=std::max(315.0f,float(height)*.385f);
        const float propTop=transformTop+transformH+7.0f;
        if(y>=outTop+119.0f&&y<outTop+outH-4.0f) {
            int row=int((y-(outTop+119.0f))/23.0f);
            if(row>=0&&row<int(objects.size())){selected=row;modifierSelection=-1;}
        } else if(y>=propTop+44.0f&&y<propTop+66.0f) {
            modifierPropertiesExpanded=!modifierPropertiesExpanded;
            modifierSelection=-1;
        } else if(modifierPropertiesExpanded&&y>=propTop+72.0f&&selected>=0&&selected<int(objects.size())) {
            int mi=int((y-(propTop+72.0f))/18.0f);
            const auto& stack=objects[size_t(selected)].modifiers;
            if(mi>=0&&mi<int(stack.size())&&mi<4)modifierSelection=mi;
        }
        return;
    }
    auto depthOf=[](const Vec3& p) {
        return nwras::view::toCameraSpace({yaw,pitch,distance},{p.x,p.y,p.z}).z;
    };
    auto insideTriangle=[](double px,double py,double ax,double ay,double bx,double by,double cx,double cy,double& u,double& v,double& w) {
        const double den=(by-cy)*(ax-cx)+(cx-bx)*(ay-cy);
        if(std::abs(den)<1e-9)return false;
        u=((by-cy)*(px-cx)+(cx-bx)*(py-cy))/den;
        v=((cy-ay)*(px-cx)+(ax-cx)*(py-cy))/den;
        w=1.0-u-v;
        return u>=-1e-6&&v>=-1e-6&&w>=-1e-6;
    };
    double nearestDepth=-std::numeric_limits<double>::infinity();int hit=-1;
    for(size_t oi=0;oi<objects.size();++oi) {
        const auto& obj=objects[oi];const auto& triangles=evaluatedMeshTriangles(obj);
        for(size_t ti=0;ti+2<triangles.size();ti+=3) {
            for(int mirrorPass=0;mirrorPass<(obj.mirrorX?2:1);++mirrorPass) {
                auto world=[&](Vec3 p) {if(mirrorPass)p.x=-p.x;return editPointWorld(obj,p);};
                const Vec3 a=world(triangles[ti]),b=world(triangles[ti+1]),c=world(triangles[ti+2]);
                float ax,ay,bx,by,cx,cy;projectObject(a,ax,ay,viewportWidth,viewportHeight);
                projectObject(b,bx,by,viewportWidth,viewportHeight);projectObject(c,cx,cy,viewportWidth,viewportHeight);
                if(ax<-100||bx<-100||cx<-100)continue;
                double u,v,w;
                if(!insideTriangle(x,y,ax,ay,bx,by,cx,cy,u,v,w))continue;
                const double depth=u*depthOf(a)+v*depthOf(b)+w*depthOf(c);
                if(depth>nearestDepth){nearestDepth=depth;hit=int(oi);}
            }
        }
    }
    selected=hit;
}
void framebufferSize(GLFWwindow*,int w,int h){glViewport(0,0,w,std::max(h,1));}
void mouseButton(GLFWwindow* w,int button,int action,int) {
    if(button!=GLFW_MOUSE_BUTTON_LEFT)return;
    if(action==GLFW_PRESS&&appMode==AppMode::Sculpt&&selected>=0&&selected<int(objects.size())) {
        glfwGetCursorPos(w,&lastX,&lastY);sculptCursorX=lastX;sculptCursorY=lastY;
        if(lastX>=viewportX&&lastX<=viewportX+viewportWidth&&lastY>=viewportY&&lastY<=viewportY+viewportHeight) {
            sculptStrokeActive=true;sculptStrokeLastX=lastX;sculptStrokeLastY=lastY;dragging=false;transformDragging=false;return;
        }
    }
    if(action==GLFW_RELEASE&&sculptStrokeActive){sculptStrokeActive=false;dragging=false;return;}
    if(action==GLFW_PRESS){
        glfwGetCursorPos(w,&lastX,&lastY);pressX=lastX;pressY=lastY;
        if(knifeDrawing){knifeStartX=knifeEndX=lastX;knifeStartY=knifeEndY=lastY;dragging=false;transformDragging=false;return;}
        int width,height;glfwGetFramebufferSize(w,&width,&height);
        int hit=editMode?0:gizmoHit(lastX,lastY,viewportWidth,viewportHeight);
        if(hit&&selected>=0&&selected<int(objects.size())) {
            transformDragging=true;transformAxis=hit;transformStartX=lastX;transformStartY=lastY;
            auto& obj=objects[size_t(selected)];transformStartPosition=obj.position;
            transformStartRotation=obj.rotationY;transformStartScale=obj.scale;dragging=false;
        } else {dragging=true;transformDragging=false;}
    }
    else if(action==GLFW_RELEASE) {
        if(knifeDrawing){
            double x,y;glfwGetCursorPos(w,&x,&y);knifeEndX=x;knifeEndY=y;
            if(selected>=0&&selected<int(objects.size())&&std::hypot(knifeEndX-knifeStartX,knifeEndY-knifeStartY)>12.0)
                std::cout<<(knifeCutFaceBetweenScreenPoints(objects[size_t(selected)],editSelection,knifeStartX,knifeStartY,knifeEndX,knifeEndY)?"Knife cut created.\\n":"Knife cut could not be applied; draw between two different face edges.\\n");
            knifeDrawing=false;dragging=false;return;
        }
        dragging=false;transformDragging=false;double x,y;glfwGetCursorPos(w,&x,&y);
        if(std::abs(x-pressX)<5&&std::abs(y-pressY)<5) {
            int width,height;glfwGetFramebufferSize(w,&width,&height);
            if(selectToolShelfAt(x,y)) { /* Object Mode tool selected from the shelf. */ }
            else if(selectSculptBrushAt(x,y)) { /* brush selection handled by the Sculpt shelf */ }
            else if(!selectEditModeAt(x,y,height)&&editMode) selectEditComponentAt(x,y,viewportWidth,viewportHeight);
            else if(!editMode&&appMode!=AppMode::Sculpt) selectAt(x,y,width,height);
            updateTitle(w);
        }
    }
}
void cursorMove(GLFWwindow* w,double x,double y) {
    sculptCursorX=x;sculptCursorY=y;
    if(sculptStrokeActive&&selected>=0&&selected<int(objects.size())) {
        if(x>=viewportX&&x<=viewportX+viewportWidth&&y>=viewportY&&y<=viewportY+viewportHeight)
            applySculptStroke(objects[size_t(selected)],x,y,x-sculptStrokeLastX,y-sculptStrokeLastY,
                              activeSculptBrush,sculptBrushRadius,sculptBrushStrength);
        sculptStrokeLastX=x;sculptStrokeLastY=y;return;
    }
    if(knifeDrawing){knifeEndX=x;knifeEndY=y;return;}
    if((extrudeModal||insetModal)&&selected>=0&&selected<int(objects.size())) {
        auto& obj=objects[size_t(selected)];
        const float delta=float(componentModalStartY-y)*0.01f;
        const int face=componentModalFace;
        rebuildMeshFromTopology(obj,componentModalStartTopology);
        int nextSelection=face;
        if(extrudeModal)extrudeSelectedFace(obj,nextSelection,std::clamp(0.5f+delta,-3.0f,3.0f));
        else insetSelectedFace(obj,nextSelection,std::clamp(0.25f+delta,0.01f,0.90f));
        editSelection=nextSelection;updateTitle(w);return;
    }
    if(editTransformModal&&selected>=0&&selected<int(objects.size())) {
        auto& obj=objects[size_t(selected)];
        EditTopology moved=editTransformStartTopology;
        const auto affected=selectedEditVertices(moved,editSelectionMode,editSelection);
        Vec3 pivot{0,0,0};
        for(int index:affected){const auto& p=editTransformStartTopology.vertices[size_t(index)];pivot.x+=p.x;pivot.y+=p.y;pivot.z+=p.z;}
        if(!affected.empty()){const float inv=1.0f/float(affected.size());pivot.x*=inv;pivot.y*=inv;pivot.z*=inv;}
        const float dx=float(x-editTransformStartX),dy=float(y-editTransformStartY);
        if(editTransformKind==EditTransformKind::Move) {
            const float selectionDepth=editSelectionViewDepth(obj,editTransformStartTopology,editSelectionMode,editSelection);
            Vec3 worldDelta=cameraPlaneDelta(dx,dy,selectionDepth);
            if(editTransformAxis==1){worldDelta.y=0;worldDelta.z=0;}
            else if(editTransformAxis==2){worldDelta.x=0;worldDelta.z=0;}
            else if(editTransformAxis==3){worldDelta.x=0;worldDelta.y=0;}
            const Vec3 localDelta=worldDeltaToObjectLocal(obj,worldDelta);
            for(int index:affected){auto& p=moved.vertices[size_t(index)];p.x+=localDelta.x;p.y+=localDelta.y;p.z+=localDelta.z;}
        } else if(editTransformKind==EditTransformKind::Scale) {
            const float factor=std::clamp(1.0f+(dx-dy)*0.005f,0.05f,10.0f);
            for(int index:affected) {
                auto& p=moved.vertices[size_t(index)];
                if(editTransformAxis==1)p.x=pivot.x+(p.x-pivot.x)*factor;
                else if(editTransformAxis==2)p.y=pivot.y+(p.y-pivot.y)*factor;
                else if(editTransformAxis==3)p.z=pivot.z+(p.z-pivot.z)*factor;
                else p={pivot.x+(p.x-pivot.x)*factor,pivot.y+(p.y-pivot.y)*factor,pivot.z+(p.z-pivot.z)*factor};
            }
        } else {
            const float angle=(dx-dy)*0.7f*PI/180.0f,c=std::cos(angle),sn=std::sin(angle);
            for(int index:affected) {
                auto& p=moved.vertices[size_t(index)];float a=p.x-pivot.x,b=p.y-pivot.y,d=p.z-pivot.z;
                if(editTransformAxis==1){p.y=pivot.y+b*c-d*sn;p.z=pivot.z+b*sn+d*c;}
                else if(editTransformAxis==3){p.x=pivot.x+a*c-b*sn;p.y=pivot.y+a*sn+b*c;}
                else {p.x=pivot.x+a*c+d*sn;p.z=pivot.z-a*sn+d*c;}
            }
        }
        if(!affected.empty())rebuildMeshFromTopology(obj,moved);
        updateTitle(w);return;
    }
    if(transformModal&&selected>=0&&selected<int(objects.size())) {auto& obj=objects[size_t(selected)];const float dx=float(x-transformStartX),dy=float(y-transformStartY);if(activeTool==TransformTool::Move){if(modalTransformAxis==0){const auto cameraPoint=nwras::view::toCameraSpace({yaw,pitch,distance},{transformStartPosition.x,transformStartPosition.y,transformStartPosition.z});const Vec3 delta=cameraPlaneDelta(dx,dy,std::max(0.1f,-cameraPoint.z));obj.position={transformStartPosition.x+delta.x,transformStartPosition.y+delta.y,transformStartPosition.z+delta.z};}else{obj.position=transformStartPosition;float x0,y0,x1,y1;projectedGizmoAxis(modalTransformAxis,x0,y0,x1,y1);const double vx=x1-x0,vy=y1-y0,len=vx*vx+vy*vy;const float amount=len>1.0?float(((dx*vx+dy*vy)/len)*1.8):0.0f;obj.position=transformStartPosition;if(modalTransformAxis==1)obj.position.x+=amount;else if(modalTransformAxis==2)obj.position.y+=amount;else obj.position.z+=amount;}}else if(activeTool==TransformTool::Rotate){const float angle=(dx-dy)*.7f;obj.rotationX=transformStartRotationX;obj.rotationY=transformStartRotationY;obj.rotationZ=transformStartRotationZ;if(modalTransformAxis==1)obj.rotationX+=angle;else if(modalTransformAxis==2)obj.rotationY+=angle;else if(modalTransformAxis==3)obj.rotationZ+=angle;else obj.rotationY+=angle;}else obj.scale=std::clamp(transformStartScale+(dx-dy)*.005f,.05f,10.0f);updateTitle(w);return;}
    if(transformDragging&&selected>=0&&selected<int(objects.size())) {
        auto& obj=objects[size_t(selected)];float dx=float(x-transformStartX),dy=float(y-transformStartY);
        if(activeTool==TransformTool::Move) {
            obj.position=transformStartPosition;
            float x0,y0,x1,y1;projectedGizmoAxis(transformAxis,x0,y0,x1,y1);
            const double vx=x1-x0,vy=y1-y0,len=vx*vx+vy*vy;
            const float amount=len>1.0?float(((dx*vx+dy*vy)/len)*1.8):0.0f;
            obj.position=transformStartPosition;
            if(transformAxis==1)obj.position.x+=amount;
            else if(transformAxis==2)obj.position.y+=amount;
            else if(transformAxis==3)obj.position.z+=amount;
        } else if(activeTool==TransformTool::Rotate) obj.rotationY=transformStartRotation+dx*1.0f;
        else {
            float delta=transformAxis==1?dx:transformAxis==2?-dy:(dx-dy)*.707f;
            obj.scale=std::clamp(transformStartScale+delta*.01f,.05f,10.0f);
        }
        updateTitle(w);return;
    }
    if(!dragging)return;
    nwras::view::orbit(yaw,pitch,float(x-lastX),float(y-lastY));lastX=x;lastY=y;
}
void scroll(GLFWwindow* w,double,double y){
    if(appMode==AppMode::Sculpt&&!sculptStrokeActive) {
        double x=0,cy=0;glfwGetCursorPos(w,&x,&cy);
        if(x>=viewportX&&x<=viewportX+viewportWidth&&cy>=viewportY&&cy<=viewportY+viewportHeight) {
            sculptBrushRadius=std::clamp(sculptBrushRadius-float(y)*5.0f,8.0f,240.0f);return;
        }
    }
    if(knifeDrawing)return;if(loopCutModal){if(y>0)loopCutCount=std::min(loopCutCount+int(std::ceil(y)),32);else if(y<0)loopCutCount=std::max(loopCutCount-int(std::ceil(-y)),1);return;}if(bevelModal){if(y>0)bevelSegments=std::min(bevelSegments+int(std::ceil(y)),8);else if(y<0)bevelSegments=std::max(bevelSegments-int(std::ceil(-y)),1);return;}nwras::view::dolly(distance,float(y));}
void key(GLFWwindow* w,int k,int,int action,int mods) {
    if(action!=GLFW_PRESS&&action!=GLFW_REPEAT)return;
    if(k==GLFW_KEY_ESCAPE) {
        if((extrudeModal||insetModal)&&selected>=0&&selected<int(objects.size())) {
            rebuildMeshFromTopology(objects[size_t(selected)],componentModalStartTopology);
            extrudeModal=false;insetModal=false;editSelection=componentModalFace;updateTitle(w);return;
        }
        if(editTransformModal&&selected>=0&&selected<int(objects.size())) {
            rebuildMeshFromTopology(objects[size_t(selected)],editTransformStartTopology);
            editTransformModal=false;editTransformAxis=0;updateTitle(w);return;
        }
        if(transformModal&&selected>=0&&selected<int(objects.size())) {auto& obj=objects[size_t(selected)];obj.position=transformStartPosition;obj.rotationX=transformStartRotationX;obj.rotationY=transformStartRotationY;obj.rotationZ=transformStartRotationZ;obj.scale=transformStartScale;transformModal=false;modalTransformAxis=0;updateTitle(w);return;}
        if(loopCutModal){loopCutModal=false;loopCutCount=1;}
        else if(bevelModal){bevelModal=false;bevelSegments=1;}
        else if(knifeDrawing){knifeDrawing=false;knifeStartX=knifeStartY=knifeEndX=knifeEndY=0;dragging=false;transformDragging=false;}
        else glfwSetWindowShouldClose(w,GLFW_TRUE);
        return;
    }
    // Keep the knife interaction modal: unrelated shortcuts must not change
    // selection, tools, or scene objects while the user is drawing a cut.
    if(knifeDrawing)return;
    if(extrudeModal||insetModal) {
        if(k==GLFW_KEY_ENTER||k==GLFW_KEY_KP_ENTER){extrudeModal=false;insetModal=false;updateTitle(w);}
        return;
    }
    if(editTransformModal) {
        if(k==GLFW_KEY_X){editTransformAxis=1;return;}
        if(k==GLFW_KEY_Y){editTransformAxis=2;return;}
        if(k==GLFW_KEY_Z){editTransformAxis=3;return;}
        if(k==GLFW_KEY_ENTER||k==GLFW_KEY_KP_ENTER){editTransformModal=false;editTransformAxis=0;updateTitle(w);}
        return;
    }
    if(transformModal) {if(k==GLFW_KEY_X){modalTransformAxis=1;return;}if(k==GLFW_KEY_Y){modalTransformAxis=2;return;}if(k==GLFW_KEY_Z){modalTransformAxis=3;return;}if(k==GLFW_KEY_ENTER||k==GLFW_KEY_KP_ENTER){transformModal=false;modalTransformAxis=0;updateTitle(w);return;}return;}
    if(appMode==AppMode::Sculpt&&!(mods&(GLFW_MOD_CONTROL|GLFW_MOD_ALT|GLFW_MOD_SHIFT))) {
        if(k==GLFW_KEY_LEFT_BRACKET){sculptBrushRadius=std::max(8.0f,sculptBrushRadius-5.0f);return;}
        if(k==GLFW_KEY_RIGHT_BRACKET){sculptBrushRadius=std::min(240.0f,sculptBrushRadius+5.0f);return;}
        if(k==GLFW_KEY_COMMA){sculptBrushStrength=std::max(.05f,sculptBrushStrength-.05f);return;}
        if(k==GLFW_KEY_PERIOD){sculptBrushStrength=std::min(1.0f,sculptBrushStrength+.05f);return;}
    }
    if(bevelModal) {
        if(k==GLFW_KEY_ENTER||k==GLFW_KEY_KP_ENTER) {
            if(selected>=0&&selected<int(objects.size())&&bevelSelectedEdge(objects[size_t(selected)],editSelection,bevelSegments))
                std::cout<<"Bevel applied with "<<bevelSegments<<" segments.\\n";
            else std::cout<<"Bevel could not be applied to this edge.\\n";
            bevelModal=false;bevelSegments=1;
        }
        return;
    }
    if(loopCutModal) {
        if(k==GLFW_KEY_ENTER||k==GLFW_KEY_KP_ENTER) {
            if(selected>=0&&selected<int(objects.size())&&
               loopCutSelectedEdge(objects[size_t(selected)],editSelection,loopCutCount))
                std::cout<<"Loop Cut: "<<loopCutCount<<" cuts applied.\n";
            else
                std::cout<<"Loop Cut could not be applied to this edge flow.\n";
            loopCutModal=false;
            loopCutCount=1;
        }
        return;
    }
    if(k==GLFW_KEY_R&&(mods&GLFW_MOD_CONTROL)&&editMode&&
       selected>=0&&selected<int(objects.size())&&
       editSelectionMode==EditSelectionMode::Edge&&editSelection>=0) {
        loopCutModal=true;
        loopCutCount=1;
        return;
    }
    if(selected>=0&&selected<int(objects.size())&&(mods&GLFW_MOD_CONTROL)&&
       (k==GLFW_KEY_1||k==GLFW_KEY_2||k==GLFW_KEY_3||k==GLFW_KEY_4)) {
        auto& stack=objects[size_t(selected)].modifiers;
        const ModifierType type=k==GLFW_KEY_1?ModifierType::Subdivision:
            k==GLFW_KEY_2?ModifierType::Solidify:
            k==GLFW_KEY_3?ModifierType::Mirror:ModifierType::Bevel;
        if(mods&GLFW_MOD_SHIFT) {
            for(auto it=stack.end();it!=stack.begin();) {
                --it;if(it->type==type){stack.erase(it);break;}
            }
        } else if(mods&GLFW_MOD_ALT) {
            for(auto it=stack.rbegin();it!=stack.rend();++it)if(it->type==type){it->enabled=!it->enabled;break;}
        } else if(type==ModifierType::Subdivision) {
            auto it=std::find_if(stack.rbegin(),stack.rend(),[](const MeshModifier& m){return m.type==ModifierType::Subdivision;});
            if(it==stack.rend())stack.push_back({ModifierType::Subdivision,true,1,.1f});
            else it->levels=std::min(it->levels+1,2);
        } else if(type==ModifierType::Solidify) {
            stack.push_back({ModifierType::Solidify,true,1,.1f});
        } else if(type==ModifierType::Mirror) {
            const bool exists=std::any_of(stack.begin(),stack.end(),[](const MeshModifier& m){return m.type==ModifierType::Mirror;});
            if(!exists)stack.push_back({ModifierType::Mirror,true,1,.1f});
        } else {
            stack.push_back({ModifierType::Bevel,true,1,.1f,.10f,2});
        }
        modifierSelection=stack.empty()?-1:int(stack.size())-1;
        objects[size_t(selected)].evaluationDirty=true;
        return;
    }
    // Edit the selected modifier without changing the original control mesh.
    if(selected>=0&&selected<int(objects.size())&&(mods&GLFW_MOD_CONTROL)&&modifierSelection>=0) {
        auto& obj=objects[size_t(selected)];
        if(modifierSelection<int(obj.modifiers.size())) {
            auto& mod=obj.modifiers[size_t(modifierSelection)];
            if(k==GLFW_KEY_EQUAL||k==GLFW_KEY_KP_ADD) {
                if(mod.type==ModifierType::Subdivision)mod.levels=std::min(mod.levels+1,2);
                else if(mod.type==ModifierType::Solidify)mod.thickness=std::min(mod.thickness+.05f,1.0f);
                else if(mod.type==ModifierType::Bevel)mod.width=std::min(mod.width+.02f,.45f);
                else return;
                obj.evaluationDirty=true;return;
            }
            if(k==GLFW_KEY_MINUS||k==GLFW_KEY_KP_SUBTRACT) {
                if(mod.type==ModifierType::Subdivision)mod.levels=std::max(mod.levels-1,1);
                else if(mod.type==ModifierType::Solidify)mod.thickness=std::max(mod.thickness-.05f,.01f);
                else if(mod.type==ModifierType::Bevel)mod.width=std::max(mod.width-.02f,.01f);
                else return;
                obj.evaluationDirty=true;return;
            }
            if(mod.type==ModifierType::Bevel&&(k==GLFW_KEY_LEFT_BRACKET||k==GLFW_KEY_RIGHT_BRACKET)) {
                mod.segments=std::clamp(mod.segments+(k==GLFW_KEY_RIGHT_BRACKET?1:-1),1,8);
                obj.evaluationDirty=true;return;
            }
            if(k==GLFW_KEY_PAGE_UP||k==GLFW_KEY_PAGE_DOWN) {
                const int target=modifierSelection+(k==GLFW_KEY_PAGE_UP?-1:1);
                if(target>=0&&target<int(obj.modifiers.size())) {
                    std::swap(obj.modifiers[size_t(modifierSelection)],obj.modifiers[size_t(target)]);
                    modifierSelection=target;obj.evaluationDirty=true;
                }
                return;
            }
        }
    }
    if(k==GLFW_KEY_HOME){yaw=-35;pitch=28;distance=9;}
    if(k==GLFW_KEY_TAB && !(mods&GLFW_MOD_SHIFT)){setAppMode(editMode?AppMode::Object:AppMode::Edit);updateTitle(w);}
    // Blender-style Edit Mode component selection: 1=Vertex, 2=Edge, 3=Face.
    if(editMode && !(mods&(GLFW_MOD_CONTROL|GLFW_MOD_ALT|GLFW_MOD_SHIFT))) {
        if(k==GLFW_KEY_1){editSelectionMode=EditSelectionMode::Vertex;editSelection=-1;return;}
        if(k==GLFW_KEY_2){editSelectionMode=EditSelectionMode::Edge;editSelection=-1;return;}
        if(k==GLFW_KEY_3){editSelectionMode=EditSelectionMode::Face;editSelection=-1;return;}
    }
    if((k==GLFW_KEY_G||k==GLFW_KEY_R||k==GLFW_KEY_S)&&editMode&&selected>=0&&selected<int(objects.size())&&editSelection>=0) {
        auto& obj=objects[size_t(selected)];
        editTransformStartTopology=buildEditTopology(obj);
        if(!selectedEditVertices(editTransformStartTopology,editSelectionMode,editSelection).empty()) {
            editTransformKind=k==GLFW_KEY_G?EditTransformKind::Move:k==GLFW_KEY_R?EditTransformKind::Rotate:EditTransformKind::Scale;
            glfwGetCursorPos(w,&editTransformStartX,&editTransformStartY);
            editTransformModal=true;editTransformAxis=0;transformModal=false;dragging=false;transformDragging=false;return;
        }
    }
    if(editMode&&selected>=0&&selected<int(objects.size())&&
       (k==GLFW_KEY_X||k==GLFW_KEY_DELETE||k==GLFW_KEY_BACKSPACE)&&
       !(mods&(GLFW_MOD_CONTROL|GLFW_MOD_ALT))) {
        if(deleteSelectedComponent(objects[size_t(selected)],editSelectionMode,editSelection)) {
            editSelection=-1;updateTitle(w);
            std::cout<<"Deleted selected Edit Mode component.\\n";
        }
        return;
    }
    if(k==GLFW_KEY_E && editMode && selected>=0 && selected<int(objects.size()) && editSelectionMode==EditSelectionMode::Face && editSelection>=0) {
        auto& obj=objects[size_t(selected)];
        componentModalStartTopology=buildEditTopology(obj);
        componentModalFace=editSelection;glfwGetCursorPos(w,&componentModalStartX,&componentModalStartY);
        int initialSelection=editSelection;
        if(!extrudeSelectedFace(obj,initialSelection,0.5f))return;
        editSelection=initialSelection;extrudeModal=true;insetModal=false;return;
    }
    if(k==GLFW_KEY_I && editMode && selected>=0 && selected<int(objects.size()) && editSelectionMode==EditSelectionMode::Face && editSelection>=0) {
        auto& obj=objects[size_t(selected)];
        componentModalStartTopology=buildEditTopology(obj);
        componentModalFace=editSelection;glfwGetCursorPos(w,&componentModalStartX,&componentModalStartY);
        int initialSelection=editSelection;
        if(!insetSelectedFace(obj,initialSelection,0.25f))return;
        editSelection=initialSelection;insetModal=true;extrudeModal=false;return;
    }
    if(k==GLFW_KEY_M && editMode && selected>=0 && selected<int(objects.size()) && editSelectionMode==EditSelectionMode::Vertex) {
        if(mergeSelectedVertex(objects[size_t(selected)],editSelection))std::cout<<"Merged selected vertex to nearest vertex.\\n";
    }
    if(k==GLFW_KEY_F && editMode && selected>=0 && selected<int(objects.size()) && editSelectionMode==EditSelectionMode::Edge) {
        if(fillBoundaryFromSelectedEdge(objects[size_t(selected)],editSelection))std::cout<<"Filled boundary loop.\\n";
    }
    if(k==GLFW_KEY_U && editMode && selected>=0 && selected<int(objects.size()) && editSelectionMode==EditSelectionMode::Face) {
        if(subdivideSelectedFace(objects[size_t(selected)],editSelection))std::cout<<"Subdivided selected face.\\n";
    }
    if(k==GLFW_KEY_B && (mods&GLFW_MOD_CONTROL) && editMode && selected>=0 && selected<int(objects.size()) && editSelectionMode==EditSelectionMode::Edge && editSelection>=0) {
        bevelModal=true;bevelSegments=1;
    }
    if(k==GLFW_KEY_K && editMode && selected>=0 && selected<int(objects.size()) && editSelectionMode==EditSelectionMode::Face && editSelection>=0) {
        knifeDrawing=true;knifeStartX=knifeEndX=0;knifeStartY=knifeEndY=0;
    }
    if(k==GLFW_KEY_H && editMode && selected>=0 && selected<int(objects.size())) {
        if(bridgeBoundaryLoops(objects[size_t(selected)],editSelection))std::cout<<"Bridged two boundary loops.\\n";
    }
    if(appMode==AppMode::Object&&selected>=0&&selected<int(objects.size())&&!(mods&(GLFW_MOD_CONTROL|GLFW_MOD_ALT|GLFW_MOD_SHIFT))&&(k==GLFW_KEY_G||k==GLFW_KEY_R||k==GLFW_KEY_S)){activeTool=k==GLFW_KEY_G?TransformTool::Move:k==GLFW_KEY_R?TransformTool::Rotate:TransformTool::Scale;auto& obj=objects[size_t(selected)];transformStartPosition=obj.position;transformStartRotationX=obj.rotationX;transformStartRotationY=obj.rotationY;transformStartRotationZ=obj.rotationZ;transformStartScale=obj.scale;glfwGetCursorPos(w,&transformStartX,&transformStartY);transformModal=true;modalTransformAxis=0;transformDragging=false;dragging=false;return;}
    if(k==GLFW_KEY_M && (mods&GLFW_MOD_SHIFT) && !editMode && !objects.empty()){objects[size_t(selected)].mirrorX=!objects[size_t(selected)].mirrorX;updateTitle(w);std::cout<<(objects[size_t(selected)].mirrorX?"Mirror X enabled: ":"Mirror X disabled: ")<<objects[size_t(selected)].name<<"\\n";}
    // Keep primitive creation available without stealing Blender's Edit Mode 1/2/3 keys.
    if(!editMode && (mods&GLFW_MOD_SHIFT)) {
        if(k==GLFW_KEY_1)addObject(w,makeCube());
        if(k==GLFW_KEY_2)addObject(w,makeSphere());
        if(k==GLFW_KEY_3)addObject(w,makeCylinder());
        if(k==GLFW_KEY_4)addObject(w,makePlane());
    }
    if(k==GLFW_KEY_TAB && (mods&GLFW_MOD_SHIFT) && !objects.empty() && !editMode){selected=(selected+int(objects.size())-1)%int(objects.size());updateTitle(w);printObjects();}
    if(!editMode && (k==GLFW_KEY_X||k==GLFW_KEY_DELETE||k==GLFW_KEY_BACKSPACE)&&!objects.empty() && !(mods&(GLFW_MOD_CONTROL|GLFW_MOD_ALT))) {
        objects.erase(objects.begin()+selected);selected=objects.empty()?-1:std::min(selected,int(objects.size())-1);updateTitle(w);printObjects();
    }
    if(!editMode && k==GLFW_KEY_D&&(mods&GLFW_MOD_SHIFT)&&!objects.empty() && !(mods&GLFW_MOD_CONTROL)) {
        MeshObject copy=objects[size_t(selected)];copy.name+=" Copy";copy.position.x+=1;copy.position.z+=1;
        objects.push_back(std::move(copy));selected=int(objects.size())-1;updateTitle(w);printObjects();
    }
}
}

int runModifierSelfTests() {
    int failures=0;
    auto check=[&](bool ok,const char* name) {
        std::cout<<(ok?"[PASS] ":"[FAIL] ")<<name<<"\\n";
        if(!ok)++failures;
    };

    MeshObject cube=makeCube();
    const EditTopology cubeTopo=buildEditTopology(cube);
    check(validateTopology(cubeTopo)&&cubeTopo.faces.size()==6&&cubeTopo.edges.size()==12,
          "closed cube source topology");
    MeshObject triangulatedCube;triangulatedCube.triangles=cube.triangles;
    const EditTopology recoveredCube=buildEditTopologyFromTriangles(triangulatedCube);
    check(validateTopology(recoveredCube)&&recoveredCube.faces.size()==6&&recoveredCube.edges.size()==12,
          "render wireframe reconstruction removes face triangulation diagonals");

    const EditTopology subdivided=subdivideTopologyOnce(cubeTopo);
    check(validateTopology(subdivided)&&subdivided.faces.size()==24,
          "Catmull-Clark subdivision preserves valid quad topology");

    MeshObject plane=makePlane();
    const EditTopology planeTopo=buildEditTopology(plane);
    const EditTopology thick=solidifyTopology(planeTopo,0.1f);
    check(validateTopology(thick)&&thick.faces.size()==6,
          "Solidify closes an open quad surface");

    MeshObject half=makeCube();
    for(auto& vertex:half.topology.vertices)vertex.x+=1.0f;
    rebuildTopologyEdges(half.topology);
    half.topologyInitialized=true;
    const EditTopology mirrored=mirrorTopologyX(buildEditTopology(half));
    bool hasCenterCap=false;
    for(const auto& face:mirrored.faces) {
        bool onPlane=true;
        for(int v:face.vertices)if(std::abs(mirrored.vertices[size_t(v)].x)>1e-5f)onPlane=false;
        if(onPlane)hasCenterCap=true;
    }
    check(validateTopology(mirrored)&&mirrored.faces.size()==10&&!hasCenterCap,
          "Mirror welds the seam and removes the internal center cap");

    const EditTopology beveled=bevelTopologyAll(cubeTopo,0.1f,2);
    check(validateTopology(beveled)&&!beveled.faces.empty(),
          "Bevel modifier always returns valid topology");

    MeshObject stackA=makePlane();
    MeshModifier sub;sub.type=ModifierType::Subdivision;sub.levels=1;
    MeshModifier solid;solid.type=ModifierType::Solidify;solid.thickness=0.1f;
    stackA.modifiers={sub,solid};
    const auto& evaluatedA=evaluatedMeshTriangles(stackA);
    check(!evaluatedA.empty()&&evaluatedA.size()%3==0,
          "Subdivision then Solidify evaluates to triangles");

    MeshObject stackB=makePlane();
    stackB.modifiers={solid,sub};
    const auto& evaluatedB=evaluatedMeshTriangles(stackB);
    check(!evaluatedB.empty()&&evaluatedB.size()%3==0,
          "Solidify then Subdivision evaluates to triangles");

    MeshObject sphere=makeSphere();
    MeshObject cylinder=makeCylinder();
    check(validateTopology(buildEditTopology(sphere))&&validateTopology(buildEditTopology(cylinder)),
          "sphere and cylinder primitive topology");

    MeshObject grabMesh=makeCube();
    const EditTopology grabBefore=buildEditTopology(grabMesh);
    const bool grabChanged=applySculptStroke(grabMesh,viewportX+viewportWidth*.5,viewportY+viewportHeight*.5,
                                              12,0,SculptBrush::Grab,500.0f,.5f);
    bool grabMoved=false;
    for(size_t i=0;i<grabBefore.vertices.size();++i) {
        const auto& a=grabBefore.vertices[i];const auto& b=grabMesh.topology.vertices[i];
        if(std::abs(a.x-b.x)+std::abs(a.y-b.y)+std::abs(a.z-b.z)>1e-6f)grabMoved=true;
    }
    check(grabChanged&&grabMoved&&validateTopology(grabMesh.topology),
          "Grab brush displaces control-mesh vertices and preserves topology");

    MeshObject inflateMesh=makeCube();
    const EditTopology inflateBefore=buildEditTopology(inflateMesh);
    const bool inflateChanged=applySculptStroke(inflateMesh,viewportX+viewportWidth*.5,viewportY+viewportHeight*.5,
                                                 12,0,SculptBrush::Inflate,500.0f,.5f);
    bool inflateMoved=false;
    for(size_t i=0;i<inflateBefore.vertices.size();++i) {
        const auto& a=inflateBefore.vertices[i];const auto& b=inflateMesh.topology.vertices[i];
        if(std::abs(a.x-b.x)+std::abs(a.y-b.y)+std::abs(a.z-b.z)>1e-6f)inflateMoved=true;
    }
    check(inflateChanged&&inflateMoved&&validateTopology(inflateMesh.topology),
          "Inflate brush offsets control-mesh vertices along averaged normals");

    MeshObject drawMesh=makeCube();
    const EditTopology drawBefore=buildEditTopology(drawMesh);
    const bool drawChanged=applySculptStroke(drawMesh,viewportX+viewportWidth*.5,viewportY+viewportHeight*.5,
                                              12,0,SculptBrush::Draw,500.0f,.5f);
    bool drawMoved=false;
    for(size_t i=0;i<drawBefore.vertices.size();++i) {
        const auto& a=drawBefore.vertices[i];const auto& b=drawMesh.topology.vertices[i];
        if(std::abs(a.x-b.x)+std::abs(a.y-b.y)+std::abs(a.z-b.z)>1e-6f)drawMoved=true;
    }
    check(drawChanged&&drawMoved&&validateTopology(drawMesh.topology),
          "Draw brush raises control-mesh vertices along averaged normals");

    MeshObject smoothMesh=makeCube();
    smoothMesh.topology=buildEditTopology(smoothMesh);smoothMesh.topologyInitialized=true;
    smoothMesh.topology.vertices[0].z+=0.35f;
    const EditTopology smoothBefore=smoothMesh.topology;
    const bool smoothChanged=applySculptStroke(smoothMesh,viewportX+viewportWidth*.5,viewportY+viewportHeight*.5,
                                                12,0,SculptBrush::Smooth,500.0f,.5f);
    bool smoothMoved=false;
    for(size_t i=0;i<smoothBefore.vertices.size();++i) {
        const auto& a=smoothBefore.vertices[i];const auto& b=smoothMesh.topology.vertices[i];
        if(std::abs(a.x-b.x)+std::abs(a.y-b.y)+std::abs(a.z-b.z)>1e-6f)smoothMoved=true;
    }
    check(smoothChanged&&smoothMoved&&validateTopology(smoothMesh.topology),
          "Smooth brush relaxes control-mesh vertices toward adjacent-vertex averages");

    MeshObject loopCutMesh=makeCube();int loopCutEdge=0;
    check(loopCutSelectedEdge(loopCutMesh,loopCutEdge,1)&&
          validateTopology(loopCutMesh.topology)&&loopCutMesh.topology.faces.size()>6,
          "Edit Mode Loop Cut inserts a valid ring through quad faces");
    MeshObject edgeBevelMesh=makeCube();int edgeBevel=0;
    check(bevelSelectedEdge(edgeBevelMesh,edgeBevel,2,0.12f)&&
          validateTopology(edgeBevelMesh.topology),
          "Edit Mode edge Bevel creates valid topology on a manifold edge");
    MeshObject mergeMesh=makeCube();int mergeVertex=0;
    check(mergeSelectedVertex(mergeMesh,mergeVertex)&&validateTopology(mergeMesh.topology),
          "Edit Mode vertex Merge produces valid topology");
    MeshObject bridgeMesh=makePlane();
    EditTopology bridgeTopo=buildEditTopology(bridgeMesh);
    const int bridgeOffset=int(bridgeTopo.vertices.size());
    const size_t bridgeBaseFaces=bridgeTopo.faces.size();
    for(const auto& p:buildEditTopology(bridgeMesh).vertices)bridgeTopo.vertices.push_back({p.x,p.y+2.0f,p.z});
    for(size_t fi=0;fi<bridgeBaseFaces;++fi){EditFace copy=bridgeTopo.faces[fi];for(int& v:copy.vertices)v+=bridgeOffset;bridgeTopo.faces.push_back(copy);}
    rebuildMeshFromTopology(bridgeMesh,bridgeTopo);int bridgeSelection=-1;
    check(bridgeBoundaryLoops(bridgeMesh,bridgeSelection)&&bridgeMesh.topology.faces.size()==6&&
          validateTopology(bridgeMesh.topology),
          "Bridge joins two separate boundary loops with valid faces");
    MeshObject fillMesh=makeCube();int removeFace=0;
    deleteSelectedComponent(fillMesh,EditSelectionMode::Face,removeFace);
    int boundaryEdge=-1;
    for(size_t ei=0;ei<fillMesh.topology.edges.size();++ei)
        if(edgeFaces(fillMesh.topology,fillMesh.topology.edges[ei].a,fillMesh.topology.edges[ei].b).size()==1){boundaryEdge=int(ei);break;}
    check(boundaryEdge>=0&&fillBoundaryFromSelectedEdge(fillMesh,boundaryEdge)&&
          fillMesh.topology.faces.size()==6&&validateTopology(fillMesh.topology),
          "Fill closes a single boundary loop left by face deletion");
    MeshObject knifeMesh=makePlane();int knifeFace=0;
    const auto knifeTopo=buildEditTopology(knifeMesh);
    const auto& knifePolygon=knifeTopo.faces[0].vertices;
    const auto& knifeA=knifeTopo.vertices[size_t(knifePolygon[0])];
    const auto& knifeB=knifeTopo.vertices[size_t(knifePolygon[1])];
    const auto& knifeC=knifeTopo.vertices[size_t(knifePolygon[2])];
    const auto& knifeD=knifeTopo.vertices[size_t(knifePolygon[3])];
    float knifeAx,knifeAy,knifeBx,knifeBy,knifeCx,knifeCy,knifeDx,knifeDy;
    projectEditPoint(knifeMesh,knifeA,knifeAx,knifeAy,viewportWidth,viewportHeight);
    projectEditPoint(knifeMesh,knifeB,knifeBx,knifeBy,viewportWidth,viewportHeight);
    projectEditPoint(knifeMesh,knifeC,knifeCx,knifeCy,viewportWidth,viewportHeight);
    projectEditPoint(knifeMesh,knifeD,knifeDx,knifeDy,viewportWidth,viewportHeight);
    check(knifeCutFaceBetweenScreenPoints(knifeMesh,knifeFace,
          (knifeAx+knifeBx)*0.5,(knifeAy+knifeBy)*0.5,
          (knifeCx+knifeDx)*0.5,(knifeCy+knifeDy)*0.5)&&
          knifeMesh.topology.faces.size()==2&&validateTopology(knifeMesh.topology),
          "Knife splits a selected face between two distinct boundary edges");
    const auto projected=nwras::view::project({0,0,9},{0,0,0},800,600,0,0);
    check(projected.visible&&std::abs(projected.x-400.0f)<0.01f&&projected.y>300.0f,
          "viewport camera projects its target to viewport center");
    const auto behind=nwras::view::project({0,0,1},{0,0,2},800,600,0,0);
    check(!behind.visible,"viewport camera rejects points behind the near plane");
    float testYaw=0,testPitch=0,testDistance=9;
    nwras::view::orbit(testYaw,testPitch,20,1000);nwras::view::dolly(testDistance,1000);
    check(testYaw>0&&testPitch==85.0f&&testDistance==3.0f,
          "viewport orbit and dolly enforce stable camera limits");
    const Vec3 cameraMove=cameraPlaneDelta(100.0f,50.0f);
    check(std::isfinite(cameraMove.x)&&std::isfinite(cameraMove.y)&&std::isfinite(cameraMove.z)&&
          std::abs(cameraMove.x)+std::abs(cameraMove.y)+std::abs(cameraMove.z)>0.0f,
          "free object movement follows the viewport camera plane");
    const Vec3 nearMove=cameraPlaneDelta(100.0f,0.0f,5.0f);
    const Vec3 farMove=cameraPlaneDelta(100.0f,0.0f,10.0f);
    const float nearLength=std::sqrt(nearMove.x*nearMove.x+nearMove.y*nearMove.y+nearMove.z*nearMove.z);
    const float farLength=std::sqrt(farMove.x*farMove.x+farMove.y*farMove.y+farMove.z*farMove.z);
    check(farLength>nearLength*1.9f&&farLength<nearLength*2.1f,
          "camera-plane movement scales with selected object depth");
    const auto faceMoveVertices=selectedEditVertices(cubeTopo,EditSelectionMode::Face,0);
    const auto edgeMoveVertices=selectedEditVertices(cubeTopo,EditSelectionMode::Edge,0);
    check(faceMoveVertices.size()==4&&edgeMoveVertices.size()==2,
          "Edit Mode move resolves unique vertices for selected faces and edges");
    MeshObject depthMesh=makeCube();depthMesh.position={2.0f,1.0f,-1.0f};
    const float componentDepth=editSelectionViewDepth(depthMesh,cubeTopo,EditSelectionMode::Face,0);
    check(std::isfinite(componentDepth)&&componentDepth>0.1f,
          "Edit Mode movement uses the selected component depth, not the object origin");
    MeshObject extrudeMesh=makePlane();int extrudeFace=0;
    check(extrudeSelectedFace(extrudeMesh,extrudeFace,0.8f)&&
          extrudeMesh.topology.faces.size()==5&&validateTopology(extrudeMesh.topology),
          "interactive Extrude distance produces valid side walls and cap");
    MeshObject insetMesh=makePlane();int insetFace=0;
    check(insetSelectedFace(insetMesh,insetFace,0.4f)&&
          insetMesh.topology.faces.size()==5&&validateTopology(insetMesh.topology),
          "interactive Inset amount produces a valid inner face and border");
    MeshObject deleteFaceMesh=makeCube();
    check(deleteSelectedComponent(deleteFaceMesh,EditSelectionMode::Face,0)&&
          deleteFaceMesh.topology.faces.size()==5&&validateTopology(deleteFaceMesh.topology),
          "Edit Mode face deletion preserves valid open topology");
    MeshObject deleteEdgeMesh=makeCube();
    check(deleteSelectedComponent(deleteEdgeMesh,EditSelectionMode::Edge,0)&&
          deleteEdgeMesh.topology.faces.size()==4&&validateTopology(deleteEdgeMesh.topology),
          "Edit Mode edge deletion removes adjacent faces without invalid topology");
    MeshObject deleteVertexMesh=makeCube();
    check(deleteSelectedComponent(deleteVertexMesh,EditSelectionMode::Vertex,0)&&
          deleteVertexMesh.topology.faces.size()==3&&validateTopology(deleteVertexMesh.topology),
          "Edit Mode vertex deletion removes connected faces and compacts vertices");
    MeshObject rotatedMove=cube;rotatedMove.rotationX=21;rotatedMove.rotationY=-37;rotatedMove.rotationZ=14;rotatedMove.scale=2.0f;
    const Vec3 localMove=worldDeltaToObjectLocal(rotatedMove,{1.0f,2.0f,-0.5f});
    check(std::isfinite(localMove.x)&&std::isfinite(localMove.y)&&std::isfinite(localMove.z)&&
          std::abs(localMove.x)+std::abs(localMove.y)+std::abs(localMove.z)>0.01f,
          "Edit Mode movement converts camera-plane motion through object rotation and scale");
    std::cout<<"Viewport and modeling self-tests: "<<(32-failures)<<"/32 passed\\n";
    return failures==0?0:1;
}

int main(int argc,char** argv) {
    if(argc>1&&std::string(argv[1])=="--self-test")return runModifierSelfTests();
    if(!glfwInit()){std::cerr<<"Could not initialize GLFW. Check your graphics drivers.\n";return 1;}
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR,3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR,3);
    glfwWindowHint(GLFW_OPENGL_PROFILE,GLFW_OPENGL_COMPAT_PROFILE);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT,GLFW_FALSE);
    glfwWindowHint(GLFW_DEPTH_BITS,24);
    GLFWwindow* window=glfwCreateWindow(1400,850,"Nwras Imator Modeling App",nullptr,nullptr);
    if(!window){
        std::cerr<<"Could not create an OpenGL 3.3 compatibility context. Check that the graphics driver supports OpenGL 3.3.\n";
        glfwTerminate();return 1;
    }
    glfwMakeContextCurrent(window);
    const int glMajor=glfwGetWindowAttrib(window,GLFW_CONTEXT_VERSION_MAJOR);
    const int glMinor=glfwGetWindowAttrib(window,GLFW_CONTEXT_VERSION_MINOR);
    const GLubyte* glVersion=glGetString(GL_VERSION);
    std::cout<<"OpenGL context: "<<(glVersion?reinterpret_cast<const char*>(glVersion):"unknown")
             <<" (requested 3.3 compatibility; created "<<glMajor<<"."<<glMinor<<")\n";
    if(glMajor<3||(glMajor==3&&glMinor<3)){
        std::cerr<<"OpenGL 3.3 or newer is required.\n";
        glfwDestroyWindow(window);glfwTerminate();return 1;
    }
    glfwSwapInterval(1);
    if(!meshRenderer.initialize()){std::cerr<<"Could not initialize the OpenGL 3.3 mesh renderer.\n";glfwDestroyWindow(window);glfwTerminate();return 1;}
    glfwSetFramebufferSizeCallback(window,framebufferSize);glfwSetMouseButtonCallback(window,mouseButton);
    glfwSetCursorPosCallback(window,cursorMove);glfwSetScrollCallback(window,scroll);glfwSetKeyCallback(window,key);
    glEnable(GL_DEPTH_TEST);glDisable(GL_CULL_FACE);addObject(window,makeCube());
    while(!glfwWindowShouldClose(window)) {
        int width=1,height=1;glfwGetFramebufferSize(window,&width,&height);
        viewportWidth=std::max(width-90-380,1);viewportHeight=std::max(height-140-43,1);viewportX=90;viewportY=140;
        glViewport(0,0,width,height);glClearColor(.025f,.027f,.030f,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
        nwras::view::gl::beginSceneViewport(viewportX,viewportY,viewportWidth,viewportHeight,
            {yaw,pitch,distance,-.25f,45.0f,.1f,100.0f});
        drawGrid();for(size_t i=0;i<objects.size();++i)drawObject(objects[i],int(i)==selected);
        glViewport(0,0,width,height);
        drawOutliner(width,height);drawBrandFooter(width,height);drawTransformGizmo(width,height);drawEditComponents(width,height);drawViewportHeader(width,height);drawToolShelf(width,height);
        glfwSwapBuffers(window);glfwPollEvents();
    }
    meshRenderer.shutdown();glfwDestroyWindow(window);glfwTerminate();return 0;
}