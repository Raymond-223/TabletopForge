#include <chrono>
#include <fstream>
#include <cmath>
#include <algorithm>
#include <stb/stb_image.h>
#include "preview_renderer.h"

#include <cstring>
#include <array>
#include <memory>
#include <vector>
#include <unordered_set>
#include <variant>

#include <Eigen/Core>

#include "../utils/logger.h"
#include "../utils/math.hpp"

using Eigen::Matrix4f;
using Eigen::Vector3f;
using std::array;
using std::holds_alternative;
using std::make_unique;
using std::memcpy;
using std::size_t;
using std::unique_ptr;
using std::unordered_map;
using std::unordered_set;
using std::vector;

// Conservative BVH-root bounds test. Fully clipped meshes need no draw call;
// corners are transformed with the same world/view/projection as the shaders.
static bool inside_frustum(const Object& object,const Matrix4f& vp){
    if(!object.bvh||!object.bvh->root)return true;const auto& box=object.bvh->root->aabb;
    const Matrix4f matrix=vp*object.model();unsigned int outside=63;
    for(int corner=0;corner<8;++corner){Eigen::Vector4f p;for(int axis=0;axis<3;++axis)p[axis]=(corner&(1<<axis))?box.p_max[axis]:box.p_min[axis];p.w()=1;const Eigen::Vector4f c=matrix*p;unsigned int mask=0;
        for(int axis=0;axis<3;++axis){if(c[axis]<-c.w()-.00001f)mask|=1u<<(axis*2);if(c[axis]>c.w()+.00001f)mask|=1u<<(axis*2+1);}outside&=mask;}
    return outside==0;
}

PreviewRenderer::PreviewRenderer()
{
    logger = get_logger("PreviewRenderer");
}

void PreviewRenderer::compile_shaders()
{
    primitive_shader = make_unique<Shader>(logger);
    primitive_shader->load_vertex_shader("resources/shaders/primitive.vert");
    primitive_shader->load_fragment_shader("resources/shaders/copy-color.frag");
    if (!primitive_shader->compile()) {
        logger->critical("Failed to compile primitive shader");
    }
    phong_shader = make_unique<Shader>(logger);
    phong_shader->load_vertex_shader("resources/shaders/phong.vert");
    phong_shader->load_fragment_shader("resources/shaders/tabletop.frag");
    if (!phong_shader->compile()) {
        throw std::runtime_error("Material shader compilation failed");
    }
    shadow_shader=make_unique<Shader>(logger);
    shadow_shader->load_vertex_shader("resources/shaders/shadow.vert");
    shadow_shader->load_fragment_shader("resources/shaders/shadow.frag");
    if(!shadow_shader->compile())logger->critical("Shadow shader compilation failed");
    glGenQueries(12,&timer_queries[0][0]);environment_shader=make_unique<Shader>(logger);environment_shader->load_vertex_shader("resources/shaders/fullscreen.vert");environment_shader->load_fragment_shader("resources/shaders/environment.frag");if(!environment_shader->compile())throw std::runtime_error("Environment shader compilation failed");
    thickness_shader=make_unique<Shader>(logger);thickness_shader->load_vertex_shader("resources/shaders/phong.vert");thickness_shader->load_fragment_shader("resources/shaders/thickness.frag");if(!thickness_shader->compile())throw std::runtime_error("Thickness shader compilation failed");glGenFramebuffers(1,&back_fbo);glGenTextures(1,&back_color);glGenTextures(1,&scene_depth);glGenRenderbuffers(1,&back_depth);
    tonemap_shader=make_unique<Shader>(logger);tonemap_shader->load_vertex_shader("resources/shaders/fullscreen.vert");tonemap_shader->load_fragment_shader("resources/shaders/tonemap.frag");if(!tonemap_shader->compile())throw std::runtime_error("Tonemap compilation failed");
    glGenFramebuffers(1,&reflection_fbo);glGenRenderbuffers(1,&reflection_depth);glGenRenderbuffers(1,&probe_depth);glGenTextures(1,&planar_color);
    glGenFramebuffers(1,&hdr_fbo);glGenTextures(1,&hdr_color);glGenRenderbuffers(1,&hdr_depth);glGenVertexArrays(1,&fullscreen_vao);
    glGenTextures(1,&scene_color);
    glGenFramebuffers(1,&shadow_fbo);glGenTextures(4,shadow_depth.data());glGenTextures(4,shadow_trans.data());
    if(const char* res=std::getenv("TABLETOP_SHADOW_SIZE"))shadow_size=std::clamp(std::atoi(res),128,2048);
    for(int i=0;i<4;++i)for(int type=0;type<2;++type){glBindTexture(GL_TEXTURE_CUBE_MAP,type?shadow_trans[i]:shadow_depth[i]);for(int face=0;face<6;++face)glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X+face,0,type?GL_RGBA32F:GL_DEPTH_COMPONENT24,shadow_size,shadow_size,0,type?GL_RGBA:GL_DEPTH_COMPONENT,GL_FLOAT,nullptr);glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_MAG_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_WRAP_R,GL_CLAMP_TO_EDGE);}
    glEnable(GL_TEXTURE_CUBE_MAP_SEAMLESS);

}

void PreviewRenderer::delete_shaders()
{
    for(auto& p:probes)glDeleteTextures(1,&p.second.texture);probes.clear();glDeleteFramebuffers(1,&reflection_fbo);glDeleteRenderbuffers(1,&reflection_depth);glDeleteRenderbuffers(1,&probe_depth);glDeleteTextures(1,&planar_color);
    glDeleteQueries(12,&timer_queries[0][0]);environment_shader.reset();
    thickness_shader.reset();glDeleteFramebuffers(1,&back_fbo);glDeleteTextures(1,&back_color);glDeleteTextures(1,&scene_depth);glDeleteRenderbuffers(1,&back_depth);
    tonemap_shader.reset();glDeleteFramebuffers(1,&hdr_fbo);glDeleteTextures(1,&hdr_color);glDeleteRenderbuffers(1,&hdr_depth);glDeleteVertexArrays(1,&fullscreen_vao);
    shadow_shader.reset();
    if(shadow_fbo)glDeleteFramebuffers(1,&shadow_fbo);
    glDeleteTextures(4,shadow_depth.data());glDeleteTextures(4,shadow_trans.data());
    if(scene_color)glDeleteTextures(1,&scene_color);
    for(const auto& item:texture_cache)glDeleteTextures(1,&item.second);
    texture_cache.clear();
    primitive_shader.reset();
    phong_shader.reset();
}

void PreviewRenderer::delete_drawable_resources()
{
    general_meshes.clear();
    general_linesets.clear();
    overlay_meshes.clear();
    overlay_linesets.clear();
}

void PreviewRenderer::render(Scene& scene, WorkingMode mode, const DebugOptions& debug_options)
{
    const auto cpu_start=std::chrono::steady_clock::now();
    const int slot=timer_frame%4;if(timer_frame>=4)for(int stage=0;stage<3;++stage){GLint ready=0;glGetQueryObjectiv(timer_queries[stage][slot],GL_QUERY_RESULT_AVAILABLE,&ready);if(ready){GLuint64 ns=0;glGetQueryObjectui64v(timer_queries[stage][slot],GL_QUERY_RESULT,&ns);float ms=static_cast<float>(ns/1e6);if(stage==0)scene.shadow_ms=ms;else if(stage==1)scene.reflection_ms=ms;else scene.main_ms=ms;}}
    // Medium switches to preview resolution during asset/light edits and restores
    // still quality after ten unchanged frames. Camera-only orbit keeps its caches.
    static size_t last_edit_signature=0;static unsigned int last_edit_frame=0;size_t edit_signature=0;
    auto edit_hash=[&](float value){edit_signature^=std::hash<float>{}(value)+0x9e3779b9+(edit_signature<<6)+(edit_signature>>2);};
    scene.for_each_object([&](const Object& o){Matrix4f m=o.model();for(int i=0;i<16;++i)edit_hash(m.data()[i]);edit_hash(o.effective_visible()?1.f:0.f);});
    for(auto& l:scene.lights){for(float x:l.position)edit_hash(x);for(float x:l.color)edit_hash(x);edit_hash(l.intensity);edit_hash(l.radius);edit_hash(l.enabled?1.f:0.f);}
    if(last_edit_signature&&last_edit_signature!=edit_signature)last_edit_frame=timer_frame;last_edit_signature=edit_signature;
    int render_quality=scene.quality;if(scene.quality==1&&last_edit_frame>0&&timer_frame<last_edit_frame+10)render_quality=0;
    if(active_quality!=render_quality){active_quality=render_quality;shadow_size=render_quality==0?384:render_quality==1?512:1024;probe_size=render_quality==0?64:render_quality==1?128:256;if(const char* res=std::getenv("TABLETOP_SHADOW_SIZE"))shadow_size=std::clamp(std::atoi(res),128,2048);
        for(int i=0;i<4;++i)for(int type=0;type<2;++type){glBindTexture(GL_TEXTURE_CUBE_MAP,type?shadow_trans[i]:shadow_depth[i]);for(int f=0;f<6;++f)glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X+f,0,type?GL_RGBA32F:GL_DEPTH_COMPONENT24,shadow_size,shadow_size,0,type?GL_RGBA:GL_DEPTH_COMPONENT,GL_FLOAT,nullptr);}for(auto& p:probes)glDeleteTextures(1,&p.second.texture);probes.clear();shadow_signature=probe_signature=planar_signature=0;}
    size_t texture_signature=0;for(auto& g:scene.groups)texture_signature^=g->id+0x9e3779b9+(texture_signature<<6)+(texture_signature>>2);if(texture_signature!=texture_scene_signature){for(auto& t:texture_cache)glDeleteTextures(1,&t.second);texture_cache.clear();texture_scene_signature=texture_signature;}
    if (mode == WorkingMode::MODEL && scene.halfedge_mesh) {
        scene.halfedge_mesh->sync();
    }
    update_drawable_meshes(scene);
    update_drawable_linesets(scene);
    logger->trace("all render data has been transferred to GPU");

    GLint viewport[4];glGetIntegerv(GL_VIEWPORT,viewport);glBeginQuery(GL_TIME_ELAPSED,timer_queries[0][slot]);update_shadows(scene);glEndQuery(GL_TIME_ELAPSED);glBindFramebuffer(GL_FRAMEBUFFER,0);glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);
    const int render_width=std::max(1,viewport[2]),render_height=std::max(1,viewport[3]);
    if(hdr_w!=render_width||hdr_h!=render_height){hdr_w=render_width;hdr_h=render_height;
        for(unsigned int tex:{hdr_color,scene_color}){glBindTexture(GL_TEXTURE_2D,tex);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA16F,hdr_w,hdr_h,0,GL_RGBA,GL_FLOAT,nullptr);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);}
        glBindRenderbuffer(GL_RENDERBUFFER,hdr_depth);glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH_COMPONENT24,hdr_w,hdr_h);glBindFramebuffer(GL_FRAMEBUFFER,hdr_fbo);glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,hdr_color,0);glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,hdr_depth);if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)throw std::runtime_error("HDR framebuffer incomplete");
    }
    if(back_w!=hdr_w||back_h!=hdr_h){back_w=hdr_w;back_h=hdr_h;glBindTexture(GL_TEXTURE_2D,scene_depth);glTexImage2D(GL_TEXTURE_2D,0,GL_DEPTH_COMPONENT32F,hdr_w,hdr_h,0,GL_DEPTH_COMPONENT,GL_FLOAT,nullptr);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glBindTexture(GL_TEXTURE_2D,back_color);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA32F,hdr_w,hdr_h,0,GL_RGBA,GL_FLOAT,nullptr);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);glBindRenderbuffer(GL_RENDERBUFFER,back_depth);glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH_COMPONENT24,hdr_w,hdr_h);glBindFramebuffer(GL_FRAMEBUFFER,back_fbo);glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,back_color,0);glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,back_depth);if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)throw std::runtime_error("Backface framebuffer incomplete");}
    glBindFramebuffer(GL_FRAMEBUFFER,hdr_fbo);glViewport(0,0,hdr_w,hdr_h);glClearColor(.038f,.038f,.038f,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    glBeginQuery(GL_TIME_ELAPSED,timer_queries[1][slot]);update_reflections(scene,hdr_w,hdr_h);glEndQuery(GL_TIME_ELAPSED);glBeginQuery(GL_TIME_ELAPSED,timer_queries[2][slot]);glBindFramebuffer(GL_FRAMEBUFFER,hdr_fbo);glViewport(0,0,hdr_w,hdr_h);glClearColor(.038f,.038f,.038f,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
    // Current-frame opaque depth for indirect-only screen-space AO.
    if(scene.enable_ao){glColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);thickness_shader->use();thickness_shader->set_uniform("view_projection",Matrix4f(scene.main_camera.projection()*scene.main_camera.view()));thickness_shader->set_uniform("view_matrix",scene.main_camera.view());scene.for_each_object([&](const Object& o){if(!o.effective_visible()||dynamic_cast<const PhongMaterial&>(*o.material).opacity<.99f)return;thickness_shader->set_uniform("model",o.model());thickness_shader->set_uniform("normal_transform",Matrix4f(o.model().inverse().transpose()));auto* m=general_meshes[&o.mesh].get();m->VAO.bind();m->triangles.bind();glDrawElements(GL_TRIANGLES,static_cast<GLsizei>(m->triangles.data.size()),GL_UNSIGNED_INT,nullptr);});glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);glActiveTexture(GL_TEXTURE10);glBindTexture(GL_TEXTURE_2D,scene_depth);glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,0,0,hdr_w,hdr_h);glActiveTexture(GL_TEXTURE0);glClear(GL_DEPTH_BUFFER_BIT);}
    render_view(scene,scene.main_camera);
    const Matrix4f view_projection=scene.main_camera.projection()*scene.main_camera.view();
    // The primitive shader is used first to render primitives with a uniform color.
    primitive_shader->use();
    primitive_shader->set_uniform("view_projection", view_projection);
    primitive_shader->set_uniform("color", highlight_wireframe_color);
    unordered_set<const LineSet*> filtered_linesets = {&scene.camera_wireframe,&scene.ground_grid,&scene.x_axis,&scene.y_axis,&scene.z_axis};
    logger->trace("rendering indicators requiring depth test");
    scene.for_each_object([this, &debug_options, &filtered_linesets](const Object& object) -> void {
        const LineSet* boxes = &object.BVH_boxes;
        filtered_linesets.insert(boxes);
        if (debug_options.show_BVH) {
            const GL::DrawableLineSet* drawable_lineset = general_linesets[boxes].get();
            primitive_shader->set_uniform("model", object.model());
            drawable_lineset->VAO.bind();
            glDrawElements(
                GL_LINES, static_cast<GLsizei>(drawable_lineset->lines.data.size()),
                GL_UNSIGNED_INT, (void*)0
            );
        }
    });
    primitive_shader->set_uniform("color", scene.camera_wireframe.color);
    primitive_shader->set_uniform("model", Matrix4f(scene.camera.view().inverse()));
    const LineSet* camera = &scene.camera_wireframe;
    general_linesets[&scene.camera_wireframe]->VAO.bind();
    glDrawArrays(GL_POINTS, 0, static_cast<GLsizei>(camera->positions.size()));
    glDrawElements(
        GL_LINES, static_cast<GLsizei>(camera->n_lines() * 2), GL_UNSIGNED_INT, (void*)0
    );
    logger->trace("rendering general line sets");
    primitive_shader->set_uniform("model", I4f);
    for (const auto& [lineset, drawable_lineset]: general_linesets) {
        if (filtered_linesets.contains(lineset))
            continue;
        primitive_shader->set_uniform("color", lineset->color);
        drawable_lineset->VAO.bind();
        glDrawElements(
            GL_LINES, static_cast<GLsizei>(drawable_lineset->lines.data.size()), GL_UNSIGNED_INT,
            (void*)0
        );
    }

    const bool highlight_selected_object =
        mode == WorkingMode::LAYOUT || mode == WorkingMode::SIMULATE || mode == WorkingMode::MODEL;
    if (highlight_selected_object) {
        render_selected_object(scene, mode);
    }
    // Disable depth test to render indicators.
    logger->trace("rendering overlay indicators");
    glDisable(GL_DEPTH_TEST);
    if (mode == WorkingMode::RENDER) {
        const Mesh* light_indicator = &scene.light_indicator;
        primitive_shader->set_uniform("color", default_wireframe_color);
        for (const Light& light: scene.lights) {
            Matrix4f model          = Matrix4f::Identity();
            model.block<3, 1>(0, 3) = light.position;
            primitive_shader->set_uniform("model", model);
            overlay_meshes[light_indicator]->VAO.bind();
            glDrawArrays(GL_POINTS, 0, static_cast<GLsizei>(light_indicator->positions.size()));
        }
    }
    primitive_shader->set_uniform("model", I4f);
    primitive_shader->set_uniform("color", highlight_face_color);
    const Mesh*             element      = &scene.highlighted_element;
    const GL::DrawableMesh* overlay_mesh = overlay_meshes[element].get();
    if (holds_alternative<const Halfedge*>(scene.selected_element)) {
        const LineSet* halfedge = &scene.highlighted_halfedge;
        overlay_linesets[halfedge]->VAO.bind();
        glDrawElements(
            GL_LINES, static_cast<GLsizei>(halfedge->n_lines() * 2), GL_UNSIGNED_INT, (void*)0
        );
    } else if (holds_alternative<Vertex*>(scene.selected_element)) {
        overlay_mesh->VAO.bind();
        glDrawArrays(GL_POINTS, 0, static_cast<GLsizei>(overlay_mesh->positions.count()));
    } else if (holds_alternative<Light*>(scene.selected_element)) {
        overlay_mesh->VAO.bind();
        const Light* light      = std::get<Light*>(scene.selected_element);
        Matrix4f     model      = Matrix4f::Identity();
        model.block<3, 1>(0, 3) = light->position;
        primitive_shader->set_uniform("model", model);
        overlay_mesh->VAO.bind();
        glDrawArrays(GL_POINTS, 0, static_cast<GLsizei>(overlay_mesh->positions.count()));
    } else if (holds_alternative<Edge*>(scene.selected_element)) {
        overlay_mesh->VAO.bind();
        overlay_mesh->edges.bind();
        glDrawElements(
            GL_LINES, static_cast<GLsizei>(overlay_mesh->edges.data.size()), GL_UNSIGNED_INT,
            (void*)0
        );
    } else if (holds_alternative<Face*>(scene.selected_element)) {
        overlay_mesh->VAO.bind();
        glDrawElements(
            GL_TRIANGLES, static_cast<GLsizei>(overlay_mesh->triangles.data.size()),
            GL_UNSIGNED_INT, (void*)0
        );
    }
    const LineSet* arrows = &scene.arrows;
    overlay_linesets[arrows]->VAO.bind();
    glDrawElements(
        GL_LINES, static_cast<GLsizei>(arrows->n_lines() * 2), GL_UNSIGNED_INT, (void*)0
    );
    glEnable(GL_DEPTH_TEST);
    static int hdr_frame=0;if(std::getenv("TABLETOP_HDR_CAPTURE")&&++hdr_frame==8){std::vector<float> data(static_cast<size_t>(hdr_w*hdr_h*3));glPixelStorei(GL_PACK_ALIGNMENT,1);glReadPixels(0,0,hdr_w,hdr_h,GL_RGB,GL_FLOAT,data.data());std::ofstream file("linear_hdr.bin",std::ios::binary);file.write(reinterpret_cast<const char*>(data.data()),static_cast<std::streamsize>(data.size()*sizeof(float)));float maxv=0;size_t bad=0;for(float v:data){if(!std::isfinite(v))++bad;else maxv=std::max(maxv,v);}std::ofstream("hdr_state.json")<<nlohmann::json({{"display_width",viewport[2]},{"display_height",viewport[3]},{"active_quality",active_quality},{"probe_updates",probe_updates},{"planar_updates",planar_updates},{"shadow_updates",shadow_updates},{"shadow_resolution",shadow_size},{"width",hdr_w},{"height",hdr_h},{"max_linear",maxv},{"nonfinite",bad},{"gpu",reinterpret_cast<const char*>(glGetString(GL_RENDERER))},{"version",reinterpret_cast<const char*>(glGetString(GL_VERSION))}}).dump(2);}
    // A single display transform after all linear HDR passes (including transparent composition).
    glBindFramebuffer(GL_FRAMEBUFFER,0);glViewport(viewport[0],viewport[1],viewport[2],viewport[3]);glDisable(GL_DEPTH_TEST);tonemap_shader->use();tonemap_shader->set_uniform("hdr_map",0);tonemap_shader->set_uniform("raw_output",std::getenv("TABLETOP_MASK")!=nullptr||scene.debug_mode>=3);glActiveTexture(GL_TEXTURE0);glBindTexture(GL_TEXTURE_2D,hdr_color);glBindVertexArray(fullscreen_vao);glDrawArrays(GL_TRIANGLES,0,3);glBindVertexArray(0);glEnable(GL_DEPTH_TEST);glEndQuery(GL_TIME_ELAPSED);++timer_frame;scene.frame_ms=std::chrono::duration<float,std::milli>(std::chrono::steady_clock::now()-cpu_start).count();
}

void PreviewRenderer::fill_drawable_mesh(const Mesh& mesh, GL::DrawableMesh& drawable_mesh)
{
    ++geometry_revision;logger->trace("sync mesh \"{}\" to GPU", mesh.name);

    drawable_mesh.positions.data.resize(mesh.positions.size() * 3);
    memcpy(
        drawable_mesh.positions.data.data(), mesh.positions.data(),
        mesh.positions.size() * sizeof(Vector3f)
    );
    logger->trace(
        "{} float numbers copied as vertex positions", drawable_mesh.positions.data.size()
    );
    drawable_mesh.normals.data.resize(mesh.normals.size() * 3);
    memcpy(
        drawable_mesh.normals.data.data(), mesh.normals.data(),
        mesh.normals.size() * sizeof(Vector3f)
    );
    drawable_mesh.texcoords.data.assign(mesh.positions.size()*2,0.0f);
    if(mesh.texcoords.size()==mesh.positions.size())memcpy(drawable_mesh.texcoords.data.data(),mesh.texcoords.data(),mesh.texcoords.size()*sizeof(Eigen::Vector2f));
    drawable_mesh.edges.data.resize(mesh.edges.size() * 2);
    memcpy(
        drawable_mesh.edges.data.data(), mesh.edges.data(),
        mesh.edges.size() * sizeof(array<unsigned int, 2>)
    );
    logger->trace(
        "{} unsigned int numbers copied as edge indices", drawable_mesh.edges.data.size()
    );
    drawable_mesh.triangles.data.resize(mesh.faces.size() * 3);
    memcpy(
        drawable_mesh.triangles.data.data(), mesh.faces.data(),
        mesh.faces.size() * sizeof(array<unsigned int, 3>)
    );
    logger->trace(
        "{} unsigned int numbers copied as triangle indices", drawable_mesh.triangles.data.size()
    );
    drawable_mesh.to_gpu();
}

void PreviewRenderer::fill_drawable_lineset(
    const LineSet& lineset, GL::DrawableLineSet& drawable_lineset
)
{
    logger->trace("sync line set \"{}\" to GPU", lineset.name);

    drawable_lineset.positions.data.resize(lineset.positions.size() * 3);
    memcpy(
        drawable_lineset.positions.data.data(), lineset.positions.data(),
        lineset.positions.size() * sizeof(Vector3f)
    );
    logger->trace(
        "{} float numbers copied as vertex positions", drawable_lineset.positions.data.size()
    );
    drawable_lineset.lines.data.resize(lineset.lines.size() * 2);
    memcpy(
        drawable_lineset.lines.data.data(), lineset.lines.data(),
        lineset.lines.size() * sizeof(array<unsigned int, 2>)
    );
    logger->trace(
        "{} unsigned int numbers copied as line indices", drawable_lineset.lines.data.size()
    );
    drawable_lineset.to_gpu();
}

void PreviewRenderer::update_drawable_meshes(Scene& scene)
{
    unordered_set<const Mesh*> updated_general_meshes;
    // Collect meshes from all objects in the scene.
    scene.for_each_object([this, &updated_general_meshes](Object& object) -> void {
        Mesh* mesh = &object.mesh;
        updated_general_meshes.insert(mesh);
        if (!mesh->modified)
            return;
        if (!general_meshes.contains(mesh)) [[unlikely]] {
            logger->info("create a drawable mesh for general mesh \"{}\"", mesh->name);
            general_meshes[mesh] = make_unique<GL::DrawableMesh>();
        }
        fill_drawable_mesh(*mesh, *general_meshes[mesh]);
        mesh->modified = false;
    });
    // Update/create drawable meshes for indicators(e.g. picking ray or speed vector).
    const vector<Mesh*> updated_overlay_meshes = {
        &scene.highlighted_element, &scene.light_indicator
    };
    for (Mesh* mesh: updated_overlay_meshes) {
        if (mesh->modified) {
            if (!overlay_meshes.contains(mesh)) [[unlikely]] {
                logger->info("create a drawable mesh for overlay mesh \"{}\"", mesh->name);
                overlay_meshes[mesh] = make_unique<GL::DrawableMesh>();
            }
            fill_drawable_mesh(*mesh, *overlay_meshes[mesh]);
            mesh->modified = false;
        }
    }

    vector<const Mesh*> general_meshes_to_delete;
    for (auto& [mesh, drawable_mesh]: general_meshes) {
        if (!updated_general_meshes.contains(mesh))
            general_meshes_to_delete.push_back(mesh);
    }
    for (const Mesh* mesh: general_meshes_to_delete) {
        general_meshes.erase(mesh);
        logger->info("Removed drawable for deleted mesh");
    }
}

void PreviewRenderer::update_drawable_linesets(Scene& scene)
{
    unordered_set<const LineSet*> updated_general_linesets;
    // Pre-defined line sets
    vector<LineSet*> linesets = {
        // Axes and the ground grid.
        &scene.x_axis, &scene.y_axis, &scene.z_axis, &scene.ground_grid,
        // Global indicators (depth test enabled).
        &scene.picking_ray, &scene.camera_wireframe
    };
    // Global indicators (depth test disabled).
    const vector<LineSet*> overlay_indicators = {&scene.arrows, &scene.highlighted_halfedge};
    if (scene.halfedge_mesh) {
        linesets.push_back(&scene.halfedge_mesh->halfedge_arrows);
    }
    // Collect BVH visualization result (if exist) for debugging.
    auto update_lineset =
        [this](
            LineSet*                                                        lineset,
            unordered_map<const LineSet*, unique_ptr<GL::DrawableLineSet>>& lineset_map
        ) -> void {
        if (!lineset->modified)
            return;
        if (!lineset_map.contains(lineset)) [[unlikely]] {
            logger->info("create a drawable line set for line set \"{}\"", lineset->name);
            lineset_map[lineset] = make_unique<GL::DrawableLineSet>();
        }
        fill_drawable_lineset(*lineset, *lineset_map[lineset]);
        lineset->modified = false;
    };
    for (LineSet* lineset: overlay_indicators) update_lineset(lineset, overlay_linesets);
    scene.for_each_object(
        [this, &updated_general_linesets, &update_lineset](Object& object) -> void {
            LineSet* boxes = &object.BVH_boxes;
            updated_general_linesets.insert(boxes);
            update_lineset(boxes, general_linesets);
        }
    );
    for (LineSet* lineset: linesets) {
        updated_general_linesets.insert(lineset);
        update_lineset(lineset, general_linesets);
    }
    vector<const LineSet*> deleted_linesets;
    for (auto& [lineset, drawable_lineset]: general_linesets) {
        if (!updated_general_linesets.contains(lineset))
            deleted_linesets.push_back(lineset);
    }
    for (const LineSet* lineset: deleted_linesets) {
        general_linesets.erase(lineset);
        logger->info("Removed drawable for deleted line set");
    }
}

void PreviewRenderer::render_selected_object(const Scene& scene, WorkingMode mode)
{
    (void)mode;
    if (!scene.selected_object)
        return;

    std::vector<const Object*> selected;
    if(scene.selected_group&&!scene.advanced_submesh){for(const auto& o:scene.selected_group->objects)if(o->effective_visible())selected.push_back(o.get());}
    else if(scene.selected_object->effective_visible())selected.push_back(scene.selected_object);
    for(const Object* o:selected){
        const auto& draw=*general_meshes[&o->mesh];primitive_shader->set_uniform("color",default_wireframe_color);primitive_shader->set_uniform("model",o->model());draw.VAO.bind();draw.edges.bind();glDrawElements(GL_LINES,static_cast<GLsizei>(draw.edges.data.size()),GL_UNSIGNED_INT,nullptr);
    }

}

void PreviewRenderer::update_shadows(Scene& scene){
    size_t signature=1469598103934665603ULL;auto hash=[&](float v){signature^=std::hash<float>{}(v)+0x9e3779b9+(signature<<6)+(signature>>2);};
    hash(static_cast<float>(geometry_revision));hash(scene.enable_shadows?1.f:0.f);for(const auto& l:scene.lights){for(float v:l.position)hash(v);hash(l.enabled?1.f:0.f);hash(l.shadow_enabled?1.f:0.f);hash(l.intensity);hash(l.radius);}
    scene.for_each_object([&](const Object& o){auto m=o.model();for(int j=0;j<16;++j)hash(m.data()[j]);hash(o.effective_visible()?1.f:0.f);hash(o.effective_casts()?1.f:0.f);hash(static_cast<float>(o.id));hash(static_cast<float>(o.mesh.faces.size()));if(o.mesh.modified)hash(static_cast<float>(shadow_updates+1));auto& mat=dynamic_cast<const PhongMaterial&>(*o.material);hash(mat.opacity);hash(mat.ior);});
    if(signature==shadow_signature)return;shadow_signature=signature;++shadow_updates;
    shadow_far=2;for(const auto& l:scene.lights)for(const auto& g:scene.groups){auto b=g->bounds();shadow_far=std::max(shadow_far,std::max((b.first-l.position).norm(),(b.second-l.position).norm())*1.15f);}shadow_far=std::min(2000.0f,shadow_far);
    const Vector3f dirs[]={{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};const Vector3f ups[]={{0,-1,0},{0,-1,0},{0,0,1},{0,0,-1},{0,-1,0},{0,-1,0}};
    glBindFramebuffer(GL_FRAMEBUFFER,shadow_fbo);glViewport(0,0,shadow_size,shadow_size);shadow_shader->use();shadow_shader->set_uniform("far_plane",shadow_far);glDisable(GL_BLEND);glDisable(GL_CULL_FACE);glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);
    nlohmann::json reference;reference["faces"]=nlohmann::json::array();size_t reference_samples=0,reference_bad=0,relations=0;float reference_max=0;
    int index=0;for(const auto& light:scene.lights){if(index==4)break;shadow_shader->set_uniform("lamp",light.position);
        for(int face=0;face<6;++face){Camera camera(light.position,light.position+dirs[face],.0001f,shadow_far,90,1);camera.perspective=true;camera.world_up=ups[face];const Matrix4f light_vp=camera.projection()*camera.view();shadow_shader->set_uniform("light_vp",light_vp);
            glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_CUBE_MAP_POSITIVE_X+face,shadow_trans[index],0);glFramebufferTexture2D(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_TEXTURE_CUBE_MAP_POSITIVE_X+face,shadow_depth[index],0);glDrawBuffer(GL_COLOR_ATTACHMENT0);glReadBuffer(GL_COLOR_ATTACHMENT0);
            if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)throw std::runtime_error("Point shadow framebuffer incomplete");
            glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);glClearColor(shadow_far,0,shadow_far,0);glClear(GL_DEPTH_BUFFER_BIT|GL_COLOR_BUFFER_BIT);
            if(scene.enable_shadows&&light.enabled&&light.shadow_enabled&&light.intensity>0){
                glColorMask(GL_FALSE,GL_FALSE,GL_FALSE,GL_FALSE);scene.for_each_object([&](const Object& o){const auto& m=dynamic_cast<const PhongMaterial&>(*o.material);if(!o.effective_visible()||!o.effective_casts()||m.opacity<.99f)return;if(!scene.halfedge_mesh&&!inside_frustum(o,light_vp))return;shadow_shader->set_uniform("model",o.model());auto* d=general_meshes[&o.mesh].get();d->VAO.bind();d->triangles.bind();glDrawElements(GL_TRIANGLES,static_cast<GLsizei>(d->triangles.data.size()),GL_UNSIGNED_INT,nullptr);});
                // Front/back radial intervals for two transmissive media. Min/max is deterministic,
                // and receiver distance clips the accumulated Beer-Lambert path through each volume.
                glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);glEnable(GL_BLEND);glBlendFunc(GL_ONE,GL_ONE);glEnable(GL_CULL_FACE);
                for(int side=0;side<2;++side){glCullFace(side?GL_FRONT:GL_BACK);glBlendEquation(side?GL_MAX:GL_MIN);scene.for_each_object([&](const Object& o){auto& m=dynamic_cast<const PhongMaterial&>(*o.material);if(!o.effective_visible()||!o.effective_casts()||m.opacity>=.99f)return;if(!scene.halfedge_mesh&&!inside_frustum(o,light_vp))return;bool water=m.ior<1.4f;int channel=(water?2:0)+side;glColorMask(channel==0,channel==1,channel==2,channel==3);shadow_shader->set_uniform("model",o.model());auto* d=general_meshes[&o.mesh].get();d->VAO.bind();d->triangles.bind();glDrawElements(GL_TRIANGLES,static_cast<GLsizei>(d->triangles.data.size()),GL_UNSIGNED_INT,nullptr);});}
                glBlendEquation(GL_FUNC_ADD);glDisable(GL_BLEND);glDisable(GL_CULL_FACE);glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);
            }
            if(std::getenv("TABLETOP_SHADOW_REFERENCE")&&light.enabled&&light.shadow_enabled&&scene.enable_shadows){
                std::vector<float> depth(static_cast<size_t>(shadow_size*shadow_size));glPixelStorei(GL_PACK_ALIGNMENT,1);glReadPixels(0,0,shadow_size,shadow_size,GL_DEPTH_COMPONENT,GL_FLOAT,depth.data());const Matrix4f inverse=camera.view().inverse();float worst=0;size_t bad=0,samples=0,pairs=0;
                const int grid=std::getenv("TABLETOP_PAIR_RECEIVER")?64:24;for(int iy=0;iy<grid;++iy)for(int ix=0;ix<grid;++ix){int x=(2*ix+1)*shadow_size/(2*grid),y=(2*iy+1)*shadow_size/(2*grid);Vector3f direction=(inverse.block<3,3>(0,0)*Vector3f(2*(x+.5f)/shadow_size-1,2*(y+.5f)/shadow_size-1,-1)).normalized();Ray ray{light.position,direction};float expected=shadow_far,caster=shadow_far,receiver=shadow_far;
                    scene.for_each_object([&](const Object& o){auto& mat=dynamic_cast<const PhongMaterial&>(*o.material);if(!o.effective_visible()||!o.effective_casts()||mat.opacity<.99f)return;auto hit=o.intersect_world(ray);if(hit){expected=std::min(expected,hit->t);if(o.parent&&std::getenv("TABLETOP_PAIR_CASTER")&&o.parent->name==std::getenv("TABLETOP_PAIR_CASTER"))caster=std::min(caster,hit->t);if(o.parent&&std::getenv("TABLETOP_PAIR_RECEIVER")&&o.parent->name==std::getenv("TABLETOP_PAIR_RECEIVER"))receiver=std::min(receiver,hit->t);}});
                    float actual=depth[static_cast<size_t>(y*shadow_size+x)]*shadow_far,error=std::abs(actual-expected);worst=std::max(worst,error);++samples;if(error>std::max(.0003f,shadow_far*.000002f))++bad;if(caster<receiver&&receiver<shadow_far)++pairs;
                }reference_samples+=samples;reference_bad+=bad;reference_max=std::max(reference_max,worst);relations+=pairs;reference["faces"].push_back({{"light",index},{"face",face},{"samples",samples},{"bad",bad},{"max_world_depth_error",worst},{"caster_before_receiver_rays",pairs}});
            }
        }++index;
    }if(const char* path=std::getenv("TABLETOP_SHADOW_REFERENCE")){reference["samples"]=reference_samples;reference["bad"]=reference_bad;reference["max_world_depth_error"]=reference_max;reference["caster_before_receiver_rays"]=relations;reference["status"]=reference_samples>0&&reference_bad==0?"PASS":"FAIL";std::ofstream(path)<<reference.dump(2);}
    glColorMask(GL_TRUE,GL_TRUE,GL_TRUE,GL_TRUE);glBindFramebuffer(GL_FRAMEBUFFER,0);
}

void PreviewRenderer::render_view(Scene& scene,Camera& camera,const Group* skip,bool auxiliary,Vector3f clip_normal,float clip_d,const Object* excluded){
    GLint viewport[4];glGetIntegerv(GL_VIEWPORT,viewport);
    const Matrix4f view_projection = camera.projection() * camera.view();

    // The Phong shader is used to render triangle meshes.
    logger->trace("rendering meshes with Phong material");
    phong_shader->use();
    phong_shader->set_uniform("view_projection", view_projection);
    phong_shader->set_uniform("camera_position", camera.position);
    phong_shader->set_uniform("view_matrix",camera.view());phong_shader->set_uniform("inverse_projection",Matrix4f(camera.projection().inverse()));phong_shader->set_uniform("perspective",camera.perspective);phong_shader->set_uniform("camera_forward",Vector3f((camera.target-camera.position).normalized()));
    phong_shader->set_uniform("debug_mode",auxiliary?0:(std::getenv("TABLETOP_DEBUG")?std::atoi(std::getenv("TABLETOP_DEBUG")):scene.debug_mode));phong_shader->set_uniform("auxiliary",auxiliary);phong_shader->set_uniform("clip_normal",clip_normal);phong_shader->set_uniform("clip_d",clip_d);phong_shader->set_uniform("planar_normal",planar_normal);phong_shader->set_uniform("planar_vp",planar_vp);phong_shader->set_uniform("planar_map",8);glActiveTexture(GL_TEXTURE8);glBindTexture(GL_TEXTURE_2D,auxiliary?0:planar_color);glActiveTexture(GL_TEXTURE0);
    int count=0;
    for(const auto& light:scene.lights) {
        if(count==4)break;
        const auto suffix="["+std::to_string(count)+"]";
        phong_shader->set_uniform(("light_position"+suffix).c_str(),light.position);
        phong_shader->set_uniform(("light_color"+suffix).c_str(),light.color);
        phong_shader->set_uniform(("light_power"+suffix).c_str(),light.enabled?std::max(0.0f,light.intensity):0.0f);
        phong_shader->set_uniform(("light_radius"+suffix).c_str(),light.radius);phong_shader->set_uniform(("light_shadow"+suffix).c_str(),light.shadow_enabled);
        ++count;
    }
    phong_shader->set_uniform("light_count",count);
    phong_shader->set_uniform("shadows_enabled",scene.enable_shadows);
    phong_shader->set_uniform("reflections_enabled",scene.enable_reflections);phong_shader->set_uniform("ao_enabled",scene.enable_ao&&!auxiliary);phong_shader->set_uniform("ambient_strength",scene.ambient_strength);
    phong_shader->set_uniform("environment_strength",scene.environment_strength);
    Vector3f pet(.25f,.16f,.10f),water(1.8f,.55f,.25f);scene.for_each_object([&](const Object& o){auto& m=dynamic_cast<const PhongMaterial&>(*o.material);if(m.opacity<.99f){Vector3f density=m.absorption+Vector3f::Constant(-std::log(std::max(.0001f,1-m.opacity))*20);if(m.ior<1.4f)water=density;else pet=density;}});phong_shader->set_uniform("pet_absorption",pet);phong_shader->set_uniform("water_absorption",water);
    phong_shader->set_uniform("albedo_map",0);phong_shader->set_uniform("shadow_far",shadow_far);
    const int units[]={1,5,6,7};for(int i=0;i<4;++i){phong_shader->set_uniform(("shadow"+std::to_string(i)).c_str(),units[i]);glActiveTexture(GL_TEXTURE0+units[i]);glBindTexture(GL_TEXTURE_CUBE_MAP,shadow_depth[i]);phong_shader->set_uniform(("trans"+std::to_string(i)).c_str(),12+i);glActiveTexture(GL_TEXTURE12+i);glBindTexture(GL_TEXTURE_CUBE_MAP,shadow_trans[i]);}glActiveTexture(GL_TEXTURE0);
    glEnable(GL_BLEND);glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    phong_shader->set_uniform("scene_map",2);phong_shader->set_uniform("scene_depth",10);phong_shader->set_uniform("back_map",11);glActiveTexture(GL_TEXTURE10);glBindTexture(GL_TEXTURE_2D,scene_depth);glActiveTexture(GL_TEXTURE11);glBindTexture(GL_TEXTURE_2D,back_color);glActiveTexture(GL_TEXTURE0);
    phong_shader->set_uniform("viewport_size",Vector3f(static_cast<float>(viewport[2]),static_cast<float>(viewport[3]),0));
    std::array<unsigned int,5> bound_maps;bound_maps.fill(~0u);
    for(int pass=0;pass<(auxiliary?1:2);++pass) {
    if(pass==1) {
        glActiveTexture(GL_TEXTURE10);glBindTexture(GL_TEXTURE_2D,scene_depth);glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,0,0,hdr_w,hdr_h);
        glActiveTexture(GL_TEXTURE2);glBindTexture(GL_TEXTURE_2D,scene_color);
        glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,0,0,hdr_w,hdr_h);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
        glActiveTexture(GL_TEXTURE0);
    }
    glDepthMask(pass==0?GL_TRUE:GL_FALSE);
    auto render_object=[this, pass,skip,auxiliary,&scene,excluded,&bound_maps,&view_projection](const Object& object) -> void {
        if (object.material->type() != MaterialType::Phong)
            return;
        if(!scene.halfedge_mesh&&!inside_frustum(object,view_projection))return;
        const Mesh*             mesh             = &object.mesh;
        const PhongMaterial&    material         = dynamic_cast<PhongMaterial&>(*(object.material));
        int debug=auxiliary?0:(std::getenv("TABLETOP_DEBUG")?std::atoi(std::getenv("TABLETOP_DEBUG")):scene.debug_mode);bool transparent=material.opacity<.99f&&(debug==0||debug==4);if(&object==excluded||object.parent==skip||!object.effective_visible()||transparent!=(pass==1))return;
        const char* mask=auxiliary?nullptr:std::getenv("TABLETOP_MASK");
        phong_shader->set_uniform("debug_mask",mask?(object.name==mask?1:2):0);phong_shader->set_uniform("object_color",Vector3f(static_cast<float>((object.id*67+37)%255)/255,static_cast<float>((object.id*131+89)%255)/255,static_cast<float>((object.id*197+53)%255)/255));
        phong_shader->set_uniform("thin_shell",material.surface==4&&material.ior>1.4f&&material.thickness_scale>=0&&material.thickness_scale<.1f);phong_shader->set_uniform("liquid_layer",material.name=="water");phong_shader->set_uniform("opacity",material.opacity);
        phong_shader->set_uniform("has_planar",!auxiliary&&has_planar&&object.name=="Woodgrain_table");
        auto found=object.parent?probes.find(object.id):probes.end();bool has_probe=!auxiliary&&found!=probes.end()&&found->second.texture!=0;phong_shader->set_uniform("has_probe",has_probe);phong_shader->set_uniform("environment_map",9);glActiveTexture(GL_TEXTURE9);glBindTexture(GL_TEXTURE_CUBE_MAP,has_probe?found->second.texture:0);if(has_probe)phong_shader->set_uniform("probe_position",found->second.position);glActiveTexture(GL_TEXTURE0);
        phong_shader->set_uniform("surface",material.surface);
        phong_shader->set_uniform("roughness_value",material.roughness);
        phong_shader->set_uniform("ior",material.ior);phong_shader->set_uniform("metallic_value",material.metallic);phong_shader->set_uniform("transmission_value",material.transmission);
        phong_shader->set_uniform("normal_strength",material.normal_strength);phong_shader->set_uniform("absorption",material.absorption);phong_shader->set_uniform("thickness_scale",material.thickness_scale<0?(material.ior<1.4f?1.0f:.025f):material.thickness_scale);
        phong_shader->set_uniform("receives_shadow",object.effective_receives());
        auto bind_map=[&](const std::string& path,int unit){
            if(path.empty())return false;
            if(!texture_cache.contains(path)){
                int w,h,n;stbi_set_flip_vertically_on_load(1);auto data=stbi_load(path.c_str(),&w,&h,&n,4);stbi_set_flip_vertically_on_load(0);
                unsigned int id=0;if(data){glGenTextures(1,&id);glActiveTexture(GL_TEXTURE0+unit);glBindTexture(GL_TEXTURE_2D,id);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,data);glGenerateMipmap(GL_TEXTURE_2D);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);stbi_image_free(data);}else logger->error("Missing surface map {}",path);
                texture_cache[path]=id;
            }
            unsigned int id=texture_cache[path];if(bound_maps[unit]!=id){glActiveTexture(GL_TEXTURE0+unit);glBindTexture(GL_TEXTURE_2D,id);glActiveTexture(GL_TEXTURE0);bound_maps[unit]=id;}return id!=0;
        };
        phong_shader->set_uniform("normal_map",3);phong_shader->set_uniform("roughness_map",4);
        phong_shader->set_uniform("has_normal",bind_map(material.normal_map,3));
        phong_shader->set_uniform("has_roughness",bind_map(material.roughness_map,4));
        unsigned int tex=0;
        if(!material.diffuse_texture.empty()) {
            const auto& path=material.diffuse_texture;
            if(!texture_cache.contains(path)) {
                int w,h,n;stbi_set_flip_vertically_on_load(1);auto data=stbi_load(path.c_str(),&w,&h,&n,4);stbi_set_flip_vertically_on_load(0);
                unsigned int id=0;
                if(data) {
                    glGenTextures(1,&id);glBindTexture(GL_TEXTURE_2D,id);
                    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,w,h,0,GL_RGBA,GL_UNSIGNED_BYTE,data);glGenerateMipmap(GL_TEXTURE_2D);
                    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);
                    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);stbi_image_free(data);
                    logger->info("Loaded material texture {}",path);
                } else logger->error("Missing material texture {}",path);
                texture_cache[path]=id;
            }
            tex=texture_cache[path];
        }
        glActiveTexture(GL_TEXTURE0);if(bound_maps[0]!=tex){glBindTexture(GL_TEXTURE_2D,tex);bound_maps[0]=tex;}
        phong_shader->set_uniform("has_albedo",tex!=0);
        const Matrix4f          model            = object.model();
        const GL::DrawableMesh* drawable_mesh    = general_meshes[mesh].get();
        const Matrix4f          normal_transform = model.inverse().transpose();
        phong_shader->set_uniform("model", model);
        phong_shader->set_uniform("normal_transform", normal_transform);
        phong_shader->set_uniform("material.ambient", material.ambient);
        phong_shader->set_uniform("material.diffuse", material.diffuse);
        phong_shader->set_uniform("material.specular", material.specular);
        phong_shader->set_uniform("material.shininess", material.shininess);
        drawable_mesh->VAO.bind();
        drawable_mesh->triangles.bind();
        glDrawElements(
            GL_TRIANGLES, static_cast<GLsizei>(drawable_mesh->triangles.data.size()),
            GL_UNSIGNED_INT, (void*)0
        );
        drawable_mesh->triangles.release();
        drawable_mesh->VAO.release();
    };
    bool wire=!auxiliary&&scene.debug_mode==2;if(wire)glPolygonMode(GL_FRONT_AND_BACK,GL_LINE);
    if(pass==0)scene.for_each_object(render_object);
    else {
        std::vector<const Object*> transparent;
        scene.for_each_object([&](const Object& o){if(o.effective_visible() && (scene.debug_mode==0||scene.debug_mode==4) && dynamic_cast<const PhongMaterial&>(*o.material).opacity<.99f)transparent.push_back(&o);});
        std::sort(transparent.begin(),transparent.end(),[&](const Object* a,const Object* b){
            auto center=[](const Object* o){Vector3f c=Vector3f::Zero();for(const auto& v:o->mesh.positions)c+=v;c/=static_cast<float>(o->mesh.positions.size());return Vector3f((o->model()*c.homogeneous()).hnormalized());};
            return (center(a)-camera.position).squaredNorm()>(center(b)-camera.position).squaredNorm();
        });
        glEnable(GL_CULL_FACE);
        for(const auto* o:transparent){
            const auto& optical=dynamic_cast<const PhongMaterial&>(*o->material);
            const bool thin=optical.surface==4&&optical.ior>1.4f&&optical.thickness_scale>=0&&optical.thickness_scale<.1f;
            if(!thin){
            // Per-object far back surface and normal, so nesting is composited layer by layer.
            glBindFramebuffer(GL_FRAMEBUFFER,back_fbo);glClearColor(0,0,0,0);glClearDepth(0);glDepthMask(GL_TRUE);glDepthFunc(GL_GREATER);glDisable(GL_BLEND);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);glCullFace(GL_FRONT);thickness_shader->use();thickness_shader->set_uniform("view_projection",view_projection);thickness_shader->set_uniform("view_matrix",camera.view());thickness_shader->set_uniform("model",o->model());thickness_shader->set_uniform("normal_transform",Matrix4f(o->model().inverse().transpose()));auto* mesh=general_meshes[&o->mesh].get();mesh->VAO.bind();mesh->triangles.bind();glDrawElements(GL_TRIANGLES,static_cast<GLsizei>(mesh->triangles.data.size()),GL_UNSIGNED_INT,nullptr);
            }
            glClearDepth(1);glDepthFunc(GL_LESS);glDepthMask(GL_FALSE);glBindFramebuffer(GL_FRAMEBUFFER,hdr_fbo);glActiveTexture(GL_TEXTURE2);glBindTexture(GL_TEXTURE_2D,scene_color);glCopyTexSubImage2D(GL_TEXTURE_2D,0,0,0,0,0,hdr_w,hdr_h);glActiveTexture(GL_TEXTURE0);glCullFace(GL_BACK);phong_shader->use();render_object(*o);
        }glDisable(GL_CULL_FACE);
    }
    }
    glPolygonMode(GL_FRONT_AND_BACK,GL_FILL);glDepthMask(GL_TRUE);glDisable(GL_BLEND);glActiveTexture(GL_TEXTURE0);
    // Phong shader off


}
void PreviewRenderer::update_reflections(Scene& scene,int width,int height){
    if(std::getenv("TABLETOP_NO_REFLECTION")||!scene.enable_reflections){has_planar=false;planar_signature=0;return;}
    glBindFramebuffer(GL_FRAMEBUFFER,reflection_fbo);glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);glDisable(GL_BLEND);
    const Vector3f dirs[]={{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}},ups[]={{0,-1,0},{0,-1,0},{0,0,1},{0,0,-1},{0,-1,0},{0,-1,0}};
    size_t signature=shadow_signature;auto hash=[&](float x){signature^=std::hash<float>{}(x)+0x9e3779b9+(signature<<6)+(signature>>2);};hash(scene.ambient_strength);hash(scene.environment_strength);for(auto& l:scene.lights)for(float x:l.color)hash(x);
    std::unordered_set<size_t> alive;scene.for_each_object([&](const Object& o){alive.insert(o.id);});for(auto it=probes.begin();it!=probes.end();)if(!alive.contains(it->first)){glDeleteTextures(1,&it->second.texture);it=probes.erase(it);}else ++it;
    // Hash actual material values too; a color edit must invalidate a neighboring mirror.
    scene.for_each_object([&](const Object& o){auto& m=dynamic_cast<const PhongMaterial&>(*o.material);for(float x:m.diffuse)hash(x);hash(m.roughness);hash(m.metallic);hash(m.ior);hash(m.normal_strength);hash(m.opacity);hash(m.transmission);hash(o.effective_receives()?1.f:0.f);signature^=std::hash<std::string>{}(m.normal_map);signature^=std::hash<std::string>{}(m.roughness_map);signature^=std::hash<std::string>{}(m.diffuse_texture);});
    const int res=probe_size;
    Object* chosen=nullptr;unsigned int oldest=~0u;
    scene.for_each_object([&](Object& o){auto& m=dynamic_cast<const PhongMaterial&>(*o.material);if(!o.effective_visible()||!(m.surface==3||m.metallic>.01f)||o.name.starts_with("Mount_fastener"))return;auto& probe=probes[o.id];if(probe.signature!=signature&&probe.last_update<oldest){oldest=probe.last_update;chosen=&o;}});
    if(chosen){probe_signature=signature;++probe_updates;glBindRenderbuffer(GL_RENDERBUFFER,probe_depth);if(probe_depth_size!=res){glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH_COMPONENT24,res,res);probe_depth_size=res;}glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,probe_depth);glViewport(0,0,res,res);
        for(auto& g:scene.groups)for(auto& source:g->objects){if(source.get()!=chosen)continue;
            auto& probe=probes[source->id];probe.signature=signature;probe.last_update=timer_frame+1;if(!probe.texture){glGenTextures(1,&probe.texture);glBindTexture(GL_TEXTURE_CUBE_MAP,probe.texture);for(int face=0;face<6;++face)glTexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X+face,0,GL_RGBA16F,res,res,0,GL_RGBA,GL_FLOAT,nullptr);glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_CUBE_MAP,GL_TEXTURE_WRAP_R,GL_CLAMP_TO_EDGE);}
            Vector3f lo=Vector3f::Constant(1e10f),hi=-lo;for(auto& v:source->mesh.positions){Vector3f p=(source->model()*v.homogeneous()).hnormalized();lo=lo.cwiseMin(p);hi=hi.cwiseMax(p);}probe.position=(lo+hi)*.5f;
            for(int face=0;face<6;++face){glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_CUBE_MAP_POSITIVE_X+face,probe.texture,0);glDrawBuffer(GL_COLOR_ATTACHMENT0);if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)throw std::runtime_error("Probe framebuffer incomplete");glClearColor(.015f*scene.environment_strength,.018f*scene.environment_strength,.022f*scene.environment_strength,1);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);Camera cam(probe.position,probe.position+dirs[face],.0001f,200,90,1);cam.perspective=true;cam.world_up=ups[face];environment_background(cam,scene.environment_strength);render_view(scene,cam,nullptr,true,Vector3f::Zero(),0,source.get());
                if(const char* output=std::getenv("TABLETOP_PROBE_REFERENCE")){if(g->name==(std::getenv("TABLETOP_PROBE_SOURCE")?std::getenv("TABLETOP_PROBE_SOURCE"):"mirror")){
                    static nlohmann::json sample;for(auto& target:scene.groups)if(target->name==(std::getenv("TABLETOP_PROBE_TARGET")?std::getenv("TABLETOP_PROBE_TARGET"):"red_cube")){auto bounds=target->bounds();Vector3f point=(bounds.first+bounds.second)*.5f;Eigen::Vector4f clip=cam.projection()*cam.view()*point.homogeneous();if(clip.w()>0&&std::abs(clip.x())<clip.w()&&std::abs(clip.y())<clip.w()){int x=std::clamp(static_cast<int>((clip.x()/clip.w()*.5f+.5f)*res),0,res-1),y=std::clamp(static_cast<int>((clip.y()/clip.w()*.5f+.5f)*res),0,res-1);float color[4]{};glReadPixels(x,y,1,1,GL_RGBA,GL_FLOAT,color);sample={{"source",g->name},{"target",target->name},{"cube_face",face},{"pixel",{x,y}},{"linear_rgb",{color[0],color[1],color[2]}},{"probe_position",{probe.position.x(),probe.position.y(),probe.position.z()}},{"target_world_center",{point.x(),point.y(),point.z()}}};std::ofstream(output)<<sample.dump(2);}}
                }}
            }
            glActiveTexture(GL_TEXTURE9);glBindTexture(GL_TEXTURE_CUBE_MAP,probe.texture);glGenerateMipmap(GL_TEXTURE_CUBE_MAP);glActiveTexture(GL_TEXTURE0);
        }
    }
    size_t ps=signature;Matrix4f vp=scene.main_camera.projection()*scene.main_camera.view();for(int i=0;i<16;++i)ps^=std::hash<float>{}(vp.data()[i])+0x9e3779b9+(ps<<6)+(ps>>2);ps^=static_cast<size_t>(width*4096+height+scene.quality);if(ps==planar_signature){glBindFramebuffer(GL_FRAMEBUFFER,0);return;}planar_signature=ps;
    has_planar=false;const Object* table=nullptr;scene.for_each_object([&](const Object& o){if(o.name=="Woodgrain_table"&&o.effective_visible())table=&o;});if(!table){glBindFramebuffer(GL_FRAMEBUFFER,0);return;}
    float y=-1e10f;for(auto& v:table->mesh.positions)y=std::max(y,v.y());const Matrix4f model=table->model();Vector3f p=(model*Vector3f(0,y,0).homogeneous()).hnormalized(),n=(model.inverse().transpose().block<3,3>(0,0)*Vector3f::UnitY()).normalized();float d=-n.dot(p);planar_normal=n;
    auto reflect_point=[&](Vector3f x){return Vector3f(x-2*(n.dot(x)+d)*n);};Camera cam=scene.main_camera;cam.position=reflect_point(cam.position);cam.target=reflect_point(cam.target);cam.world_up-=2*n.dot(cam.world_up)*n;cam.last_forward=Vector3f::Zero();planar_vp=cam.projection()*cam.view();
    int divisor=active_quality==0?4:active_quality==1?2:1;int w=std::max(1,width/divisor),h=std::max(1,height/divisor);bool resize_planar=planar_w!=w||planar_h!=h;if(resize_planar){planar_w=w;planar_h=h;glBindTexture(GL_TEXTURE_2D,planar_color);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA16F,w,h,0,GL_RGBA,GL_FLOAT,nullptr);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR_MIPMAP_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);}
    glBindRenderbuffer(GL_RENDERBUFFER,reflection_depth);if(resize_planar)glRenderbufferStorage(GL_RENDERBUFFER,GL_DEPTH_COMPONENT24,w,h);glFramebufferRenderbuffer(GL_FRAMEBUFFER,GL_DEPTH_ATTACHMENT,GL_RENDERBUFFER,reflection_depth);glFramebufferTexture2D(GL_FRAMEBUFFER,GL_COLOR_ATTACHMENT0,GL_TEXTURE_2D,planar_color,0);glViewport(0,0,w,h);glClearColor(0,0,0,0);glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);if(glCheckFramebufferStatus(GL_FRAMEBUFFER)!=GL_FRAMEBUFFER_COMPLETE)throw std::runtime_error("Planar framebuffer incomplete");environment_background(cam,scene.environment_strength);render_view(scene,cam,table->parent,true,n,d-.00005f);glBindTexture(GL_TEXTURE_2D,planar_color);glGenerateMipmap(GL_TEXTURE_2D);has_planar=true;++planar_updates;glBindFramebuffer(GL_FRAMEBUFFER,0);
}

void PreviewRenderer::environment_background(Camera& camera,float strength){glDisable(GL_DEPTH_TEST);glDepthMask(GL_FALSE);environment_shader->use();environment_shader->set_uniform("inverse_view",Matrix4f(camera.view().inverse()));environment_shader->set_uniform("strength",strength);environment_shader->set_uniform("perspective",camera.perspective);environment_shader->set_uniform("lens",Vector3f(std::tan(camera.fov_y_degrees*.00872664626f)*camera.aspect_ratio,std::tan(camera.fov_y_degrees*.00872664626f),0));glBindVertexArray(fullscreen_vao);glDrawArrays(GL_TRIANGLES,0,3);glBindVertexArray(0);glEnable(GL_DEPTH_TEST);glDepthMask(GL_TRUE);}
