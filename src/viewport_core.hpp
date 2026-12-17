#pragma once

#include <algorithm>
#include <cmath>

namespace nwras::view {

struct CameraState {
    float yawDegrees= -35.0f;
    float pitchDegrees=28.0f;
    float distance=9.0f;
    float targetYOffset=-0.25f;
    float fieldOfViewDegrees=45.0f;
    float nearPlane=0.1f;
    float farPlane=100.0f;
};

struct Vec3 {
    float x=0.0f;
    float y=0.0f;
    float z=0.0f;
};

struct CameraSpacePoint {
    float x=0.0f;
    float y=0.0f;
    float z=0.0f;
};

struct ProjectedPoint {
    float x=-1000.0f;
    float y=-1000.0f;
    float depth=0.0f;
    bool visible=false;
};

inline CameraSpacePoint toCameraSpace(const CameraState& camera,const Vec3& point) {
    constexpr float pi=3.14159265358979323846f;
    const float yaw=camera.yawDegrees*pi/180.0f;
    const float pitch=camera.pitchDegrees*pi/180.0f;
    const float x=std::cos(yaw)*point.x+std::sin(yaw)*point.z;
    const float z1=-std::sin(yaw)*point.x+std::cos(yaw)*point.z;
    const float y=std::cos(pitch)*point.y-std::sin(pitch)*z1+camera.targetYOffset;
    const float z=std::sin(pitch)*point.y+std::cos(pitch)*z1-camera.distance;
    return {x,y,z};
}

inline ProjectedPoint project(const CameraState& camera,const Vec3& point,
                              int width,int height,int viewportX=0,int viewportY=0) {
    constexpr float pi=3.14159265358979323846f;
    const CameraSpacePoint p=toCameraSpace(camera,point);
    if(width<=0||height<=0||p.z>=-camera.nearPlane||p.z<=-camera.farPlane)
        return {};
    const float aspect=float(width)/float(height);
    const float focal=1.0f/std::tan(camera.fieldOfViewDegrees*pi/360.0f);
    const float inverseDepth=1.0f/(-p.z);
    return {
        float(viewportX)+float(width)*0.5f+(focal/aspect*p.x*inverseDepth)*float(width)*0.5f,
        float(viewportY)+float(height)*0.5f-(focal*p.y*inverseDepth)*float(height)*0.5f,
        p.z,
        true
    };
}

inline void orbit(float& yawDegrees,float& pitchDegrees,float deltaX,float deltaY) {
    yawDegrees+=deltaX*0.45f;
    pitchDegrees=std::clamp(pitchDegrees+deltaY*0.35f,-85.0f,85.0f);
}

inline void dolly(float& distance,float scrollDelta) {
    distance=std::clamp(distance-scrollDelta*0.7f,3.0f,35.0f);
}

} // namespace nwras::view
