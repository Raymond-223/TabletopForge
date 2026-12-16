#include "camera.h"

#include <cmath>
#include <algorithm>
#include <Eigen/Geometry>
#include "../utils/formatter.hpp"
#include <spdlog/spdlog.h>

#include "../utils/math.hpp"

using Eigen::Affine3f;
using Eigen::Matrix3f;
using Eigen::Matrix4f;
using Eigen::Quaternionf;
using Eigen::Vector3f;
using Eigen::Vector4f;

Camera::Camera(
    const Eigen::Vector3f& position, const Eigen::Vector3f& target, float near_plane,
    float far_plane, float fov_y_degrees, float aspect_ratio
) :
    position(position), target(target), near_plane(near_plane), far_plane(far_plane),
    fov_y_degrees(fov_y_degrees), aspect_ratio(aspect_ratio)
{
    world_up.x() = 0.0f;
    world_up.y() = 1.0f;
    world_up.z() = 0.0f;
}


void Camera::sanitize(){
    if(!position.allFinite())position=Vector3f(1,1,2);
    if(!target.allFinite())target=Vector3f::Zero();
    Vector3f d=position-target;float distance=d.norm();
    if(!std::isfinite(distance)||distance<.002f){position=target+Vector3f(0,0,.002f);distance=.002f;}
    if(distance>1000)position=target+d*(1000/distance);
    if(!std::isfinite(aspect_ratio)||aspect_ratio<=0)aspect_ratio=1;
    if(!std::isfinite(fov_y_degrees))fov_y_degrees=38;
    fov_y_degrees=std::clamp(fov_y_degrees,5.0f,120.0f);
    if(!std::isfinite(near_plane)||near_plane<.00001f)near_plane=.00001f;
    if(!std::isfinite(far_plane)||far_plane<=near_plane)far_plane=std::max(40.0f,near_plane+1);
    if(!std::isfinite(ortho_height)||ortho_height<=0)ortho_height=2*distance*std::tan(radians(fov_y_degrees)*.5f);
    ortho_height=std::clamp(ortho_height,.0001f,10000.0f);
}
Matrix4f Camera::view(){
    sanitize();const Vector3f forward=(target-position).normalized();
    if(!world_up.allFinite()||world_up.squaredNorm()<1e-8f)world_up=Vector3f(0,1,0);
    if(last_forward.squaredNorm()>.9f){
        if(last_forward.dot(forward)<-.9999f)world_up=Eigen::AngleAxisf(3.14159265359f,world_up.normalized())*world_up;
        else world_up=Quaternionf::FromTwoVectors(last_forward,forward)*world_up;
    }
    Vector3f up=world_up-forward*world_up.dot(forward);
    if(up.squaredNorm()<1e-8f){Vector3f hint=std::abs(forward.y())>.8f?Vector3f(0,0,-1):Vector3f(0,1,0);up=hint-forward*hint.dot(forward);}
    up.normalize();const Vector3f right=forward.cross(up).normalized();up=right.cross(forward).normalized();
    world_up=up;last_forward=forward;
    Matrix4f m=Matrix4f::Identity();m.block<1,3>(0,0)=right.transpose();m.block<1,3>(1,0)=up.transpose();m.block<1,3>(2,0)=-forward.transpose();
    m(0,3)=-right.dot(position);m(1,3)=-up.dot(position);m(2,3)=forward.dot(position);return m;
}
float Camera::view_height(){sanitize();return perspective?2*(position-target).norm()*std::tan(radians(fov_y_degrees)*.5f):ortho_height;}
void Camera::set_projection(bool use_perspective){
    sanitize();if(use_perspective==perspective)return;
    if(use_perspective){Vector3f d=(position-target).normalized();position=target+d*(ortho_height/(2*std::tan(radians(fov_y_degrees)*.5f)));}
    else ortho_height=view_height();
    perspective=use_perspective;
}
void Camera::orbit(const Quaternionf& rotation){
    sanitize();Quaternionf q=rotation.normalized();position=target+q*(position-target);world_up=q*world_up;last_forward=(target-position).normalized();
}
Matrix4f Camera::projection(){
    sanitize();Matrix4f m=Matrix4f::Zero();const float n=near_plane,f=far_plane;
    if(perspective){float sy=1/std::tan(radians(fov_y_degrees)*.5f);m(0,0)=sy/aspect_ratio;m(1,1)=sy;m(2,2)=-(f+n)/(f-n);m(2,3)=-2*f*n/(f-n);m(3,2)=-1;}
    else {m(0,0)=2/(ortho_height*aspect_ratio);m(1,1)=2/ortho_height;m(2,2)=-2/(f-n);m(2,3)=-(f+n)/(f-n);m(3,3)=1;}
    return m;
}
