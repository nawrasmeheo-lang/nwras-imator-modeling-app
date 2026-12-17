#pragma once
#include <GLFW/glfw3.h>
#include <vector>
#include <iostream>
#include <cstddef>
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
class MeshRenderer {
using GenVAO=void(APIENTRY*)(GLsizei,GLuint*); using BindVAO=void(APIENTRY*)(GLuint);
using GenBuf=void(APIENTRY*)(GLsizei,GLuint*); using BindBuf=void(APIENTRY*)(GLenum,GLuint);
using BufData=void(APIENTRY*)(GLenum,std::ptrdiff_t,const void*,GLenum); using EnableAttr=void(APIENTRY*)(GLuint);
using AttrPtr=void(APIENTRY*)(GLuint,GLint,GLenum,GLboolean,GLsizei,const void*);
using CreateShader=GLuint(APIENTRY*)(GLenum); using ShaderSource=void(APIENTRY*)(GLuint,GLsizei,const char*const*,const GLint*);
using CompileShader=void(APIENTRY*)(GLuint); using GetShader=void(APIENTRY*)(GLuint,GLenum,GLint*);
using ShaderLog=void(APIENTRY*)(GLuint,GLsizei,GLsizei*,char*); using CreateProgram=GLuint(APIENTRY*)();
using Attach=void(APIENTRY*)(GLuint,GLuint); using Link=void(APIENTRY*)(GLuint); using GetProgram=void(APIENTRY*)(GLuint,GLenum,GLint*);
using ProgramLog=void(APIENTRY*)(GLuint,GLsizei,GLsizei*,GLchar*); using DeleteShader=void(APIENTRY*)(GLuint);
using Use=void(APIENTRY*)(GLuint); using UniformLoc=GLint(APIENTRY*)(GLuint,const char*);
using UniformMat=void(APIENTRY*)(GLint,GLsizei,GLboolean,const GLfloat*); using Uniform3=void(APIENTRY*)(GLint,GLfloat,GLfloat,GLfloat);
using Draw=void(APIENTRY*)(GLenum,GLint,GLsizei);
using DeleteBuffers=void(APIENTRY*)(GLsizei,const GLuint*);
using DeleteVAOs=void(APIENTRY*)(GLsizei,const GLuint*);
using DeleteProgram=void(APIENTRY*)(GLuint);
GenVAO genVAO{};BindVAO bindVAO{};GenBuf genBuf{};BindBuf bindBuf{};BufData bufData{};EnableAttr enableAttr{};AttrPtr attrPtr{};
CreateShader createShader{};ShaderSource shaderSource{};CompileShader compileShader{};GetShader getShader{};ShaderLog shaderLog{};
CreateProgram createProgram{};Attach attach{};Link link{};GetProgram getProgram{};ProgramLog programLog{};DeleteShader deleteShader{};
Use use{};UniformLoc uniformLoc{};UniformMat uniformMat{};Uniform3 uniform3{};Draw drawArrays{};
DeleteBuffers deleteBuffers{};DeleteVAOs deleteVAOs{};DeleteProgram deleteProgram{};
GLuint vao=0,vbo=0,program=0;GLint mvpLoc=-1,colorLoc=-1;bool ready=false;
template<class T> bool load(T& p,const char* n){p=reinterpret_cast<T>(glfwGetProcAddress(n));if(!p)std::cerr<<"Missing GL function "<<n<<"\\n";return p!=nullptr;}
public:
bool initialize(){
#define L(v,n) if(!load(v,n))return false
L(genVAO,"glGenVertexArrays");L(bindVAO,"glBindVertexArray");L(genBuf,"glGenBuffers");L(bindBuf,"glBindBuffer");L(bufData,"glBufferData");L(enableAttr,"glEnableVertexAttribArray");L(attrPtr,"glVertexAttribPointer");
L(createShader,"glCreateShader");L(shaderSource,"glShaderSource");L(compileShader,"glCompileShader");L(getShader,"glGetShaderiv");L(shaderLog,"glGetShaderInfoLog");L(createProgram,"glCreateProgram");L(attach,"glAttachShader");L(link,"glLinkProgram");L(getProgram,"glGetProgramiv");L(programLog,"glGetProgramInfoLog");L(deleteShader,"glDeleteShader");L(use,"glUseProgram");L(uniformLoc,"glGetUniformLocation");L(uniformMat,"glUniformMatrix4fv");L(uniform3,"glUniform3f");L(drawArrays,"glDrawArrays");
L(deleteBuffers,"glDeleteBuffers");L(deleteVAOs,"glDeleteVertexArrays");L(deleteProgram,"glDeleteProgram");
#undef L
const char* vs="#version 330 compatibility\nlayout(location=0) in vec3 p; uniform mat4 mvp; void main(){gl_Position=mvp*vec4(p,1.0);}";
const char* fs="#version 330 compatibility\nuniform vec3 tint; out vec4 color; void main(){color=vec4(tint,1.0);}";
auto compile=[&](GLenum t,const char* src){GLuint sh=createShader(t);shaderSource(sh,1,&src,nullptr);compileShader(sh);GLint ok=0;getShader(sh,GL_COMPILE_STATUS,&ok);if(!ok){char log[1024]{};shaderLog(sh,1024,nullptr,log);std::cerr<<log<<"\\n";return GLuint(0);}return sh;};
GLuint a=compile(GL_VERTEX_SHADER,vs),b=compile(GL_FRAGMENT_SHADER,fs);if(!a||!b)return false;
program=createProgram();attach(program,a);attach(program,b);link(program);deleteShader(a);deleteShader(b);GLint ok=0;getProgram(program,GL_LINK_STATUS,&ok);if(!ok){char log[1024]{};programLog(program,1024,nullptr,log);std::cerr<<log<<"\\n";return false;}
mvpLoc=uniformLoc(program,"mvp");colorLoc=uniformLoc(program,"tint");genVAO(1,&vao);genBuf(1,&vbo);ready=true;return true;
}
void draw(const std::vector<float>& data,float r,float g,float b){
if(!ready||data.empty())return;GLfloat mv[16],pr[16],mvp[16];glGetFloatv(GL_MODELVIEW_MATRIX,mv);glGetFloatv(GL_PROJECTION_MATRIX,pr);
for(int c=0;c<4;++c)for(int row=0;row<4;++row){mvp[c*4+row]=0;for(int k=0;k<4;++k)mvp[c*4+row]+=pr[k*4+row]*mv[c*4+k];}
use(program);uniformMat(mvpLoc,1,GL_FALSE,mvp);uniform3(colorLoc,r,g,b);bindVAO(vao);bindBuf(GL_ARRAY_BUFFER,vbo);bufData(GL_ARRAY_BUFFER,std::ptrdiff_t(data.size()*sizeof(float)),data.data(),GL_DYNAMIC_DRAW);enableAttr(0);attrPtr(0,3,GL_FLOAT,GL_FALSE,3*sizeof(float),nullptr);drawArrays(GL_TRIANGLES,0,GLsizei(data.size()/3));bindVAO(0);use(0);
}
};
}
