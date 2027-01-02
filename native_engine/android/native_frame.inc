extern "C" JNIEXPORT jstring JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_frame(JNIEnv* env,jclass,jlong handle,jint width,jint height,jfloat throttle,jfloat steer,jboolean brake,jfloat yaw,jfloat pitch,jfloat zoom,jboolean coil,jboolean reset,jboolean extended,jint fps_cap,jboolean vsync,jfloat display_hz,jint render_scale,jboolean linear_upscale,jboolean material_detail,jboolean fxaa_request,jboolean texture_detail,jint brightness_request,jint samples_request,jboolean detailed_models,jint vegetation_quality,jfloat input_age_ms){
    auto* a=get(handle);if(!a)return str(env,"ERROR: no session");
    try{
        const auto entered=Clock::now();
        if(reset==JNI_TRUE){a->reset_clock();log(*a,"timing_epoch reason=resume_or_settings");}
        const int cap=diagnostics::valid_fps_cap(fps_cap)?fps_cap:static_cast<int>(a->policy.fps_limit);
        const int swap=vsync==JNI_TRUE?1:0;
        if(a->cap!=cap||a->swap!=swap){
            a->cap=cap;a->swap=swap;a->reset_clock();
            const auto display=eglGetCurrentDisplay();
            a->swap_ok=display!=EGL_NO_DISPLAY&&eglSwapInterval(display,swap)==EGL_TRUE;
            log(*a,"settings cap="+std::to_string(cap)+" vsync_request="+std::to_string(swap)+" accepted="+std::to_string(a->swap_ok));
        }
        if(width<=0||height<=0)return nullptr;
        const double refresh=std::isfinite(display_hz)&&display_hz>=1&&display_hz<=1000?display_hz:0;
        const double target=diagnostics::pacing_target(static_cast<unsigned>(cap),refresh,swap!=0);
        if(std::abs(target-a->target_hz)>0.25||std::abs(refresh-a->display_hz)>0.25){
            a->target_hz=target;a->display_hz=refresh;
            a->monitor.set_target(target);a->monitor.reset();
            a->reset_perf();a->gpu.reset_samples();a->next_gpu_sample={};
            a->interval_frames=0;a->interval_ms=a->peak_fps=0;
            log(*a,"timing_epoch reason=pacing_reference display_hz="+(refresh>0?std::to_string(refresh):"N/A")+" target_hz="+std::to_string(target));
        }
        if(a->uploaded_terrain!=a->session.terrain_revision()){
            if(!a->renderer.set_terrain(a->session.ground(),120))return str(env,"ERROR: terrain upload");
            a->uploaded_terrain=a->session.terrain_revision();
            a->reset_clock();log(*a,"timing_epoch reason=terrain_upload");
        }
        if(width!=a->last_width||height!=a->last_height){
            a->last_width=width;a->last_height=height;
            a->reset_clock();
            log(*a,"viewport="+std::to_string(width)+"x"+std::to_string(height));
        }
        const int quality_scale=std::clamp(static_cast<int>(render_scale),50,100);
        const bool linear=linear_upscale==JNI_TRUE,material=material_detail==JNI_TRUE,coils=coil==JNI_TRUE;
        const bool fxaa=fxaa_request==JNI_TRUE,texture=texture_detail==JNI_TRUE,models=detailed_models==JNI_TRUE;
        const int brightness=std::clamp(static_cast<int>(brightness_request),80,120);
        const int samples=samples_request==2||samples_request==4?samples_request:0;
        if(a->last_vegetation!=vegetation_quality||a->last_samples!=samples||a->last_scale!=quality_scale||a->last_linear!=linear||a->last_material!=material||a->last_coil!=coils||a->last_fxaa!=fxaa||a->last_texture!=texture||a->last_brightness!=brightness||a->last_models!=models){
            a->last_vegetation=vegetation_quality;a->last_scale=quality_scale;a->last_linear=linear;a->last_material=material;a->last_coil=coils;a->last_fxaa=fxaa;a->last_texture=texture;a->last_brightness=brightness;a->last_samples=samples;a->last_models=models;
            a->reset_clock();
            log(*a,"timing_epoch reason=graphics scale="+std::to_string(quality_scale)+" linear="+std::to_string(linear)+" material="+std::to_string(material)+" coil="+std::to_string(coils)+" fxaa="+std::to_string(fxaa)+" texture="+std::to_string(texture)+" brightness="+std::to_string(brightness)+" msaa_requested="+std::to_string(samples)+" models="+std::to_string(models)+" vegetation="+std::to_string(vegetation_quality));
        }
        if(a->started&&a->cap>0){
            const auto period=std::chrono::nanoseconds(1000000000/a->cap);
            std::this_thread::sleep_until(a->last+period);
        }
        const auto now=Clock::now();
        const auto elapsed=a->started?std::chrono::duration_cast<std::chrono::nanoseconds>(now-a->last):std::chrono::nanoseconds(0);
        a->last=now;a->started=true;
        const bool details=extended==JNI_TRUE;
        const bool gpu_sample=now>=a->next_gpu_sample;
        if(gpu_sample)a->next_gpu_sample=now+std::chrono::milliseconds(200);
        a->session.camera_input(yaw,pitch,zoom);
        a->session.spring_style=coil==JNI_TRUE?cv::render::SpringStyle::coil:cv::render::SpringStyle::simple;
        a->session.set_detailed_models(models);
        a->maybe_start_lan_replay();
        auto frame=a->session.advance(elapsed,{throttle,steer,brake==JNI_TRUE},a->recording.active(),&a->frame_storage);
        auto matrix=a->session.view_camera().matrix(double(width)/height);
        if(!frame||!matrix){
            if(frame)a->frame_storage=std::move(frame->batches);
            return str(env,"ERROR: simulation");
        }
        if(a->recording.active()){
            if(!frame->replay_scene)a->recording.stop();
            else if(a->lan_replay_tick){
                // Client physics ticks are zero. Use authoritative snapshot progress,
                // and end the fragment at disconnect/resync or terrain replacement.
                const auto& lan=a->session.lan();
                const bool round_valid=!a->recording.automatic()||(lan&&lan->roster()&&lan->roster()->competition!=net::Competition::none&&a->lan_round_capture.matches(lan->roster()->round));
                if(!round_valid||!lan||!lan->replay_ready()||a->lan_replay_terrain!=lan->terrain_generation()||lan->snapshot_tick()<*a->lan_replay_tick||lan->snapshot_tick()-*a->lan_replay_tick>UINT32_MAX)a->recording.stop();
                else{
                    const auto tick=lan->snapshot_tick();
                    lan->replay_audio(a->lan_replay_audio,a->lan_replay_module_tick,frame->audio);
                    std::optional<std::uint32_t> viewer;
                    if(lan->roster()&&lan->player()&&std::binary_search(lan->roster()->players.begin(),lan->roster()->players.end(),lan->player()))viewer=lan->player();
                    const auto captured=a->recording.observe(App::replay_now(),static_cast<unsigned>(tick-*a->lan_replay_tick),*frame->replay_scene,a->session.camera(),frame->audio.packed(),lan->roster()?&*lan->roster():nullptr,lan->cargo()?&*lan->cargo():nullptr,viewer,lan->cargo_marker());
                    a->lan_replay_tick=tick;
                    // Wait for a real sampled terminal frame, rather than losing the result
                    // at the 20 Hz sampling boundary. Round-change guard remains above.
                    if(a->recording.automatic()&&lan->roster()&&lan->roster()->phase!=net::MatchPhase::running&&captured!=replay::Timeline::Append::ignored)a->recording.stop();
                }
            }else if(!a->session.lan()){
                const auto local=a->local_objective();const auto ai=a->ai_objective();
                const auto detail=local?a->convoy_detail(*local,frame->alpha):std::nullopt;
                replay::ReplayDetails extras;
                if(local&&(local->kind==replay::LocalKind::training||local->kind==replay::LocalKind::combined))extras.targets=std::move(frame->replay_target_bars);
                if(detail&&a->session.convoy()){
                    const auto& c=*a->session.convoy();replay::ConvoyCondition condition;
                    for(const auto& [id,v]:c.arena().vehicles())if(id>=1&&id<=3)condition.integrity[id-1]=v.block_integrity();
                    condition.maintenance_damage=c.maintenance_damage();condition.overhaul_price=c.overhaul_price();
                    extras.condition=condition;
                }
                const auto captured=a->recording.observe(App::replay_now(),frame->ticks,*frame->replay_scene,a->session.camera(),frame->audio.packed(),nullptr,nullptr,{},{},local,ai,detail,extras);
                const bool terminal=(local&&local->result!=maps::Result::running)||(ai&&ai->result!=0);
                a->local_terminal_pending=terminal&&captured==replay::Timeline::Append::ignored;
                if(terminal&&!a->local_terminal_pending){a->collect_results();a->finish_automatic();}
            }
            else a->recording.stop();
            if(frame->audio.cues&(play::AudioFrame::success|play::AudioFrame::failure)){a->collect_results();a->finish_automatic();}
        }
        const double sim_ms=std::chrono::duration<double,std::milli>(Clock::now()-now).count();
        if(a->session.editing()||a->session.lan())a->audio_cues=a->audio_engine=0;
        else{
            a->audio_cues|=frame->audio.cues;
            if(frame->ticks)a->audio_engine=frame->audio.engine;
        }
        if(!a->session.editing()&&a->session.match())
            a->session.match()->append_minimap(frame->batches,double(width)/height);
        if(gpu_sample)a->gpu.begin();
        a->renderer.set_vegetation_quality(static_cast<unsigned>(vegetation_quality));
        auto stats=a->renderer.render(frame->batches,*matrix,width,height,quality_scale,linear,material,fxaa,texture,brightness,samples);
        a->frame_storage=std::move(frame->batches);
        a->gpu.end();
        // GPU queries sampled at 5 Hz, including with extended HUD disabled.
        if(!stats)return str(env,"ERROR: "+a->renderer.error());
        if(a->last_render_width!=stats->render_width||a->last_render_height!=stats->render_height||a->last_scale_fallback!=stats->scale_fallback||a->last_effective_fxaa!=stats->fxaa||a->last_effective_texture!=stats->texture||a->last_effective_brightness!=stats->brightness||a->last_post_fallback!=stats->post_fallback||a->last_effective_samples!=stats->samples||a->last_msaa_fallback!=stats->msaa_fallback){
            a->last_render_width=stats->render_width;a->last_render_height=stats->render_height;a->last_scale_fallback=stats->scale_fallback;a->last_effective_fxaa=stats->fxaa;a->last_effective_texture=stats->texture;a->last_effective_brightness=stats->brightness;a->last_post_fallback=stats->post_fallback;a->last_effective_samples=stats->samples;a->last_msaa_fallback=stats->msaa_fallback;
            log(*a,"render_target="+std::to_string(stats->render_width)+"x"+std::to_string(stats->render_height)+" scale_fallback="+std::to_string(stats->scale_fallback)+" fxaa="+std::to_string(stats->fxaa)+" texture="+std::to_string(stats->texture)+" brightness="+std::to_string(stats->brightness)+" post_fallback="+std::to_string(stats->post_fallback)+" msaa="+std::to_string(stats->samples)+" msaa_fallback="+std::to_string(stats->msaa_fallback));
        }
        const double submit_ms=std::chrono::duration<double,std::milli>(Clock::now()-now).count();
        if(details&&(a->metrics.last==Clock::time_point{}||now-a->metrics.last>=std::chrono::seconds(1)))a->metrics.sample(now);
        if(elapsed.count()>0){
            cv::diagnostics::Frame f;
            f.ms=std::chrono::duration<double,std::milli>(elapsed).count();
            ++a->interval_frames;a->interval_ms+=f.ms;
            f.cpu_ms=submit_ms;f.gpu_ms=a->gpu.latest();
            if(details){f.cpu_percent=a->metrics.cpu;f.resident_bytes=a->metrics.rss;}
            f.physics_ticks=frame->ticks;f.dropped_ticks=frame->dropped;
            ++a->perf_frames;a->perf_ms+=f.ms;a->perf_sim_ms+=sim_ms;a->perf_submit_ms+=submit_ms;
            a->perf_ticks+=f.physics_ticks;a->perf_dropped+=f.dropped_ticks;
            if(std::isfinite(input_age_ms)&&input_age_ms>=0&&input_age_ms<=60000){
                const double age=input_age_ms+std::chrono::duration<double,std::milli>(now-entered).count();
                ++a->perf_inputs;a->perf_input_ms+=age;a->perf_input_max=std::max(a->perf_input_max,age);
            }
            if(a->bench_measure){
                if(a->bench_skip)a->bench_skip=false;
                else{
                    ++a->bench_frames;a->bench_ms+=f.ms;a->bench_cpu+=submit_ms;a->bench_sim+=sim_ms;
                    a->bench_max=std::max(a->bench_max,f.ms);
                    a->bench_ticks+=f.physics_ticks;a->bench_dropped+=f.dropped_ticks;
                    a->bench_world.merge(frame->world_metrics);
                    a->bench_over+=f.ms>1000.0/120.0;a->bench_stalls+=f.ms>25;
                    if(a->bench_times.size()<65536)a->bench_times.push_back(f.ms);
                    if(a->gpu.serial()!=a->bench_gpu_serial){
                        a->bench_gpu_serial=a->gpu.serial();
                        if(auto ms=a->gpu.latest()){a->bench_gpu+=*ms;++a->bench_gpu_count;}
                    }
                    a->bench_fallbacks+=stats->scale_fallback||stats->post_fallback||stats->msaa_fallback||stats->texture!=texture||stats->fxaa!=fxaa||stats->samples!=samples||stats->brightness!=brightness;
                    a->bench_components+=stats->source_components;
                    a->bench_box_saved+=stats->box_lod_saved;
                    a->bench_merged+=stats->merged_components_saved;
                    a->bench_culled+=stats->culled_components;
                    a->bench_cylinder_lod+=stats->cylinder_lod_components;
                    a->bench_upload_bytes+=stats->uploaded_bytes;
                    a->bench_reused_bytes+=stats->reused_bytes;
                    a->bench_triangles+=stats->triangles;a->bench_draws+=stats->draws;
                    a->bench_last=*stats;
                }
            }
            const auto e=a->monitor.record(f);
            if(details&&e&&(e->stutter||e->physics_overrun)&&
               (a->last_event==Clock::time_point{}||now-a->last_event>=std::chrono::seconds(1))){
                a->last_event=now;
                log(*a,"lag frame_ms="+std::to_string(f.ms)+" budget_ms="+std::to_string(1000.0/a->target_hz)
                    +" mode="+(a->session.editing()?"edit":"play")+" terrain_rev="+std::to_string(a->session.terrain_revision())
                    +" dropped="+std::to_string(f.dropped_ticks)+" freeze="+std::to_string(e->freeze)
                    +" draws="+std::to_string(stats->draws)+" tris="+std::to_string(stats->triangles));
            }
        }
        if(a->perf_ms>=2000&&a->perf_frames){
            const auto s=a->monitor.snapshot();
            std::ostringstream line;line<<std::fixed<<std::setprecision(2)
                <<"perf fps="<<1000.0*a->perf_frames/a->perf_ms<<" frames="<<a->perf_frames<<" window_ms="<<a->perf_ms
                <<" low1="<<s.low1<<" low01="<<s.low01<<" max_ms="<<s.max_ms<<" rolling_frames="<<s.count<<" sim_and_batches_ms="<<a->perf_sim_ms/a->perf_frames
                <<" cpu_frame_work_ms="<<a->perf_submit_ms/a->perf_frames<<" gpu_draw_sample_ms=";
            if(auto gpu=a->gpu.latest())line<<*gpu;else line<<"N/A";
            diagnostics::write_simulation_metrics(line,a->session.editing(),a->session.lan().has_value(),a->perf_ticks,a->perf_dropped,a->perf_ms);
            line<<" input_samples="<<a->perf_inputs<<" input_to_frame_avg_ms=";
            if(a->perf_inputs)line<<a->perf_input_ms/a->perf_inputs<<" input_to_frame_max_ms="<<a->perf_input_max;
            else line<<"N/A input_to_frame_max_ms=N/A";
            line<<" render="<<stats->render_width<<"x"<<stats->render_height<<" material="<<material<<" coil="<<coils<<" texture="<<stats->texture
                <<" base_shader="<<stats->base_shader<<" fxaa="<<stats->fxaa<<" msaa="<<stats->samples<<" post_draws="<<stats->post_draws<<" draws="<<stats->draws
                <<" instances="<<stats->instances<<" tris="<<stats->triangles<<" upload_bytes="<<stats->uploaded_bytes
                <<" reused_bytes="<<stats->reused_bytes<<" upload_batches="<<stats->upload_batches<<" reused_batches="<<stats->reused_batches
                <<" source_components="<<stats->source_components<<" box_lod_saved="<<stats->box_lod_saved
                <<" culled_components="<<stats->culled_components<<" cylinder_lod_components="<<stats->cylinder_lod_components
                <<" merged_components_saved="<<stats->merged_components_saved
                <<" terrain_chunks="<<stats->terrain_chunks<<" terrain_culled_chunks="<<stats->terrain_culled_chunks
                <<" terrain_triangles="<<stats->terrain_triangles<<" terrain_culled_triangles="<<stats->terrain_culled_triangles
                <<" terrain_lod_chunks="<<stats->terrain_lod_chunks<<" terrain_lod_saved="<<stats->terrain_lod_saved
                <<" vegetation_chunks="<<stats->vegetation_chunks<<" vegetation_culled_chunks="<<stats->vegetation_culled_chunks
                <<" vegetation_triangles="<<stats->vegetation_triangles<<" vegetation_lod_saved="<<stats->vegetation_lod_saved
                <<" vegetation_draws="<<stats->vegetation_draws<<" vegetation_instances="<<stats->vegetation_instances
                <<" vegetation_shared_vertices="<<stats->vegetation_shared_vertices;
            log(*a,line.str());a->reset_perf();
        }
        if(a->interval_ms<1000)return nullptr;
        const double current=1000.0*a->interval_frames/a->interval_ms;
        a->peak_fps=std::max(a->peak_fps,current);
        a->interval_frames=0;a->interval_ms=0;
        std::ostringstream out;out<<std::fixed<<std::setprecision(1)<<"FPS "<<current;
        std::ostringstream diagnostic,gameplay,priority;
        // Presentation-only values from this report's authoritative snapshot.
        // -1 means unavailable, never a fabricated zero.
        double speed=-1,heat=-1,integrity=-1,seconds=-1;
        long long overheated=-1,completed=-1,total=-1,loaded=-1,reserve=-1,group=-1;
        int objective=0; // 0 none, 1 mission, 2 training, 3 combined, 4 match, 5 network race, 6 cooperative cargo
        int timer=0; // 0 none, 1 elapsed, 2 remaining
        diagnostic<<std::fixed<<std::setprecision(1);
        gameplay<<std::fixed<<std::setprecision(1);
        priority<<std::fixed<<std::setprecision(1);
        if(details){
            diagnostic<<"\nRender "<<stats->render_width<<"x"<<stats->render_height<<" | scale "<<quality_scale<<"% | fallback "<<stats->scale_fallback<<" | FXAA "<<stats->fxaa<<" | texture "<<stats->texture<<" | brightness "<<stats->brightness<<"% | post fallback "<<stats->post_fallback<<" | post draws "<<stats->post_draws<<" | MSAA "<<stats->samples<<"/"<<samples<<" | MSAA fallback "<<stats->msaa_fallback;
            const auto s=a->monitor.snapshot();
            diagnostic<<"\nAvg "<<s.fps<<" | peak "<<a->peak_fps<<" | 1% "<<s.low1<<" | 0.1% "<<s.low01<<" | window "<<s.count
               <<"\nCPU (process/all cores) ";
            if(a->metrics.cpu)diagnostic<<*a->metrics.cpu<<"%";else diagnostic<<"N/A";
            diagnostic<<" | GPU N/A | RSS ";
            if(a->metrics.rss)diagnostic<<double(*a->metrics.rss)/(1024*1024)<<" MiB";else diagnostic<<"N/A";
            diagnostic<<"\nCPU frame work "<<submit_ms<<" ms | GPU draw ";
            if(auto gpu=a->gpu.latest())diagnostic<<*gpu<<" ms";else diagnostic<<"N/A";
            diagnostic<<" | max "<<s.max_ms
               <<" ms | budget "<<s.budget_ms<<" ms | display Hz ";
            if(a->display_hz>0)diagnostic<<a->display_hz;else diagnostic<<"N/A";
            diagnostic<<"\nOver budget (window) "<<s.window_over_budget<<"/"<<s.count
               <<" | long intervals (>1.5x) "<<s.window_long_intervals<<"/"<<s.count
               <<"\nEpoch frames "<<s.total_frames<<" | over budget "<<s.over_budget<<" | long "<<s.long_intervals
               <<" | stalls "<<s.stutters<<" | freezes "<<s.freezes<<" | dropped ticks "<<s.dropped_ticks
               <<"\nDraws "<<stats->draws<<" | tris "<<stats->triangles<<" | bodies "<<(a->session.lan()?std::string("N/A"):std::to_string(a->session.editing()?0:a->session.vehicle().world().body_count()))
               <<" | mode "<<(a->session.editing()?"edit":"play")
               <<"\nTerrain chunks "<<(stats->terrain_chunks-stats->terrain_culled_chunks)<<"/"<<stats->terrain_chunks<<" | tris "<<stats->terrain_triangles<<" | LOD saved "<<stats->terrain_lod_saved
               <<"\nVegetation tris "<<stats->vegetation_triangles<<" | LOD saved "<<stats->vegetation_lod_saved
               <<" | plants "<<stats->vegetation_instances<<" | draws "<<stats->vegetation_draws
               <<" | spring "<<(coil==JNI_TRUE?"coil":"simple")<<" | cap "<<a->cap<<" | swap request "<<(a->swap_ok?"OK":"N/A");
        }
        if(a->session.editing()){auto shared=a->session.shared_status();if(!shared.empty())gameplay<<"\nShared editor | "<<shared;}
        if(!a->session.editing()&&a->session.report()){
            const auto& r=*a->session.report();
            speed=std::abs(r.speed);heat=std::max(0.0,r.heat*100);overheated=static_cast<long long>(r.overheated);
            gameplay<<"\nHeat "<<r.heat*100<<"% | overheated "<<r.overheated<<" | speed "<<r.speed<<" m/s";
            if(details){
                const auto& w=r.world;
                diagnostic<<"\nVehicle impacts "<<w.impacts.size()<<" | damage events "<<r.damage_events
                   <<"\nPhysics: sleep "<<w.sleeping<<" | skipped "<<w.skipped_integrations
                   <<" | groups "<<w.sleeping_groups<<"/"<<w.group_sleeping<<" | group wakes "<<w.group_wakes
                   <<"\nPairs "<<w.broad_pairs<<" | SAT "<<w.box_tests<<" | contacts "<<w.contacts
                   <<" | passes "<<w.solver_passes<<" | CCD "<<w.ccd_contacts<<"/"<<w.sweep_tests
                   <<" | swept pairs "<<w.sweep_broad_checks<<" | angular CCD "<<w.angular_ccd<<"/"<<w.angular_probes<<" | exhausted "<<w.angular_exhausted
                   <<"\nShape AABB "<<w.shape_aabb_checks<<" | swept "<<w.swept_shape_checks<<" | static cache "<<w.static_cache_hits<<"/"<<w.static_cache_misses
                   <<" | BVH refit/build "<<w.index_refits<<"/"<<w.index_rebuilds<<" | swept builds "<<w.swept_index_builds
                   <<"\nPhysics ms (last tick): "<<w.total_ms<<" | integrate "<<w.integrate_ms<<" | CCD "<<w.ccd_ms<<" | contacts "<<w.contacts_ms<<" | solve "<<w.solve_ms;
            }
        }
        if(!a->session.editing()&&!a->session.lan()){
            const auto& vehicle=a->session.vehicle();
            if(!a->session.convoy()){
                const auto selected=a->session.selected_group();
                for(const auto& w:vehicle.weapon_states())if(w.available&&w.group==selected){
                    if(group<0){group=selected;loaded=0;reserve=0;}
                    loaded+=w.loaded;reserve+=w.reserve;
                }
            }
            if(!vehicle.weapon_states().empty())gameplay<<"\nSelected pulse group: "<<a->session.selected_group();
            if(!vehicle.pulse_orbs().empty())gameplay<<"\nEnergy packets in flight: "<<vehicle.pulse_orbs().size();
            for(const auto& w:vehicle.weapon_states())if(w.available)
                gameplay<<"\nPulse #"<<w.part<<" G"<<w.group<<" | "<<w.loaded<<"/"<<w.reserve<<" | reload "<<w.reload<<" | cooldown "<<w.cooldown;
            if(auto id=vehicle.first_winch())if(auto w=vehicle.winch_state(*id)){
                gameplay<<"\nWinch #"<<w->part<<" | ";
                if(w->attached)gameplay<<"cargo "<<w->cargo<<" | "<<w->length<<"/"<<w->target<<" m | "<<w->force<<" N | power "<<w->power*100<<"%";
                else gameplay<<"released";
            }
        }
        if(!a->session.editing()&&!a->session.lan()){
            const auto& vehicle=a->session.vehicle();
            for(auto id:vehicle.gripper_ids())if(auto g=vehicle.grip_state(id)){
                gameplay<<"\nGrip #"<<id<<" | "<<(g->attached?"cargo "+std::to_string(g->cargo):g->queued?"pending":"open")<<" | power "<<g->power*100<<"%";
            }
            if(details&&!vehicle.sensor_values().empty()){
                gameplay<<"\nSensors";for(const auto& [id,value]:vehicle.sensor_values())gameplay<<" #"<<id<<"="<<value;
            }
            for(const auto& m:vehicle.mechanism_states()){
                gameplay<<"\n"<<(m.kind==physics::JointKind::hinge?"Servo #":"Piston #")<<m.part<<" | "<<m.position<<" / "<<m.target<<(m.automatic?" | logic":"");
                if(details)diagnostic<<"\nActuator #"<<m.part<<" | load "<<m.load*100<<"% | work "<<m.work<<" J | braking "<<m.braking<<" J | energy "<<m.energy;
            }
        }
        if(!a->session.editing()&&a->session.lan()){
            const auto& lan=*a->session.lan();
            priority<<"\nLAN "<<(lan.hosting()?"host":"client")<<" | "<<lan.status();
            if(lan.connected()&&!lan.controls_armed())priority<<(lan.stalled()?" | awaiting fresh snapshot":" | release controls");
            diagnostic<<"\nLAN "<<(lan.hosting()?"host":"client")<<" | "<<lan.status()<<" | port "<<lan.port()
               <<" | player "<<lan.player()<<" | snapshot "<<lan.snapshot_tick()<<" | shapes "<<lan.shapes();
            if(lan.hosting())diagnostic<<" | discovery "<<(lan.discoverable()?"on":"off/unavailable");
            else diagnostic<<" | reconnects "<<lan.reconnects()<<" | retry "<<lan.retry_attempts()<<" | visual lead "<<lan.visual_lead_ms()<<" ms | presentation delay "<<lan.presentation_delay_ms()<<" ms | snaps "<<lan.presentation_discontinuities();
            if(lan.connected()&&!lan.controls_armed())diagnostic<<(lan.stalled()?" | awaiting fresh snapshot":" | release controls");
            if(lan.connected()){
                diagnostic<<" | TLS 1.3 "<<(lan.authenticated()?"PSK":"open")<<" | wire TX/RX "<<lan.wire_tx()<<"/"<<lan.wire_rx()<<" B";
                const auto& link=lan.telemetry();
                diagnostic<<"\nRTT ";
                if(link.rtt())diagnostic<<*link.rtt()<<" ms";else diagnostic<<"N/A";
                diagnostic<<" | jitter ";
                if(link.jitter())diagnostic<<*link.jitter()<<" ms";else diagnostic<<"N/A";
                diagnostic<<" | probes "<<link.samples()<<" | timeouts "<<link.timeouts();
                if(auto p95=link.rtt_p95())diagnostic<<" | RTT p95 "<<*p95<<" ms";
                diagnostic<<"\nSnapshot age ";
                if(auto age=link.snapshot_age())diagnostic<<*age<<" ms";else diagnostic<<"N/A";
                diagnostic<<" | arrival variation ";
                if(link.arrival_variation())diagnostic<<*link.arrival_variation()<<" ms";else diagnostic<<"N/A";
                diagnostic<<" | gaps "<<link.gap_events()<<" | 20Hz gap estimate "<<link.skipped_snapshots()<<" | arrival stalls "<<link.stall_events()<<" | control stalls "<<lan.control_stalls();
                if(auto maximum=link.max_arrival_ms())diagnostic<<" | max interval "<<*maximum<<" ms";
                diagnostic<<"\nState keyframes "<<lan.keyframes()<<" | deltas "<<lan.deltas()<<" | RX state "<<lan.state_bytes()<<" B | recovered "<<lan.recoveries();
                if(lan.hosting())diagnostic<<" | encoded "<<lan.host_state_bytes()<<"/"<<lan.host_full_equivalent()<<" B (full equivalent) | delta builds/reuses "<<lan.delta_builds()<<"/"<<lan.delta_reuses()<<" | throttled "<<lan.throttled_peers()<<" | state skips "<<lan.adaptive_skips()<<" | deferrals "<<lan.deferred_frames();
                diagnostic<<"\nTX queued "<<lan.pending_bytes()<<" B | superseded inputs "<<lan.replaced_inputs();
                if(lan.hosting())diagnostic<<" | host peak "<<lan.host_peak_pending()<<" B | superseded snapshots "<<lan.replaced_snapshots()<<" | slow disconnects "<<lan.slow_disconnects()<<"\n"<<lan.host_diagnostics();
            }
            if(lan.roster()){
                const auto& roster=*lan.roster();
                priority<<"\nRoom "<<roster.players.size()<<"/"<<roster.capacity<<" | "<<(roster.cooperative?"cargo co-op":net::competition_name(roster.competition))<<" | players";
                for(auto id:roster.players)priority<<" #"<<id<<(std::binary_search(roster.detached.begin(),roster.detached.end(),id)?" (reconnecting)":"");
                if(roster.competition!=net::Competition::none){
                    objective=4;seconds=std::max(0.0,180.0-double(roster.elapsed)/120);timer=2;
                    if(net::is_race(roster.competition))for(const auto& member:roster.members)if(member.id==lan.player()){
                        objective=5;completed=member.checkpoints;total=net::gate_count(roster.competition);break;
                    }
                    priority<<"\nRound "<<roster.round<<" | history "<<lan.history_count()<<" | "<<double(roster.elapsed)/120<<"/180 s | ";
                    switch(roster.phase){
                        case net::MatchPhase::waiting:if(roster.countdown)priority<<"START IN "<<(roster.countdown+119)/120;else priority<<"ready "<<roster.ready.size()<<"/"<<roster.capacity<<" (Game actions > Current room)";break;
                        case net::MatchPhase::running:priority<<"running";break;
                        case net::MatchPhase::first_wins:priority<<"team 1 wins";break;
                        case net::MatchPhase::second_wins:priority<<"team 2 wins";break;
                        case net::MatchPhase::draw:priority<<"draw";break;
                        default:break;
                    }
                    if(roster.phase>=net::MatchPhase::first_wins)priority<<" | rematch votes "<<roster.ready.size();
                    if(net::is_capture(roster.competition)){
                        priority<<"\nControl "<<double(roster.capture.first)/120<<" : "<<double(roster.capture.second)/120<<" / 30 zone-s";
                        for(unsigned zone=0;zone<net::capture_x.size();++zone)priority<<" | "<<net::capture_zone_name(zone)<<": "<<net::capture_occupancy_name(roster.capture.zone(zone));
                    }
                    for(const auto& member:roster.members){
                        if(net::is_race(roster.competition)){priority<<"\nRacer #"<<member.id<<" | checkpoints "<<member.checkpoints<<"/"<<net::gate_count(roster.competition)<<" | finish ticks "<<member.finish_tick;continue;}
                        priority<<"\nTeam "<<member.team<<" | #"<<member.id<<(member.alive?" alive":" eliminated")<<" | hits "<<member.hits<<" | activations "<<member.activations<<" | damage "<<member.damage_events;
                        if(roster.competition==net::Competition::service_duel)priority<<" | credits "<<member.credits<<" | repairs "<<member.repairs;
                    }
                }
            }
            if(lan.cargo()){
                const auto& progress=*lan.cargo();
                objective=6;completed=progress.completed;total=progress.total;seconds=double(progress.elapsed_ticks)/120;timer=1;
                priority<<"\nCo-op cargo "<<progress.completed<<"/"<<progress.total<<" | "<<double(progress.elapsed_ticks)/120<<" s | ";
                switch(progress.result){
                    case maps::Result::running:priority<<"running";break;
                    case maps::Result::success:priority<<"complete";break;
                    case maps::Result::timeout:priority<<"timeout";break;
                    case maps::Result::failed:priority<<"failed";break;
                }
                priority<<" | hold "<<double(progress.hold_ticks)/120<<" s";
            }
            if(auto receipt=lan.receipt())priority<<"\nCommand #"<<receipt->sequence<<" | "<<(receipt->accepted?"accepted":"refused");
            if(lan.modules())for(const auto& m:lan.modules()->entries){
                priority<<"\nModule #"<<m.part;
                if(m.kind==net::ModuleKind::winch)priority<<" winch "<<m.position<<"/"<<m.target<<" m";
                else if(m.kind==net::ModuleKind::gripper)priority<<" grip";
                else priority<<" actuator "<<m.position<<"/"<<m.target;
                if(m.cargo)priority<<" cargo "<<m.cargo;
            }
        }
        if(!a->session.editing()&&a->session.convoy()){
            const auto& c=*a->session.convoy();
            priority<<"\nConvoy | vehicle "<<c.selected()<<"/3 | "<<(c.following()?"follow":"hold")
               <<" | cargo #"<<c.active_cargo()<<" | "<<(c.cargo_owner()?std::to_string(*c.cargo_owner()):"free");
            if(c.route())priority<<" | credits "<<c.credits();
            if(c.supply_route())priority<<" | supply "<<(c.supplied()?"delivered":"pending");
            if(c.recovery())priority<<" | recovery #"<<c.recovery_body();
            if(c.maintenance())priority<<" | maintenance "<<(c.maintenance_pending()?"pending":"repaired")<<" | repair "<<c.maintenance_damage();
            if(c.overhaul_price())priority<<" | overhaul "<<c.overhaul_price()<<" credits";
            if(c.automatic_switches())priority<<" | auto switches "<<c.automatic_switches();
        }
        if(!a->session.editing()&&a->session.match()){
            const auto& m=*a->session.match();const auto& stats=m.stats();
            objective=4;seconds=m.remaining();timer=2;
            if(m.objectives()){completed=m.objective_done();total=m.objective_total();}
            if(m.tanks()){
                integrity=100*m.arena().cab_health(1);
                total=static_cast<int>(m.arena().vehicles().size())-1;
                completed=total-stats.enemy_alive;
                if(m.tanks()->cover_total()){
                    total=static_cast<long long>(m.tanks()->cover_total());
                    completed=m.tanks()->secured;
                    priority<<"\nCover positions "<<completed<<"/"<<total;
                    if(m.tanks()->destination()&&stats.result==play::MatchResult::running){
                        priority<<(m.tanks()->exposed?" | Spotted":" | Out of sight");
                        if(m.tanks()->holding)priority<<" | Holding "<<100*m.tanks()->holding/play::TankTraining::hold_ticks<<"%";
                    }
                }
            }
            priority<<"\n"<<m.mode_name()<<" | "<<m.status()<<" | "<<m.remaining()<<" s";
            if(m.racing()){
                completed=m.racers()[0].checkpoints;total=m.race_gates();
                if(m.countdown())priority<<"\nRace starts in "<<(m.countdown()+119)/120;
                priority<<"\nYour checkpoints "<<m.racers()[0].checkpoints<<"/"<<m.race_gates()
                    <<" | Rival checkpoints "<<m.racers()[1].checkpoints<<"/"<<m.race_gates();
                if(m.circuit())priority<<"\nYour laps "<<m.race_laps(0)<<"/"<<play::circuit_laps<<" | Rival laps "<<m.race_laps(1)<<"/"<<play::circuit_laps;
            }else if(m.free_for_all())priority<<"\nSurvivors "<<stats.friendly_alive+stats.enemy_alive<<"/"<<m.arena().vehicles().size()<<" | Rivals "<<stats.enemy_alive;
            else priority<<"\nTeam "<<stats.friendly_alive<<" vs "<<stats.enemy_alive;
            if(!m.racing())priority<<" | pulses "<<stats.activations<<" | contacts "<<stats.contacts<<" | damage events "<<stats.damage_received;
            if(m.capture_enabled()){
                const auto& capture=m.capture_state();
                priority<<"\nZone score "<<capture.first<<" / "<<net::capture_target<<" vs "<<capture.second<<" / "<<net::capture_target;
                for(unsigned zone=0;zone<net::capture_x.size();++zone)
                    priority<<" | "<<net::capture_zone_name(zone)<<": "<<net::capture_occupancy_name(capture.zone(zone));
            }
            if(m.objectives())priority<<"\nCombined mission "<<m.objective_done()<<"/"<<m.objective_total()<<" | checkpoints "<<m.objectives()->completed()<<"/"<<m.objectives()->total();
            if(m.service_enabled())priority<<"\nService credits "<<stats.credits<<" | restored "<<stats.restored<<" | actions "<<stats.service_actions;
            if(m.resource_enabled())priority<<"\nSupply containers "<<m.supply().remaining(1)<<"/2 | Reserve replenished "<<m.restocked();
        }
        if(const auto hint=a->session.lesson_hint();!hint.empty())priority<<"\n"<<hint;
        if(!a->session.editing()&&a->session.combined()){
            const auto& c=*a->session.combined();
            objective=3;completed=c.completed();total=c.total();seconds=c.elapsed();timer=1;
            priority<<"\nCombined mission "<<c.completed()<<"/"<<c.total()<<" | "<<c.status()<<" | "<<c.elapsed()<<" s";
        }
        if(!a->session.editing()&&a->session.training()){
            const auto& t=*a->session.training();
            if(objective==0){objective=2;completed=t.completed();total=t.targets().size();seconds=t.elapsed();timer=1;}
            priority<<"\nTraining "<<t.status()<<" | targets "<<t.completed()<<"/"<<t.targets().size()<<" | score "<<t.score()
               <<" | hits "<<t.hits()<<"/"<<t.attempts()<<" | "<<t.elapsed()<<" s";
        }
        if(!a->session.editing()&&a->session.mission()&&a->session.mission()->total()>0){
            const auto& m=*a->session.mission();
            integrity=std::clamp(m.integrity()*100.0,0.0,100.0);
            if(objective==0){objective=1;completed=m.completed();total=m.total();seconds=m.elapsed();timer=1;}
            priority<<"\nMission "<<m.completed()<<"/"<<m.total()<<" | "<<m.elapsed()<<" s | ";
            switch(m.result()){
                case maps::Result::running:priority<<"running";break;
                case maps::Result::success:priority<<"complete";break;
                case maps::Result::timeout:priority<<"timeout";break;
                case maps::Result::failed:priority<<"failed";break;
            }
            priority<<" | block integrity "<<m.integrity()*100<<"%";
            if(m.result()==maps::Result::success)priority<<" | medal "<<m.medal_name();
            if(m.rules().min_block_integrity>0)priority<<" | minimum "<<m.rules().min_block_integrity*100<<"%";
            if(!a->session.convoy()||!a->session.convoy()->maintenance_pending())if(const auto* g=m.active_goal()){
                priority<<"\nGoal: "<<(g->body?"cargo "+std::to_string(g->body):"vehicle")<<" | ";
                switch(g->condition){
                    case maps::CargoCondition::any:priority<<"reach zone";break;
                    case maps::CargoCondition::attached:priority<<"attach/carry";break;
                    case maps::CargoCondition::released:priority<<"release in zone";break;
                }
                priority<<" | hold "<<m.hold()<<"/"<<g->dwell<<" s";
                if(auto status=m.goal_status(a->session.vehicle()))priority<<"\nGoal distance "<<status->distance<<" / "<<g->radius<<" m | speed "<<status->speed<<" / "<<g->max_speed<<" m/s | "<<(status->inside?"inside":"outside")<<" | "<<(status->condition?"condition OK":"condition pending");
            }
        }
        // Keep all original gameplay/technical fields accessible and in
        // extended journal reports. The Android UI no longer displays diagnostics
        // by default or infers actions from translated telemetry.
        const std::string fps_text=out.str(),objectives=priority.str(),equipment=gameplay.str(),technical=diagnostic.str();
        if(details)log(*a,fps_text+technical+objectives+equipment);
        std::ostringstream metrics;metrics<<std::fixed<<std::setprecision(2)<<speed<<'\t'<<heat<<'\t'<<overheated
            <<'\t'<<objective<<'\t'<<completed<<'\t'<<total<<'\t'<<timer<<'\t'<<seconds
            <<'\t'<<integrity<<'\t'<<group<<'\t'<<loaded<<'\t'<<reserve;
        std::ostringstream actual;actual<<stats->render_width<<'\t'<<stats->render_height<<'\t'<<quality_scale<<'\t'<<samples<<'\t'<<stats->samples
            <<'\t'<<stats->scale_fallback<<'\t'<<stats->msaa_fallback<<'\t'<<stats->post_fallback<<'\t'<<stats->fxaa<<'\t'<<stats->texture
            <<'\t'<<stats->brightness<<'\t'<<std::fixed<<std::setprecision(1)<<a->display_hz<<'\t'<<a->swap_ok;
        return str(env,std::string("HUD3\n")+fps_text+"\n"+std::to_string(a->session.game_ui_flags())+
            "\n"+metrics.str()+"\n"+actual.str()+"\nHUD_PRIMARY"+objectives+"\nHUD_GAME"+equipment+"\nHUD_DIAG"+technical);
    }catch(...){return str(env,"ERROR: frame exception");}
}

