#include "json_serialize.hpp"

void to_json(json& j, const Object& o)
{
    j = json({
        {"visible", o.visible}, {"casts_shadow",o.casts_shadow},{"receives_shadow",o.receives_shadow},
        {"center",   o.center           },
        {"scaling",  o.scaling          },
        {"rotation", o.rotation.coeffs()},
        {"velocity", o.velocity         },
        {"force",    o.force            },
        {"mass",     o.mass             },
    });
    const auto& m=dynamic_cast<const PhongMaterial&>(*o.material);
    j["surface_material"]={{"ambient",m.ambient},{"diffuse",m.diffuse},{"specular",m.specular},{"shininess",m.shininess},{"opacity",m.opacity},{"surface",m.surface},{"name",m.name},{"diffuse_texture",m.diffuse_texture},{"absorption",m.absorption},{"thickness_scale",m.thickness_scale},{"metallic",m.metallic},{"transmission",m.transmission},{"roughness",m.roughness},{"ior",m.ior},{"normal_strength",m.normal_strength},{"normal_map",m.normal_map},{"roughness_map",m.roughness_map}};
}

void from_json(const json& j, Object& o)
{
    o.visible=j.value("visible",true);o.casts_shadow=j.value("casts_shadow",true);o.receives_shadow=j.value("receives_shadow",true);
    if(j.contains("surface_material")){
        const auto& p=j.at("surface_material");auto& m=dynamic_cast<PhongMaterial&>(*o.material);
        for(auto item:{std::pair{"ambient",&m.ambient},std::pair{"diffuse",&m.diffuse},std::pair{"specular",&m.specular}})if(p.contains(item.first))p.at(item.first).get_to(*item.second);
        m.shininess=p.value("shininess",m.shininess);m.opacity=p.value("opacity",m.opacity);m.surface=p.value("surface",m.surface);m.name=p.value("name",m.name);m.diffuse_texture=p.value("diffuse_texture",m.diffuse_texture);
        if(p.contains("absorption"))p.at("absorption").get_to(m.absorption);m.thickness_scale=p.value("thickness_scale",-1.0f);m.metallic=p.value("metallic",-1.0f);m.transmission=p.value("transmission",-1.0f);m.roughness=p.value("roughness",-1.0f);m.ior=p.value("ior",1.48f);m.normal_strength=p.value("normal_strength",.5f);
        m.opacity=std::clamp(m.opacity,0.0f,1.0f);m.ior=std::clamp(m.ior,1.0f,3.0f);m.roughness=std::clamp(m.roughness,-1.0f,1.0f);m.metallic=std::clamp(m.metallic,-1.0f,1.0f);m.transmission=std::clamp(m.transmission,-1.0f,1.0f);m.absorption=m.absorption.cwiseMax(0.0f);m.normal_strength=std::clamp(m.normal_strength,0.0f,4.0f);
        m.normal_map=p.value("normal_map",std::string());m.roughness_map=p.value("roughness_map",std::string());
    }
    j.at("center").get_to(o.center);
    j.at("scaling").get_to(o.scaling);
    o.rotation = Eigen::Quaternionf(j.at("rotation").get<Eigen::Vector4f>());
    j.at("velocity").get_to(o.velocity);
    j.at("force").get_to(o.force);
    j.at("mass").get_to(o.mass);
    if(!o.center.allFinite()||!o.scaling.allFinite()||o.scaling.minCoeff()<=0||!o.rotation.coeffs().allFinite()||o.rotation.norm()<1e-7f)throw std::runtime_error("Invalid object transform");
    o.scaling=o.scaling.cwiseMax(.0001f).cwiseMin(10000.0f);o.rotation.normalize();
}

void to_json(json& j, const Camera& c)
{
    j = json({
        {"perspective", c.perspective},{"ortho_height",c.ortho_height},{"world_up",c.world_up},
        {"position",      c.position     },
        {"target",        c.target       },
        {"near_plane",    c.near_plane   },
        {"far_plane",     c.far_plane    },
        {"fov_y_degrees", c.fov_y_degrees},
        {"aspect_ratio",  c.aspect_ratio },
    });
}

void from_json(const json& j, Camera& c)
{
    c.perspective=j.value("perspective",false);c.ortho_height=j.value("ortho_height",-1.0f);
    c.world_up=Eigen::Vector3f(0,1,0);if(j.contains("world_up"))j.at("world_up").get_to(c.world_up);c.last_forward=Eigen::Vector3f::Zero();
    j.at("position").get_to(c.position);
    j.at("target").get_to(c.target);
    j.at("near_plane").get_to(c.near_plane);
    j.at("far_plane").get_to(c.far_plane);
    j.at("fov_y_degrees").get_to(c.fov_y_degrees);
    j.at("aspect_ratio").get_to(c.aspect_ratio);c.sanitize();
}

void to_json(json& j, const Light& l)
{
    j = json({
        {"radius",l.radius},{"shadow_enabled",l.shadow_enabled},{"color", l.color}, {"enabled",l.enabled},
        {"position",  l.position },
        {"intensity", l.intensity},
    });
}

void from_json(const json& j, Light& l)
{
    if(j.contains("color"))j.at("color").get_to(l.color);
    l.enabled=j.value("enabled",true);l.radius=std::clamp(j.value("radius",.025f),0.0f,2.0f);l.shadow_enabled=j.value("shadow_enabled",true);
    j.at("position").get_to(l.position);
    j.at("intensity").get_to(l.intensity);
}
