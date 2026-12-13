// GL owner only. Destructive read of the bounded coalesced cue mask.
extern "C" JNIEXPORT jlong JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_benchmarkCreate(JNIEnv*,jclass,jlong live,jint scene){
    try{
        auto* a=get(live);
        if(!a||a->session.lan()||!a->session.shared_status().empty())return 0;
        auto work=editor::Workbench::create();if(!work)return 0;
        if(work->command("edit")!="OK EDIT")return 0;
        if(scene==1){
            if(work->command("map_stress")!="Physics stress yard selected"||work->command("play")!="OK PLAY")return 0;
        }else if(scene==2){
            if(work->command("convoy_route")!="OK PLAY")return 0;
        }else if(scene!=0)return 0;
        return static_cast<jlong>(reinterpret_cast<std::uintptr_t>(new App(std::move(*work),true)));
    }catch(...){return 0;}
}
extern "C" JNIEXPORT void JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_benchmarkBegin(JNIEnv*,jclass,jlong handle){
    if(auto* a=get(handle))try{a->begin_bench();}catch(...){a->bench_measure=false;}
}
extern "C" JNIEXPORT jstring JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_benchmarkResult(JNIEnv* env,jclass,jlong handle){
    auto* a=get(handle);if(!a||!a->bench_frames||a->bench_ms<=0||a->bench_times.empty())return str(env,"ERROR: no samples");
    a->bench_measure=false;
    auto& times=a->bench_times;std::sort(times.begin(),times.end());
    const auto low=[&](double fraction){
        const auto n=std::max<std::size_t>(1,static_cast<std::size_t>(std::ceil(times.size()*fraction)));
        double total=0;for(std::size_t i=0;i<n;++i)total+=times[times.size()-1-i];
        return 1000.0*n/total;
    };
    const auto& s=a->bench_last;
    std::ostringstream o;o<<std::fixed<<std::setprecision(3)
      <<"fps="<<1000.0*a->bench_frames/a->bench_ms<<" frames="<<a->bench_frames<<" ms="<<a->bench_ms
      <<" low1="<<low(.01)<<" low01="<<low(.001)<<" p99_ms="<<times[static_cast<std::size_t>(std::ceil(times.size()*.99))-1]<<" tail_samples="<<times.size()
      <<" max_ms="<<a->bench_max<<" over120="<<a->bench_over<<" stalls="<<a->bench_stalls
      <<" cpu_ms="<<a->bench_cpu/a->bench_frames<<" sim_ms="<<a->bench_sim/a->bench_frames<<" gpu_ms=";
    if(a->bench_gpu_count)o<<a->bench_gpu/a->bench_gpu_count;else o<<"N/A";
    o<<" gpu_samples="<<a->bench_gpu_count;
    diagnostics::write_simulation_metrics(o,a->session.editing(),false,a->bench_ticks,a->bench_dropped,a->bench_ms);
    a->bench_world.write(o);
    o<<" display_hz="<<a->display_hz<<" swap_accepted="<<a->swap_ok<<" render="<<s.render_width<<"x"<<s.render_height
      <<" actual_fxaa="<<s.fxaa<<" actual_texture="<<s.texture<<" actual_msaa="<<s.samples<<" actual_brightness="<<s.brightness
      <<" fallback_frames="<<a->bench_fallbacks<<" base_shader="<<s.base_shader<<" single_sample_depth="<<s.single_sample_depth<<" draws="<<s.draws<<" tris="<<s.triangles
      <<" bodies="<<(a->session.editing()?0:a->session.vehicle().world().body_count());
    const auto avg=[&](std::uint64_t value){return double(value)/a->bench_frames;};
    o<<" source_components_avg="<<avg(a->bench_components)<<" box_lod_saved_avg="<<avg(a->bench_box_saved)
      <<" merged_components_saved_avg="<<avg(a->bench_merged)
      <<" culled_components_avg="<<avg(a->bench_culled)<<" cylinder_lod_components_avg="<<avg(a->bench_cylinder_lod)
      <<" upload_bytes_avg="<<avg(a->bench_upload_bytes)<<" reused_bytes_avg="<<avg(a->bench_reused_bytes)
      <<" tris_avg="<<avg(a->bench_triangles)<<" draws_avg="<<avg(a->bench_draws);
    if(!a->session.editing()){
        unsigned grounded=0,sides=0;double max_side=0,max_bump=0;
        for(const auto& w:a->session.vehicle().wheels()){
            grounded+=w.contact;sides+=w.side_contact;max_side=std::max(max_side,w.side_penetration);max_bump=std::max(max_bump,w.bump_penetration);
        }
        o<<" wheel_grounded_last="<<grounded<<" wheel_side_last="<<sides<<" wheel_side_depth_last="<<max_side<<" wheel_bump_last="<<max_bump;
    }
    return str(env,o.str());
}
extern "C" JNIEXPORT void JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_benchmarkClose(JNIEnv*,jclass,jlong handle,jlong live){
    if(auto* a=get(handle)){a->gpu.release();a->renderer.release();delete a;}
    // Swap interval belongs to the EGL surface, not the benchmark App.
    if(auto* a=get(live)){a->cap=-1;a->swap=-1;}
}
extern "C" JNIEXPORT jlong JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_audioSample(JNIEnv*,jclass,jlong handle){
    auto* a=get(handle);if(!a)return 0;
    try{
        play::AudioFrame audio;audio.cues=a->audio_cues;audio.engine=a->audio_engine;a->audio_cues=0;
        if(a->session.editing()){a->audio_presentation.reset();a->audio_vehicle=0;a->audio_module_tick.reset();return 0;}
        const auto read_equipment=[](const physics::Vehicle& vehicle){
            std::vector<play::AudioEquipment> modules;modules.reserve(128);
            for(auto id:vehicle.winch_ids())if(auto w=vehicle.winch_state(id)){
                if(modules.size()>=128)break;
                modules.push_back({id,w->cargo,w->length,w->attached,false});
            }
            for(auto id:vehicle.gripper_ids())if(auto g=vehicle.grip_state(id)){
                if(modules.size()>=128)break;
                modules.push_back({id,g->cargo,0,false,false});
            }
            for(const auto& m:vehicle.mechanism_states()){
                if(modules.size()>=128)break;
                modules.push_back({m.part,0,m.position,true,false});
            }
            return modules;
        };
        std::vector<play::AudioEquipment> modules;
        bool sample_equipment=true;
        if(const auto& lan=a->session.lan()){
            if(!lan->audio_ready()){a->audio_presentation.reset();a->audio_module_tick.reset();return 0;}
            if(a->audio_recoveries!=lan->recoveries()){
                a->audio_recoveries=lan->recoveries();a->audio_presentation.reset();a->audio_module_tick.reset();
            }
            if(lan->roster())a->audio_presentation.roster(*lan->roster(),lan->player(),[&](physics::PlayerId id){
                const auto source=lan->audio_source(id);
                return source?play::audio_location(*source,lan->camera.target,lan->camera.yaw):play::AudioLocation{};
            },audio);
            if(lan->cargo())a->audio_presentation.cargo(*lan->cargo(),audio);
            lan->audio_rolling(audio);
            sample_equipment=lan->roster()&&lan->roster()->sounds.empty()&&lan->modules()&&a->audio_module_tick!=lan->modules()->tick;
            if(sample_equipment){
                a->audio_module_tick=lan->modules()->tick;
                for(const auto& m:lan->modules()->entries){
                    const bool winch=m.kind==net::ModuleKind::winch;
                    const bool actuator=m.kind==net::ModuleKind::servo||m.kind==net::ModuleKind::piston;
                    modules.push_back({m.part,m.cargo,m.position,actuator||(winch&&m.cargo!=0),false});
                }
            }
        }else{
            const auto selected=a->session.convoy()?a->session.convoy()->selected():0u;
            if(selected!=a->audio_vehicle){a->audio_presentation.reset_equipment();a->audio_vehicle=selected;}
            modules=read_equipment(a->session.vehicle());
            const auto* arena=a->session.convoy()?&a->session.convoy()->arena():a->session.match()?&a->session.match()->arena():nullptr;
            if(arena&&(!a->session.match()||a->session.match()->stats().result==play::MatchResult::running)){
                const auto local=selected?selected:1u;
                const auto& camera=a->session.camera();
                for(const auto& [id,v]:arena->vehicles())if(id!=local){
                    const auto at=play::audio_location(v.body().pose().center,camera.target,camera.yaw);
                    if(!v.wheels().empty()&&v.cab_operational()){
                        auto velocity=v.body().velocity();velocity.y=0;
                        play::rolling_source(audio,physics::norm(velocity),at);
                    }
                    a->audio_presentation.remote_equipment(id,read_equipment(v),at,audio);
                }
            }
        }
        if(sample_equipment)a->audio_presentation.equipment(std::move(modules),audio);
        if((audio.cues&(play::AudioFrame::success|play::AudioFrame::failure))!=0){audio.engine=0;audio.rolling=0;}
        return static_cast<jlong>(audio.packed());
    }catch(...){a->audio_presentation.reset();a->audio_module_tick.reset();return 0;}
}
