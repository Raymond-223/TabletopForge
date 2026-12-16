// Table-only controls. Numeric values modify the same Scene used by the renderer.
static void apply_camera_preset(Scene& scene,int preset){
    const Eigen::Vector3f positions[]={{1.15f,1.28f,1.55f},{0,.48f,1.95f},{0,2.3f,0},{.65f,.16f,1.15f},{-1.65f,.95f,-1.2f},{1.75f,.4f,0}};
    scene.main_camera.position=positions[preset];scene.main_camera.target=Eigen::Vector3f(0,preset==2?.72f:.36f,0);scene.main_camera.world_up=Eigen::Vector3f(0,1,0);scene.main_camera.last_forward=Eigen::Vector3f::Zero();
}
static unsigned int tabletop_photo_textures[7]{};
static void apply_light_preset(Scene& scene,int preset){
    scene.lights.clear();scene.ambient_strength=.18f;scene.environment_strength=.25f;auto add=[&](Eigen::Vector3f p,float power,Eigen::Vector3f color){Light l(p,power);l.color=color;scene.lights.push_back(l);};
    if(preset==0||preset==10){add({-1.5f,2.4f,1.2f},18,{1,.88f,.72f});add({1.4f,1.5f,-.9f},9,{.45f,.65f,1});add({-.8f,1,-1.4f},12,{1,1,1});}
    else if(preset==1)add({-1.2f,1.4f,0},18,{1,1,1});else if(preset==2)add({1.2f,1.4f,0},18,{1,1,1});else if(preset==3)add({0,1.2f,1.4f},18,{1,1,1});else if(preset==4)add({0,1.2f,-1.4f},18,{1,1,1});else if(preset==5)add({0,2,0},18,{1,1,1});else if(preset==6)add({0,.25f,.25f},8,{1,1,1});
    else if(preset==7){add({-1,1.6f,1},16,{1,.1f,.08f});add({1,1.6f,1},16,{.08f,.18f,1});}else if(preset==8){add({-1,1.6f,1},14,{1,.65f,.3f});add({1,1.6f,-1},14,{.25f,.5f,1});}
    else if(preset==9){scene.ambient_strength=0;scene.environment_strength=0;}
}
static void tabletop_panel(Scene& scene,float width){
    static bool spin=false,photo_open=false;static int camera_preset=6,light_preset=11,selected=0,photo=2;
    ImGui::SetNextWindowPos(ImVec2(width-std::clamp(width*.27f,260.0f,365.0f),30),ImGuiCond_Always);ImGui::SetNextWindowSize(ImVec2(std::clamp(width*.27f,260.0f,365.0f),std::max(120.0f,ImGui::GetIO().DisplaySize.y-30)),ImGuiCond_Always);
    if(ImGui::Begin("Properties")){
        ImGui::Text("CPU %.1f ms / %.1f FPS",scene.frame_ms,ImGui::GetIO().Framerate);ImGui::Text("Shadow %.2f | Reflections %.2f | Main %.2f",scene.shadow_ms,scene.reflection_ms,scene.main_ms);
        ImGui::Combo("Quality",&scene.quality,"Low\0Medium\0High\0");ImGui::Combo("View data",&scene.debug_mode,"Beauty\0Clay\0Wireframe\0Shadow only\0Reflection only\0Normals\0Depth\0Object ID\0");ImGui::Checkbox("Scene reflections",&scene.enable_reflections);ImGui::Checkbox("Indirect AO",&scene.enable_ao);ImGui::TextWrapped("F1: hide UI. F12: export viewport PNG.");
        if(ImGui::CollapsingHeader("Camera",ImGuiTreeNodeFlags_DefaultOpen)){
        if(ImGui::Combo("Preset",&camera_preset,"Overview\0Front\0Exact top\0Underside\0Rear diagonal\0Side\0Custom/current\0") && camera_preset<6)apply_camera_preset(scene,camera_preset);
        static int focus=0;
        auto fit=[&](int index){
            Eigen::Vector3f lo=Eigen::Vector3f::Constant(1e10f),hi=-lo;
            for(size_t i=0;i<scene.groups.size();++i){auto& g=scene.groups[i];if(!g->visible||g->name=="ground"||g->name=="Shadow_floor"||(index>0&&i!=static_cast<size_t>(index-1)))continue;auto b=g->bounds();lo=lo.cwiseMin(b.first);hi=hi.cwiseMax(b.second);}
            if(lo.x()>hi.x())return;auto& c=scene.main_camera;Eigen::Vector3f direction=c.position-c.target;if(direction.norm()<1e-5f)direction={1,1,1};
            const float radius=std::max(.001f,(hi-lo).norm()*.5f);const float half=std::atan(std::tan(c.fov_y_degrees*3.14159265f/360)*std::min(1.0f,c.aspect_ratio));
            c.target=(lo+hi)*.5f;c.position=c.target+direction.normalized()*(radius/std::sin(half)*1.12f);c.ortho_height=2.24f*radius/std::min(1.0f,c.aspect_ratio);c.near_plane=.0001f;c.sanitize();
        };
        if(ImGui::Combo("Focus",&focus,"Scene\0Table\0Cushion\0Tissue\0Bottle\0Controller\0"))fit(focus);
        if(ImGui::Button("Fit All"))fit(0);ImGui::SameLine();if(ImGui::Button("Reset Camera")){apply_camera_preset(scene,0);fit(0);}
        ImGui::TextUnformatted("Position XYZ (m)");ImGui::SetNextItemWidth(-1);ImGui::DragFloat3("##position",scene.main_camera.position.data(),.01f,-10,10,"%.3f");
        ImGui::TextUnformatted("Look-at target XYZ (m)");ImGui::SetNextItemWidth(-1);ImGui::DragFloat3("##target",scene.main_camera.target.data(),.005f,-10,10,"%.3f");
        if((scene.main_camera.position-scene.main_camera.target).squaredNorm()<.0001f)ImGui::TextWrapped("Position and target are too close; view fallback is active.");
        bool perspective=scene.main_camera.perspective;if(ImGui::Checkbox("Perspective",&perspective))scene.main_camera.set_projection(perspective);
        ImGui::SliderFloat("FoV",&scene.main_camera.fov_y_degrees,10,100,"%.1f deg");
        ImGui::DragFloat("Ortho height",&scene.main_camera.ortho_height,.005f,.0001f,10000,"%.4f m");
        ImGui::Separator();
        auto delta=scene.main_camera.position-scene.main_camera.target;float radius=std::max(.05f,delta.norm());
        float azimuth=std::atan2(delta.x(),delta.z())*180/3.14159265f;
        float elevation=std::asin(std::clamp(delta.y()/radius,-1.0f,1.0f))*180/3.14159265f;
        bool changed=ImGui::SliderFloat("Azimuth",&azimuth,-180,180,"%.1f deg");
        changed=ImGui::SliderFloat("Elevation",&elevation,-89,90,"%.1f deg")||changed;
        changed=ImGui::SliderFloat("Distance",&radius,.2f,6,"%.2f m")||changed;
        if(changed){float a=azimuth*3.14159265f/180,e=elevation*3.14159265f/180;scene.main_camera.position=scene.main_camera.target+Eigen::Vector3f(radius*std::cos(e)*std::sin(a),radius*std::sin(e),radius*std::cos(e)*std::cos(a));}
        ImGui::Checkbox("Auto orbit",&spin);
        static float speed=.25f;ImGui::SliderFloat("Orbit rad/s",&speed,-2,2);if(spin)scene.main_camera.orbit(Eigen::Quaternionf(Eigen::AngleAxisf(ImGui::GetIO().DeltaTime*speed,Eigen::Vector3f::UnitY())));
        ImGui::Separator();ImGui::TextWrapped("Ctrl+click a numeric field to type a value. Alt+drag: orbit; Ctrl+drag: pan; wheel: zoom.");
        static std::string status;if(ImGui::Button("Save scene + settings"))status=scene.save("scene")?"Saved successfully":scene.last_error;ImGui::TextWrapped("%s",status.c_str());
        if(ImGui::Button("Reload saved scene")){scene.selected_object=nullptr;scene.selected_element=std::monostate();scene.load("scene");selected=0;spin=false;}
        }
        ImGui::Separator();
        ImGui::TextUnformatted("TABLETOP SCENE");static float factor=1;ImGui::InputFloat("Scene scale factor",&factor);if(ImGui::Button("Apply scene scale")&&std::isfinite(factor)&&factor>.0001f&&factor<10000){const auto pivot=scene.main_camera.target;for(auto& g:scene.groups){g->translation=pivot+(g->translation-pivot)*factor;g->scale*=factor;}factor=1;}if(ImGui::Button("Restore photo layout"))for(auto& g:scene.groups)g->reset();
        static nlohmann::json previous_lights;auto current=nlohmann::json(scene.lights);if(!previous_lights.is_null()&&current!=previous_lights)light_preset=11;
        if(ImGui::Combo("Rig",&light_preset,"Studio\0Left Only\0Right Only\0Front Only\0Back Only\0Top Only\0Below Only\0Red + Blue\0Warm + Cool\0Blackout\0Original Photo (estimate)\0Custom\0")&&light_preset<11){apply_light_preset(scene,light_preset);selected=0;}previous_lights=nlohmann::json(scene.lights);
        if(ImGui::Button("Add light") && scene.lights.size()<4)scene.lights.emplace_back(Eigen::Vector3f(1,1.5f,1),12.0f);
        ImGui::SameLine();ImGui::Text("%d / 4",static_cast<int>(scene.lights.size()));
        if(!scene.lights.empty()){
            selected=std::clamp(selected,0,static_cast<int>(scene.lights.size())-1);
            ImGui::SliderInt("Light index",&selected,0,static_cast<int>(scene.lights.size())-1);
            auto light=std::next(scene.lights.begin(),selected);
            ImGui::Checkbox("Enabled",&light->enabled);ImGui::Checkbox("Light shadows",&light->shadow_enabled);ImGui::SliderFloat("Emitter radius",&light->radius,0,.3f,"%.3f m");
            ImGui::TextUnformatted("Light position XYZ (m)");ImGui::SetNextItemWidth(-1);ImGui::DragFloat3("##lightpos",light->position.data(),.01f,-5,5,"%.3f");
            ImGui::SliderFloat("Intensity",&light->intensity,0,60,"%.2f");
            ImGui::ColorEdit3("Color",light->color.data());
            if(ImGui::Button("Remove selected light")){scene.selected_element=std::monostate();scene.lights.erase(light);selected=0;}
        }
        ImGui::Separator();ImGui::Checkbox("Per-light shadows",&scene.enable_shadows);
        ImGui::SliderFloat("Ambient",&scene.ambient_strength,0,1,"%.3f");
        ImGui::SliderFloat("Environment",&scene.environment_strength,0,1,"%.3f");
        bool ground=true;for(auto& group:scene.groups)if((group->name=="Shadow_floor" || group->name=="ground"))for(auto& obj:group->objects)ground=obj->visible;
        if(ImGui::Checkbox("Shadow receiver floor",&ground))for(auto& group:scene.groups)if((group->name=="Shadow_floor" || group->name=="ground"))for(auto& obj:group->objects)obj->visible=ground;
        ImGui::TextWrapped("Each enabled light casts its own shadow. Ambient and environment remain visible when direct lights are off; set both to 0 for blackout.");
        ImGui::Separator();
        if(ImGui::CollapsingHeader("Assets / material inspection")){
            for(auto& g:scene.groups){
                if(ImGui::TreeNode(g->name.c_str())){
                    if(ImGui::Button("Select whole asset")&&!g->objects.empty()){scene.selected_group=g.get();scene.selected_object=g->objects.front().get();scene.selected_element=scene.selected_object;}
                    ImGui::Checkbox("Asset visible",&g->visible);ImGui::Checkbox("Asset casts",&g->casts_shadow);ImGui::Checkbox("Asset receives",&g->receives_shadow);ImGui::DragFloat3("Asset translation",g->translation.data(),.005f);ImGui::DragFloat3("Asset scale",g->scale.data(),.01f,.0001f,10000);static float angle[3]={};ImGui::InputFloat3("Rotation delta XYZ",angle);if(ImGui::Button("Apply asset rotation")){Eigen::Quaternionf q=Eigen::AngleAxisf(angle[2]*.0174532925f,Eigen::Vector3f::UnitZ())*Eigen::AngleAxisf(angle[1]*.0174532925f,Eigen::Vector3f::UnitY())*Eigen::AngleAxisf(angle[0]*.0174532925f,Eigen::Vector3f::UnitX());g->rotation=(q*g->rotation).normalized();}if(ImGui::Button("Reset asset"))g->reset();
                    for(auto& o:g->objects){ImGui::PushID(static_cast<int>(o->id));
                        if(ImGui::TreeNode(o->name.c_str())){
                            ImGui::Checkbox("Visible",&o->visible);ImGui::Checkbox("Casts shadows",&o->casts_shadow);ImGui::Checkbox("Receives shadows",&o->receives_shadow);
                            auto& mat=dynamic_cast<PhongMaterial&>(*o->material);
                            ImGui::ColorEdit3("Albedo",mat.diffuse.data());ImGui::SliderFloat("Metallic (-1 auto)",&mat.metallic,-1,1);ImGui::SliderFloat("Transmission (-1 auto)",&mat.transmission,-1,1);ImGui::SliderFloat("Opacity",&mat.opacity,0,1);ImGui::DragFloat3("Absorption",mat.absorption.data(),.05f,0,20);ImGui::SliderFloat("Thickness scale (-1 auto)",&mat.thickness_scale,-1,2);ImGui::SliderFloat("Roughness",&mat.roughness,.04f,1);ImGui::SliderFloat("IOR",&mat.ior,1.0f,1.8f);ImGui::SliderFloat("Normal strength",&mat.normal_strength,0,2);
                            ImGui::TreePop();
                        }ImGui::PopID();
                    }ImGui::TreePop();
                }
            }
        }
        ImGui::Separator();
        if(ImGui::CollapsingHeader("Photo comparison",ImGuiTreeNodeFlags_DefaultOpen)){
            ImGui::SliderInt("Photo",&photo,0,6);if(ImGui::Button("Use estimated photo camera")){std::ifstream file("photo_cameras.json");if(file){nlohmann::json entries;file>>entries;entries.at(photo).at("camera").get_to(scene.main_camera);}}
            auto& tex=tabletop_photo_textures;static int w[7]={},h[7]={};
            const char* paths[]={"photos/007da8d8facfe48c8f70fe191cfe9290.jpg","photos/41dbd5da0c379687ae28d7b4f59d7aba.jpg","photos/65ec6ffc2b5cabb9192b9efc8670c3d4.jpg","photos/a5600c8e84df659a07adae0b333bf5d2.jpg","photos/b08f41d83c3f175b2719038fe2e8238d.jpg","photos/c579f156c1a03e2c70f8748f12204153.jpg","photos/cb2643034b713d4c1c86b7f706762b2a.jpg"};
            if(!tex[photo]){int n;auto data=stbi_load(paths[photo],&w[photo],&h[photo],&n,4);if(data){glGenTextures(1,&tex[photo]);glBindTexture(GL_TEXTURE_2D,tex[photo]);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_LINEAR);glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_LINEAR);glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,w[photo],h[photo],0,GL_RGBA,GL_UNSIGNED_BYTE,data);stbi_image_free(data);}}
            if(tex[photo]){float scale=std::min(320.0f/static_cast<float>(w[photo]),175.0f/static_cast<float>(h[photo]));ImGui::Image((ImTextureID)(intptr_t)tex[photo],ImVec2(w[photo]*scale,h[photo]*scale));}
        }
    }ImGui::End();(void)photo_open;
}

