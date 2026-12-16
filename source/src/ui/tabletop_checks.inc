// Native validation: runs the same Camera, Group, import/export and official BVH as the application.
#include <filesystem>
#include <limits>
static void tabletop_core_checks(Scene& scene,const char* destination){
    json report;report["suite"]="native M1";report["tests"]=json::array();int failed=0;
    auto check=[&](const char* name,bool ok,double error=0){report["tests"].push_back({{"name",name},{"status",ok?"PASS":"FAIL"},{"max_error",error}});if(!ok)++failed;};
    Camera c=scene.main_camera;c.view();const auto start=c.position;const auto up=c.world_up;const float distance=(c.position-c.target).norm();float orth=0,dist=0,jump=0;Eigen::Matrix3f prev=c.view().block<3,3>(0,0);
    for(int i=0;i<1440;++i){c.orbit(Eigen::Quaternionf(Eigen::AngleAxisf(3.14159265359f/720,Eigen::Vector3f::UnitX())));auto view=c.view();Eigen::Matrix3f basis=view.block<3,3>(0,0);orth=std::max(orth,(basis*basis.transpose()-Eigen::Matrix3f::Identity()).norm());dist=std::max(dist,std::abs((c.position-c.target).norm()-distance));jump=std::max(jump,(basis-prev).norm());prev=basis;}
    check("continuous 360 pole orbit / orthonormal basis",orth<1e-5&&jump<.02,orth);check("orbit distance invariant",dist<.0002,dist);check("closed orbit pose",(c.position-start).norm()<.0002&&(c.world_up-up).norm()<.0002,(c.position-start).norm());
    bool finite=true,clipped=true;for(bool perspective:{false,true})for(float fov:{15.f,38.f,60.f,90.f}){c.perspective=perspective;c.fov_y_degrees=fov;auto vp=c.projection()*c.view();finite=finite&&vp.allFinite();Eigen::Vector3f behind=c.position+(c.position-c.target).normalized();Eigen::Vector4f p=vp*behind.homogeneous();clipped=clipped&&(p.w()<=0||std::abs(p.z())>p.w());}check("perspective/ortho finite, camera rear clipped",finite&&clipped);
    c.position=c.target;c.aspect_ratio=0;c.near_plane=-1;c.far_plane=-2;c.fov_y_degrees=std::numeric_limits<float>::quiet_NaN();check("invalid camera repaired",c.view().allFinite()&&c.projection().allFinite());
    c=scene.main_camera;c.set_projection(false);auto a=screen_ray(c,800,600,100,100),b=screen_ray(c,800,600,700,500);check("orthographic rays parallel",(a.direction-b.direction).norm()<1e-5,(a.direction-b.direction).norm());float h=c.view_height();c.set_projection(true);check("projection switch preserves target scale",std::abs(c.view_height()-h)<1e-5,std::abs(c.view_height()-h));
    size_t rays=0,hits=0;float ray_error=0,matrix_error=0;bool all_hits=true;
    for(auto& gp:scene.groups){auto& g=*gp;if(g.name=="ground")continue;const auto t=g.translation,scale=g.scale;const auto q=g.rotation;
        for(int k=0;k<6;++k){g.translation=t+Eigen::Vector3f(.1f*k,.03f*k,-.05f*k);g.rotation=Eigen::Quaternionf(Eigen::AngleAxisf(k*1.57079632679f,Eigen::Vector3f(1,2,3).normalized()))*q;g.scale=scale.cwiseProduct(k==5?Eigen::Vector3f(.5f,2,1.3f):Eigen::Vector3f::Constant(k%2?2.f:.5f));
            for(auto& op:g.objects){auto& o=*op;Eigen::Matrix4f local=Eigen::Matrix4f::Identity();local.block<3,3>(0,0)=o.rotation.toRotationMatrix()*o.scaling.asDiagonal();local.block<3,1>(0,3)=o.center;matrix_error=std::max(matrix_error,(o.model()-g.matrix()*local).norm());
                if(o.mesh.faces.empty())continue;const auto& f=o.mesh.faces[o.mesh.faces.size()/2];Eigen::Vector3f p[3];for(int j=0;j<3;++j)p[j]=(o.model()*o.mesh.positions[f[j]].homogeneous()).hnormalized();Eigen::Vector3f normal=(p[1]-p[0]).cross(p[2]-p[0]);if(normal.norm()<1e-8f)continue;normal.normalize();Eigen::Vector3f center=(p[0]+p[1]+p[2])/3;Ray ray{center+normal*.037f,-normal};auto actual=o.intersect_world(ray),reference=o.intersect_world(ray,false);++rays;
                // Independent world-space Moller-Trumbore reference.
                float best=1e20f;for(const auto& face:o.mesh.faces){Eigen::Vector3f v[3];for(int j=0;j<3;++j)v[j]=(o.model()*o.mesh.positions[face[j]].homogeneous()).hnormalized();Eigen::Vector3f e1=v[1]-v[0],e2=v[2]-v[0],pv=ray.direction.cross(e2);float det=e1.dot(pv);if(std::abs(det)<1e-12f)continue;Eigen::Vector3f tv=ray.origin-v[0];float u=tv.dot(pv)/det;if(u<-.00001f||u>1.00001f)continue;Eigen::Vector3f qv=tv.cross(e1);float vv=ray.direction.dot(qv)/det;if(vv<-.00001f||u+vv>1.00001f)continue;float d=e2.dot(qv)/det;if(d>=0)best=std::min(best,d);}
                if(actual&&reference&&best<1e19f){++hits;ray_error=std::max(ray_error,std::max(std::abs(actual->t-best),std::abs(actual->t-reference->t)));}else all_hits=false;
            }
        }g.translation=t;g.scale=scale;g.rotation=q;
    }
    check("asset children share parent world transform",matrix_error<1e-6,matrix_error);check("BVH vs independent world triangles, transformed/nonuniform",all_hits&&hits>100&&ray_error<.0001,ray_error);report["rays"]=rays;report["hits"]=hits;
    auto camera_before=scene.main_camera.position;auto group_count=scene.groups.size();check("failed load preserves scene",!scene.load("__missing_tabletop_scene__")&&scene.groups.size()==group_count&&(scene.main_camera.position-camera_before).norm()==0);
    namespace fs=std::filesystem;fs::path out=fs::absolute(destination);fs::create_directories(out);std::ofstream(out/"not_a_directory")<<"keep";
    check("failed save reports failure and keeps original file",!scene.save((out/"not_a_directory").string())&&fs::is_regular_file(out/"not_a_directory"));
    std::vector<json> before;for(auto& g:scene.groups)before.push_back(g->dump_metadata());
    bool saved=scene.save((out/"roundtrip").string());Scene loaded;bool restored=saved&&loaded.load((out/"roundtrip").string());check("portable staged save / reload",restored);
    bool equal=restored&&loaded.groups.size()==scene.groups.size();float geometry_error=0;
    if(equal)for(size_t gi=0;gi<scene.groups.size();++gi){auto& ga=*scene.groups[gi];auto& gb=*loaded.groups[gi];equal=equal&&ga.objects.size()==gb.objects.size();if(!equal)break;
        for(size_t oi=0;oi<ga.objects.size();++oi){auto& oa=*ga.objects[oi];auto& ob=*gb.objects[oi];equal=equal&&oa.mesh.faces.size()==ob.mesh.faces.size()&&oa.mesh.positions.size()==ob.mesh.positions.size();if(!equal)break;for(size_t vi=0;vi<oa.mesh.positions.size();++vi)geometry_error=std::max(geometry_error,(oa.mesh.positions[vi]-ob.mesh.positions[vi]).norm());if(oa.mesh.normals.size()!=ob.mesh.normals.size()||oa.mesh.texcoords.size()!=ob.mesh.texcoords.size())equal=false;else{for(size_t vi=0;vi<oa.mesh.normals.size();++vi)geometry_error=std::max(geometry_error,(oa.mesh.normals[vi]-ob.mesh.normals[vi]).norm());for(size_t vi=0;vi<oa.mesh.texcoords.size();++vi)geometry_error=std::max(geometry_error,(oa.mesh.texcoords[vi]-ob.mesh.texcoords[vi]).norm());}equal=equal&&(ga.matrix()-gb.matrix()).norm()<1e-6f;auto ja=json(oa),jb=json(ob);for(auto key:{"diffuse_texture","normal_map","roughness_map"}){ja["surface_material"].erase(key);jb["surface_material"].erase(key);}equal=equal&&ja==jb;}
    }
    check("roundtrip geometry and all material/child attributes",equal&&geometry_error<1e-5,geometry_error);
    report["status"]=failed?"FAIL":"PASS";report["failures"]=failed;std::ofstream(out/"core.json")<<report.dump(2);std::exit(failed?2:0);
}
