#include <unordered_map>
#include "scene.h"

#include <string>
#include <filesystem>
#include <fstream>
#include <variant>

#include <Eigen/Core>
#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>
#include <assimp/material.h>
#include <nlohmann/json.hpp>

#include "../utils/kinetic_state.h"
#include "../utils/logger.h"
#include "../utils/json_serialize.hpp"
#include "../utils/rendering.hpp"

namespace fs = std::filesystem;
using Eigen::Matrix4f;
using Eigen::Vector3f;
using std::chrono::steady_clock;
using std::make_unique;
using std::size_t;
using std::string;
using std::string_view;
using time_point = std::chrono::time_point<std::chrono::steady_clock>;
using duration   = std::chrono::duration<float>;
using std::chrono::duration_cast;
using std::unique_ptr;
using namespace std::chrono_literals;
using nlohmann::json;
using std::monostate;

Vector3f Scene::initial_camera_pos(5.0f, 5.0f, 5.0f);
Vector3f Scene::initial_camera_target(0.0f, 0.0f, 0.0f);

Scene::Scene() :
    selected_object(nullptr),
    main_camera(
        Vector3f(1.0f, 2.0f, 3.0f), Vector3f(0.0f, 0.0f, 0.0f), 0.1f, 1000.0f, 45.0f, 0.75f
    ),
    camera(initial_camera_pos, initial_camera_target), during_animation(false)
{
    constexpr float  far_distance = 1e3;
    constexpr size_t n_baselines  = 1'000;
    constexpr float  baseline_gap = 1.0f;

    logger = get_logger("Scene");

    logger->info("Initialize axis and ground grid");
    x_axis.name = "x Axis";
    x_axis.add_line({0.0f, 0.0f, 0.0f}, {far_distance, 0.0f, 0.0f});
    x_axis.color    = Vector3f(RGB_COLOR(226, 53, 79));
    x_axis.modified = true;
    ground_grid.add_line({0.0f, 0.0f, 0.0f}, {-far_distance, 0.0f, 0.0f});
    y_axis.name = "y Axis";
    y_axis.add_line({0.0f, 0.0f, 0.0f}, {0.0f, far_distance, 0.0f});
    y_axis.color    = Vector3f(RGB_COLOR(131, 204, 6));
    y_axis.modified = true;
    z_axis.name     = "z Axis";
    z_axis.add_line({0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, far_distance});
    z_axis.color = Vector3f(RGB_COLOR(43, 134, 232));
    ground_grid.add_line({0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, -far_distance});
    z_axis.modified = true;

    ground_grid.name = "Ground";
    // Here we start from 1 to skip the baselines overlapped with axes.
    for (size_t i = 1; i < n_baselines; ++i) {
        ground_grid.add_line(
            {-far_distance, 0.0f, -baseline_gap * i}, {far_distance, 0.0f, -baseline_gap * i}
        );
        ground_grid.add_line(
            {-far_distance, 0.0f, baseline_gap * i}, {far_distance, 0.0f, baseline_gap * i}
        );
        ground_grid.add_line(
            {-baseline_gap * i, 0.0f, -far_distance}, {-baseline_gap * i, 0.0f, far_distance}
        );
        ground_grid.add_line(
            {baseline_gap * i, 0.0f, -far_distance}, {baseline_gap * i, 0.0f, far_distance}
        );
    }
    ground_grid.color    = Vector3f(RGB_COLOR(68, 68, 68));
    ground_grid.modified = true;

    highlighted_element.name      = "Highlighted Element";
    highlighted_element.modified  = true;
    highlighted_halfedge.name     = "Highlighted Halfedge";
    highlighted_halfedge.modified = true;
    picking_ray.name              = "Picking Ray";
    picking_ray.color             = default_wireframe_color;
    picking_ray.modified          = true;
    selected_element              = monostate();
    arrows.name                   = "Scene Arrows";
    arrows.color                  = highlight_wireframe_color;
    arrows.modified               = true;
    camera_wireframe.name         = "Camera Wireframe";
    camera_wireframe.color        = default_wireframe_color;
    camera_wireframe.modified     = true;
    light_indicator.name          = "Lights";
    light_indicator.positions.emplace_back(0.0f, 0.0f, 0.0f);
    light_indicator.positions.emplace_back(0.1f, 0.0f, 0.0f);
    light_indicator.positions.emplace_back(-0.1f, 0.0f, 0.0f);
    light_indicator.positions.emplace_back(0.0f, 0.1f, 0.0f);
    light_indicator.positions.emplace_back(0.0f, -0.1f, 0.0f);
    light_indicator.positions.emplace_back(0.0f, 0.0f, 0.1f);
    light_indicator.positions.emplace_back(0.0f, 0.0f, -0.1f);
    light_indicator.modified = true;
}

bool Scene::import_model(const string& file_path)
{
    fs::path path(file_path);
    string   group_name = path.stem().generic_string();
    groups.push_back(make_unique<Group>(group_name));
    Group& group   = *(groups.back());
    bool   success = group.load_models(file_path);
    if (!success) {
        logger->warn("fail to import the specified file into current scene");
        groups.erase(groups.end() - 1);
        return false;
    }
    logger->debug("group \"{}\" has beed added into the current scene", group_name);
    return true;
}

bool Scene::save(const string_view directory){
    last_error.clear();fs::path base=fs::absolute(fs::path(directory)).lexically_normal();
    const auto tag=std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    fs::path stage=base.parent_path()/(".scene-save-"+tag),backup=base.parent_path()/(".scene-backup-"+tag);
    struct Paths {std::vector<std::pair<std::string*,std::string>> values;~Paths(){for(auto& v:values)*v.first=v.second;}} restore;
    auto clean=[&](const fs::path& p){if(p.parent_path()==base.parent_path()&&(p.filename().string().starts_with(".scene-save-")||p.filename().string().starts_with(".scene-backup-")))fs::remove_all(p);};
    bool old_moved=false;
    try{
        if(base==base.root_path()||base.filename().empty())throw std::runtime_error("Refusing to save at filesystem root");
        fs::create_directories(base.parent_path());fs::create_directory(stage);fs::create_directory(stage/"textures");
        main_camera.sanitize();camera.sanitize();for(auto& g:groups){if(!g->translation.allFinite()||!g->pivot.allFinite()||!g->scale.allFinite()||g->scale.minCoeff()<=0||!g->rotation.coeffs().allFinite()||g->rotation.norm()<1e-7f)throw std::runtime_error("Cannot save invalid asset transform");}
        size_t resource_id=0;std::unordered_map<std::string,std::string> copied;
        for_each_object([&](Object& o){auto& mat=dynamic_cast<PhongMaterial&>(*o.material);
            for(std::string* path:{&mat.diffuse_texture,&mat.normal_map,&mat.roughness_map})if(!path->empty()){
                restore.values.emplace_back(path,*path);fs::path src=fs::absolute(fs::path(*path)).lexically_normal();
                if(!fs::is_regular_file(src))throw std::runtime_error("Missing texture: "+*path);
                if(copied.contains(src.generic_string()))*path=copied[src.generic_string()];else{fs::path dst=stage/"textures"/(std::to_string(resource_id++)+src.extension().string());fs::copy_file(src,dst,fs::copy_options::overwrite_existing);*path=dst.generic_string();copied[src.generic_string()]=*path;}
            }
        });
        json data={{"enable_reflections",enable_reflections},{"enable_ao",enable_ao},{"quality",quality},{"debug_mode",debug_mode},{"main_camera",main_camera},{"camera",camera},{"lights",lights},{"ambient_strength",ambient_strength},{"environment_strength",environment_strength},{"enable_shadows",enable_shadows},{"groups",json::array()}};
        for(size_t i=0;i<groups.size();++i){auto& group=groups[i];std::string filename=std::format("asset_{:02d}.obj",i);
            if(!group->save_models((stage/filename).generic_string()))throw std::runtime_error("Asset export failed: "+group->name);
            json info=group->dump_metadata();for(auto& o:info["objects_info"]){auto& m=o["surface_material"];for(const char* key:{"diffuse_texture","normal_map","roughness_map"})if(m.contains(key)&&!m[key].get<std::string>().empty())m[key]=fs::relative(m[key].get<std::string>(),stage).generic_string();}
            data["groups"].push_back({{"filename",filename},{"metadata",info}});
        }
        std::ofstream file(stage/"metadata.json",std::ios::binary|std::ios::trunc);if(!file)throw std::runtime_error("Cannot open metadata output");file<<data.dump(2);file.flush();if(!file)throw std::runtime_error("Metadata write failed");file.close();
        if(fs::exists(base)){if(!fs::is_directory(base))throw std::runtime_error("Destination is not a directory");fs::rename(base,backup);old_moved=true;}
        fs::rename(stage,base);for(auto& v:restore.values)*v.first=(base/fs::relative(*v.first,stage)).generic_string();restore.values.clear();if(old_moved){std::error_code ec;fs::remove_all(backup,ec);if(ec)logger->warn("Committed save; old backup retained: {}",backup.generic_string());}logger->info("Scene save committed: {}",base.generic_string());return true;
    }catch(const std::exception& e){last_error=e.what();logger->error("Save failed; original scene preserved: {}",last_error);
        try{if(old_moved&&!fs::exists(base))fs::rename(backup,base);if(fs::exists(stage))clean(stage);}catch(...){}
        return false;
    }
}

bool Scene::load(const string_view directory){
    last_error.clear();
    try{
        fs::path base=fs::absolute(fs::path(directory)).lexically_normal();std::ifstream file(base/"metadata.json",std::ios::binary);if(!file)throw std::runtime_error("Cannot open scene metadata");
        json data;file>>data;
        Camera staged_main=main_camera,staged_camera=camera;data.at("main_camera").get_to(staged_main);data.at("camera").get_to(staged_camera);
        std::list<Light> staged_lights;if(data.at("lights").size()>4)throw std::runtime_error("Maximum four realtime lights supported");
        for(const auto& info:data.at("lights")){Light light(Vector3f::Zero(),0);info.get_to(light);if(!light.position.allFinite()||!light.color.allFinite()||!std::isfinite(light.intensity))throw std::runtime_error("Invalid light parameters");staged_lights.push_back(light);}
        std::vector<std::unique_ptr<Group>> staged_groups;
        for(const auto& info:data.at("groups")){
            auto group=make_unique<Group>(info.at("metadata").at("name").get<std::string>());
            if(!group->load_models((base/info.at("filename").get<std::string>()).generic_string()))throw std::runtime_error("Asset import failed");
            auto metadata=info.at("metadata");
            for(auto& item:metadata["objects_info"]){if(item.contains("surface_material")){auto& material=item["surface_material"];for(const char* key:{"diffuse_texture","normal_map","roughness_map"})if(material.contains(key)&&!material[key].get<std::string>().empty()){
                fs::path p(material[key].get<std::string>());if(p.is_relative()){
                    fs::path candidate=base/p;if(fs::exists(candidate))p=candidate;else p=fs::absolute(p);
                }if(!fs::is_regular_file(p))throw std::runtime_error("Missing surface map: "+p.generic_string());material[key]=p.lexically_normal().generic_string();
            }}}
            group->load_metadata(metadata);staged_groups.push_back(std::move(group));
        }
        const float ambient=data.value("ambient_strength",.18f),environment=data.value("environment_strength",.25f);
        if(!std::isfinite(ambient)||!std::isfinite(environment))throw std::runtime_error("Invalid render settings");
        // Commit only after every asset, map, and metadata entry has been validated.
        enable_reflections=data.value("enable_reflections",true);enable_ao=data.value("enable_ao",true);quality=std::clamp(data.value("quality",1),0,2);debug_mode=std::clamp(data.value("debug_mode",0),0,7);groups.swap(staged_groups);lights.swap(staged_lights);main_camera=staged_main;camera=staged_camera;ambient_strength=ambient;environment_strength=environment;enable_shadows=data.value("enable_shadows",true);
        selected_object=nullptr;selected_group=nullptr;selected_element=monostate();halfedge_mesh.reset();during_animation=false;all_objects.clear();
        logger->info("Scene load committed: {}/{} group(s) imported",groups.size(),groups.size());return true;
    }catch(const std::exception& e){last_error=e.what();logger->error("Load failed; current scene preserved: {}",last_error);return false;}
}

void Scene::clear()
{
    selected_group=nullptr;selected_element=monostate();
    groups.clear();
    selected_object = nullptr;
    camera          = Camera(initial_camera_pos, initial_camera_target);
    lights.clear();
    halfedge_mesh    = nullptr;
    during_animation = false;
    all_objects.clear();
}

void Scene::start_simulation()
{
    if (during_animation) {
        return;
    }
    all_objects.clear();
    for_each_object([this](Object& object) -> void {
        object.backup     = {object.center, object.velocity, object.force / object.mass};
        object.prev_state = object.backup;
        all_objects.push_back(&object);
    });
    during_animation = true;
    last_update      = steady_clock::now();
}

void Scene::stop_simulation()
{
    during_animation = false;
}

void Scene::reset_simulation()
{
    if (during_animation) {
        stop_simulation();
    }
    for_each_object([](Object& object) -> void {
        object.center   = object.backup.position;
        object.velocity = object.backup.velocity;
    });
}

bool Scene::check_during_simulation()
{
    return during_animation;
}

void Scene::simulation_update()
{
    // 这次模拟的总时长不是上一帧的时长，而是上一帧时长与之前帧剩余时长的总和，
    // 即上次调用 simulation_update 到现在过了多久。

    // 以固定的时间步长 (time_step) 循环模拟物体运动，每模拟一步，模拟总时长就减去一个
    // time_step ，当总时长不够一个 time_step 时停止模拟。

    // 根据刚才模拟时间步的数量，更新最后一次调用 simulation_update 的时间 (last_update)。
}
