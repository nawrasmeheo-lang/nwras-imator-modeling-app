#pragma once
#include <GLFW/glfw3.h>
#include <vector>
#include <iostream>
#include <cstddef>
#include <cmath>
#ifndef GL_ARRAY_BUFFER
#define GL_ARRAY_BUFFER 0x8892
#endif
#ifndef GL_DYNAMIC_DRAW
#define GL_DYNAMIC_DRAW 0x88E8
#endif
#ifndef GL_VERTEX_SHADER
#define GL_VERTEX_SHADER 0x8B31
#endif
#ifndef GL_FRAGMENT_SHADER
#define GL_FRAGMENT_SHADER 0x8B30
#endif
#ifndef GL_COMPILE_STATUS
#define GL_COMPILE_STATUS 0x8B81
#endif
#ifndef GL_LINK_STATUS
#define GL_LINK_STATUS 0x8B82
#endif
namespace nwras::render {
enum class SurfaceShading : int { Solid=0, Studio=1, MatCapStyle=2 };
class MeshRenderer {
using GenVAO=void(APIENTRY*)(GLsizei,GLuint*); using BindVAO=void(APIENTRY*)(GLuint);
using GenBuf=void(APIENTRY*)(GLsizei,GLuint*); using BindBuf=void(APIENTRY*)(GLenum,GLuint);
using BufData=void(APIENTRY*)(GLenum,std::ptrdiff_t,const void*,GLenum); using EnableAttr=void(APIENTRY*)(GLuint);
using AttrPtr=void(APIENTRY*)(GLuint,GLint,GLenum,GLboolean,GLsizei,const void*);
using CreateShader=GLuint(APIENTRY*)(GLenum); using ShaderSource=void(APIENTRY*)(GLuint,GLsizei,const char*const*,const GLint*);
using CompileShader=void(APIENTRY*)(GLuint); using GetShader=void(APIENTRY*)(GLuint,GLenum,GLint*);
using ShaderLog=void(APIENTRY*)(GLuint,GLsizei,GLsizei*,char*); using CreateProgram=GLuint(APIENTRY*)();
using Attach=void(APIENTRY*)(GLuint,GLuint); using Link=void(APIENTRY*)(GLuint); using GetProgram=void(APIENTRY*)(GLuint,GLenum,GLint*);
using ProgramLog=void(APIENTRY*)(GLuint,GLsizei,GLsizei*,char*); using DeleteShader=void(APIENTRY*)(GLuint);
using Use=void(APIENTRY*)(GLuint); using UniformLoc=GLint(APIENTRY*)(GLuint,const char*);
using UniformMat=void(APIENTRY*)(GLint,GLsizei,GLboolean,const GLfloat*); using Uniform3=void(APIENTRY*)(GLint,GLfloat,GLfloat,GLfloat); using Uniform1i=void(APIENTRY*)(GLint,GLint);
using Draw=void(APIENTRY*)(GLenum,GLint,GLsizei);
using DeleteBuffers=void(APIENTRY*)(GLsizei,const GLuint*);
using DeleteVAOs=void(APIENTRY*)(GLsizei,const GLuint*);
using DeleteProgram=void(APIENTRY*)(GLuint);
GenVAO genVAO{};BindVAO bindVAO{};GenBuf genBuf{};BindBuf bindBuf{};BufData bufData{};EnableAttr enableAttr{};AttrPtr attrPtr{};
CreateShader createShader{};ShaderSource shaderSource{};CompileShader compileShader{};GetShader getShader{};ShaderLog shaderLog{};
CreateProgram createProgram{};Attach attach{};Link link{};GetProgram getProgram{};ProgramLog programLog{};DeleteShader deleteShader{};
Use use{};UniformLoc uniformLoc{};UniformMat uniformMat{};Uniform3 uniform3{};Uniform1i uniform1i{};Draw drawArrays{};
DeleteBuffers deleteBuffers{};DeleteVAOs deleteVAOs{};DeleteProgram deleteProgram{};
GLuint vao=0,vbo=0,program=0;GLint mvpLoc=-1,modelViewLoc=-1,colorLoc=-1,shadingLoc=-1;bool ready=false;
template<class T> bool load(T& p,const char* n){p=reinterpret_cast<T>(glfwGetProcAddress(n));if(!p)std::cerr<<"Missing GL function "<<n<<"\\n";return p!=nullptr;}
public:
bool initialize(){
#define L(v,n) if(!load(v,n))return false
L(genVAO,"glGenVertexArrays");L(bindVAO,"glBindVertexArray");L(genBuf,"glGenBuffers");L(bindBuf,"glBindBuffer");L(bufData,"glBufferData");L(enableAttr,"glEnableVertexAttribArray");L(attrPtr,"glVertexAttribPointer");
L(createShader,"glCreateShader");L(shaderSource,"glShaderSource");L(compileShader,"glCompileShader");L(getShader,"glGetShaderiv");L(shaderLog,"glGetShaderInfoLog");L(createProgram,"glCreateProgram");L(attach,"glAttachShader");L(link,"glLinkProgram");L(getProgram,"glGetProgramiv");L(programLog,"glGetProgramInfoLog");L(deleteShader,"glDeleteShader");L(use,"glUseProgram");L(uniformLoc,"glGetUniformLocation");L(uniformMat,"glUniformMatrix4fv");L(uniform3,"glUniform3f");L(uniform1i,"glUniform1i");L(drawArrays,"glDrawArrays");
L(deleteBuffers,"glDeleteBuffers");L(deleteVAOs,"glDeleteVertexArrays");L(deleteProgram,"glDeleteProgram");
#undef L
const char* vs="#version 330 compatibility\nlayout(location=0) in vec3 p; layout(location=1) in vec3 n; uniform mat4 mvp; uniform mat4 modelView; out vec3 viewNormal; out vec3 viewPosition; void main(){vec4 v=modelView*vec4(p,1.0);viewPosition=v.xyz;viewNormal=normalize(mat3(modelView)*n);gl_Position=mvp*vec4(p,1.0);}";
const char* fs="#version 330 compatibility\nin vec3 viewNormal; in vec3 viewPosition; uniform vec3 tint; uniform int shadingMode; out vec4 color; void main(){vec3 N=normalize(viewNormal);if(!gl_FrontFacing)N=-N;float light=1.0;if(shadingMode==1){vec3 key=normalize(vec3(-0.45,0.78,0.62));vec3 fill=normalize(vec3(0.65,0.15,0.74));float diffuse=max(dot(N,key),0.0);float bounce=max(dot(N,fill),0.0);vec3 V=normalize(-viewPosition);vec3 H=normalize(key+V);float spec=pow(max(dot(N,H),0.0),28.0);float rim=pow(1.0-max(dot(N,V),0.0),2.0);light=0.24+0.66*diffuse+0.16*bounce+0.18*spec+0.10*rim;}else if(shadingMode==2){light=0.34+0.46*max(N.z,0.0)+0.20*pow(1.0-abs(N.z),2.0);}color=vec4(tint*light,1.0);}";
auto compile=[&](GLenum t,const char* src){GLuint sh=createShader(t);shaderSource(sh,1,&src,nullptr);compileShader(sh);GLint ok=0;getShader(sh,GL_COMPILE_STATUS,&ok);if(!ok){char log[1024]{};shaderLog(sh,1024,nullptr,log);std::cerr<<log<<"\\n";return GLuint(0);}return sh;};
GLuint a=compile(GL_VERTEX_SHADER,vs),b=compile(GL_FRAGMENT_SHADER,fs);if(!a||!b)return false;
program=createProgram();attach(program,a);attach(program,b);link(program);deleteShader(a);deleteShader(b);GLint ok=0;getProgram(program,GL_LINK_STATUS,&ok);if(!ok){char log[1024]{};programLog(program,1024,nullptr,log);std::cerr<<log<<"\\n";return false;}
mvpLoc=uniformLoc(program,"mvp");modelViewLoc=uniformLoc(program,"modelView");colorLoc=uniformLoc(program,"tint");shadingLoc=uniformLoc(program,"shadingMode");genVAO(1,&vao);genBuf(1,&vbo);ready=true;return true;
}
void shutdown(){
if(ready){if(vbo)deleteBuffers(1,&vbo);if(vao)deleteVAOs(1,&vao);if(program)deleteProgram(program);}
vao=0;vbo=0;program=0;ready=false;
}
void draw(const std::vector<float>& data,float r,float g,float b,SurfaceShading shading=SurfaceShading::Studio){
if(!ready||data.empty()||data.size()%9!=0)return;
GLfloat mv[16],pr[16],mvp[16];glGetFloatv(GL_MODELVIEW_MATRIX,mv);glGetFloatv(GL_PROJECTION_MATRIX,pr);
for(int c=0;c<4;++c)for(int row=0;row<4;++row){mvp[c*4+row]=0;for(int k=0;k<4;++k)mvp[c*4+row]+=pr[k*4+row]*mv[k*4+c];}
std::vector<float> interleaved;interleaved.reserve(data.size()*2);
for(size_t i=0;i<data.size();i+=9){
const float ax=data[i+3]-data[i],ay=data[i+4]-data[i+1],az=data[i+5]-data[i+2];
const float bx=data[i+6]-data[i],by=data[i+7]-data[i+1],bz=data[i+8]-data[i+2];
float nx=ay*bz-az*by,ny=az*bx-ax*bz,nz=ax*by-ay*bx;float len=std::sqrt(nx*nx+ny*ny+nz*nz);
if(len<1e-8f){nx=0;ny=0;nz=1;}else{nx/=len;ny/=len;nz/=len;}
for(int v=0;v<3;++v){const size_t p=i+size_t(v)*3;interleaved.push_back(data[p]);interleaved.push_back(data[p+1]);interleaved.push_back(data[p+2]);interleaved.push_back(nx);interleaved.push_back(ny);interleaved.push_back(nz);}
}
use(program);uniformMat(mvpLoc,1,GL_FALSE,mvp);uniformMat(modelViewLoc,1,GL_FALSE,mv);uniform3(colorLoc,r,g,b);uniform1i(shadingLoc,static_cast<int>(shading));
bindVAO(vao);bindBuf(GL_ARRAY_BUFFER,vbo);bufData(GL_ARRAY_BUFFER,std::ptrdiff_t(interleaved.size()*sizeof(float)),interleaved.data(),GL_DYNAMIC_DRAW);
enableAttr(0);attrPtr(0,3,GL_FLOAT,GL_FALSE,6*sizeof(float),nullptr);enableAttr(1);attrPtr(1,3,GL_FLOAT,GL_FALSE,6*sizeof(float),reinterpret_cast<const void*>(3*sizeof(float)));
drawArrays(GL_TRIANGLES,0,GLsizei(interleaved.size()/6));bindVAO(0);use(0);
}
};
}
