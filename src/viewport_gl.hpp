#pragma once

#include "viewport_core.hpp"
#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>

namespace nwras::view::gl {

inline void applyCameraMatrices(const CameraState& camera,int width,int height) {
    const int safeWidth=std::max(width,1);
    const int safeHeight=std::max(height,1);
    const float aspect=float(safeWidth)/float(safeHeight);
    const float top=camera.nearPlane*std::tan(camera.fieldOfViewDegrees*3.14159265358979323846f/360.0f);
    const float right=top*aspect;

    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glFrustum(-right,right,-top,top,camera.nearPlane,camera.farPlane);

    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glTranslatef(0.0f,camera.targetYOffset,-camera.distance);
    glRotatef(camera.pitchDegrees,1.0f,0.0f,0.0f);
    glRotatef(camera.yawDegrees,0.0f,1.0f,0.0f);
}

inline void beginSceneViewport(int x,int y,int width,int height,const CameraState& camera) {
    glViewport(x,y,std::max(width,1),std::max(height,1));
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glDepthFunc(GL_LEQUAL);
    applyCameraMatrices(camera,width,height);
}

inline void restoreOverlayDepthState() {
    glDepthFunc(GL_LESS);
    glDepthMask(GL_TRUE);
    glEnable(GL_DEPTH_TEST);
}

} // namespace nwras::view::gl
