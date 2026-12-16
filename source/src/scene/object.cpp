#include "object.h"
#include "group.h"

#include <array>
#include <optional>
#include <format>

#include "../utils/ray.h"
#include "../utils/rendering.hpp"
#include "../simulation/solver.h"
#include "../utils/logger.h"

using Eigen::Matrix4f;
using Eigen::Quaternionf;
using Eigen::Vector3f;
using std::array;
using std::make_unique;
using std::optional;
using std::string;
using std::vector;

bool   Object::BVH_for_collision = false;
size_t Object::next_available_id = 0;
std::function<KineticState(const KineticState&, const KineticState&)> Object::step =
    forward_euler_step;

Object::Object(const string& object_name) :
    name(object_name), center(0.0f, 0.0f, 0.0f), scaling(1.0f, 1.0f, 1.0f),
    rotation(1.0f, 0.0f, 0.0f, 0.0f), velocity(0.0f, 0.0f, 0.0f), force(0.0f, 0.0f, 0.0f),
    mass(1.0f)
{
    visible  = true;
    modified = false;
    id       = next_available_id;
    ++next_available_id;
    material = make_unique<PhongMaterial>(
        Vector3f(0.0f, 0.0f, 0.0f), default_face_color, Vector3f(0.0f, 0.0f, 0.0f), 10.0f
    );
    bvh                      = make_unique<BVH>(mesh);
    BVH_boxes.name           = "BVH";
    BVH_boxes.color          = highlight_wireframe_color;
    const string logger_name = std::format("{} (Object ID: {})", name, id);
    logger                   = get_logger(logger_name);
}

Matrix4f Object::model() const
{
    Matrix4f result = Matrix4f::Identity();
    Vector3f safe=scaling;for(int i=0;i<3;++i)if(!std::isfinite(safe[i]))safe[i]=1;else safe[i]=std::clamp(safe[i],.001f,1000.0f);
    Quaternionf q=rotation;if(!q.coeffs().allFinite()||q.norm()<1e-8f)q=Quaternionf::Identity();
    result.block<3,3>(0,0) = q.normalized().toRotationMatrix() * safe.asDiagonal();
    result.block<3,1>(0,3) = center.allFinite()?center:Vector3f::Zero();
    return parent?parent->matrix()*result:result;
}

void Object::update(vector<Object*>& all_objects)
{
    // 首先调用 step 函数计下一步该物体的运动学状态。
    KineticState current_state{center, velocity, force / mass};
    KineticState next_state = step(prev_state, current_state);
    (void)next_state;
    // 将物体的位置移动到下一步状态处，但暂时不要修改物体的速度。
    // 遍历 all_objects，检查该物体在下一步状态的位置处是否会与其他物体发生碰撞。
    for (auto object: all_objects) {
        (void)object;

        // 检测该物体与另一物体是否碰撞的方法是：
        // 遍历该物体的每一条边，构造与边重合的射线去和另一物体求交，如果求交结果非空、
        // 相交处也在这条边的两个端点之间，那么该物体与另一物体发生碰撞。
        // 请时刻注意：物体 mesh 顶点的坐标都在模型坐标系下，你需要先将其变换到世界坐标系。
        for (size_t i = 0; i < mesh.edges.size(); ++i) {
            array<unsigned int, 2> v_indices = mesh.edges[i];
            (void)v_indices;
            // v_indices 中是这条边两个端点的索引，用这两个索引访问 Mesh::positions
            // 属性可以获得它们的坐标，进而用于构造射线。
            if (BVH_for_collision) {
            } else {
            }
            // 根据求交结果，判断该物体与另一物体是否发生了碰撞。
            // 如果发生碰撞，按动量定理计算两个物体碰撞后的速度，并将下一步状态的位置设为
            // current_state.position ，以避免重复碰撞。
        }
    }
    // 将上一步状态赋值为当前状态，并将物体更新到下一步状态。
}

void Object::rebuild_BVH()
{
    bvh->recursively_delete(bvh->root);
    bvh->build();
    BVH_boxes.clear();
    refresh_BVH_boxes(bvh->root);
}

void Object::refresh_BVH_boxes(BVHNode* node)
{
    if (node == nullptr) {
        return;
    }
    BVH_boxes.add_AABB(node->aabb.p_min, node->aabb.p_max);
    refresh_BVH_boxes(node->left);
    refresh_BVH_boxes(node->right);
}

bool Object::effective_visible() const{return visible&&(!parent||parent->visible);}
bool Object::effective_casts() const{return casts_shadow&&(!parent||parent->casts_shadow);}
bool Object::effective_receives() const{return receives_shadow&&(!parent||parent->receives_shadow);}

// Keep the official BVH builder. Traverse its local AABBs with a world-comparable
// ray parameter; do not rely on undocumented barycentric output from the binary library.
std::optional<Intersection> Object::intersect_world(const Ray& ray,bool accelerated) const{
    if(!effective_visible()||!ray.origin.allFinite()||!ray.direction.allFinite()||ray.direction.squaredNorm()<1e-15f)return std::nullopt;
    const Matrix4f world=model(),inv=world.inverse();Ray local{(inv*ray.origin.homogeneous()).hnormalized(),inv.block<3,3>(0,0)*ray.direction};
    std::optional<Intersection> result;float nearest=1e30f;
    auto triangle=[&](size_t index){const auto& f=mesh.faces[index];const Vector3f a=mesh.positions[f[0]],e1=mesh.positions[f[1]]-a,e2=mesh.positions[f[2]]-a,p=local.direction.cross(e2);float det=e1.dot(p);if(std::abs(det)<1e-14f)return;
        const Vector3f t=local.origin-a,q=t.cross(e1);float u=t.dot(p)/det,v=local.direction.dot(q)/det,d=e2.dot(q)/det;
        if(u<0||v<0||u+v>1||d<0||d>=nearest)return;Intersection h;h.t=d;h.face_index=index;h.barycentric_coord=Vector3f(1-u-v,u,v);h.normal=(inv.block<3,3>(0,0).transpose()*e1.cross(e2)).normalized();nearest=d;result=h;
    };
    auto traverse=[&](auto&& self,const BVHNode* node)->void{if(!node)return;float lo=0,hi=nearest;
        for(int axis=0;axis<3;++axis){float o=local.origin[axis],d=local.direction[axis];if(std::abs(d)<1e-15f){if(o<node->aabb.p_min[axis]-1e-7f||o>node->aabb.p_max[axis]+1e-7f)return;}
            else {float a=(node->aabb.p_min[axis]-o)/d,b=(node->aabb.p_max[axis]-o)/d;if(a>b)std::swap(a,b);lo=std::max(lo,a);hi=std::min(hi,b);if(lo>hi+1e-7f)return;}}
        if(!node->left&&!node->right){if(node->face_idx<mesh.faces.size())triangle(node->face_idx);return;}self(self,node->left);self(self,node->right);
    };
    if(accelerated)traverse(traverse,bvh->root);else for(size_t i=0;i<mesh.faces.size();++i)triangle(i);return result;
}
