// Background file validation: no live App, GL state, or career data.
extern "C" JNIEXPORT jstring JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_inspectReplayArchive(JNIEnv* env,jclass,jbyteArray bytes){
    if(!bytes)return nullptr;
    try{
        const auto size=env->GetArrayLength(bytes);
        if(size<12||static_cast<std::size_t>(size)>replay::archive_limit)return nullptr;
        replay::Bytes data(static_cast<std::size_t>(size));
        env->GetByteArrayRegion(bytes,0,size,reinterpret_cast<jbyte*>(data.data()));
        if(env->ExceptionCheck())return nullptr;
        auto archive=replay::Archive::decode(data);
        if(!archive)return nullptr;
        const auto& timeline=archive->timeline;
        return str(env,"REPLAY1\tREADY\t1\t"+std::to_string(timeline.count())+"\t"+
            std::to_string(timeline.duration())+"\t"+std::to_string(size)+"\t"+std::to_string(timeline.missed())+"\t0");
    }catch(...){return nullptr;}
}
extern "C" JNIEXPORT jboolean JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_loadReplay(JNIEnv* env,jclass,jlong handle,jbyteArray bytes,jint count,jlong duration,jlong missed){
    auto* a=get(handle);
    if(!a||!bytes||!a->session.replay_allowed()||a->recording.active()||a->playback||count<1||duration<0||missed<0)return JNI_FALSE;
    try{
        const auto size=env->GetArrayLength(bytes);
        if(size<12||static_cast<std::size_t>(size)>replay::archive_limit)return JNI_FALSE;
        replay::Bytes data(static_cast<std::size_t>(size));
        env->GetByteArrayRegion(bytes,0,size,reinterpret_cast<jbyte*>(data.data()));
        if(env->ExceptionCheck())return JNI_FALSE;
        auto archive=replay::Archive::decode(data);
        if(!archive||archive->timeline.count()!=static_cast<std::size_t>(count)||archive->timeline.duration()!=static_cast<std::uint64_t>(duration)||archive->timeline.missed()!=static_cast<std::uint64_t>(missed))return JNI_FALSE;
        // CRP1 has an explicitly neutral terrain; CRP2 owns recorded terrain.
        // On exit the renderer reloads the untouched garage terrain.
        a->uploaded_terrain=UINT64_MAX;
        if(!a->renderer.set_terrain(archive->ground,120))return JNI_FALSE;
        a->playback.emplace(std::move(*archive));a->replay_frame_last={};
        return JNI_TRUE;
    }catch(...){a->playback.reset();return JNI_FALSE;}
}
// Shared override used by preview and offline export. Java owns the path;
// native validates every pose before using it for a projection matrix.
namespace {
bool replay_camera_override(JNIEnv* env,jdoubleArray values,render::OrbitCamera& camera){
    if(!values)return true;
    if(env->GetArrayLength(values)!=7)return false;
    jdouble pose[7]{};env->GetDoubleArrayRegion(values,0,7,pose);
    if(env->ExceptionCheck())return false;
    camera.target={pose[0],pose[1],pose[2]};camera.yaw=pose[3];camera.pitch=pose[4];camera.distance=pose[5];camera.fov=pose[6];
    return replay::valid_camera(camera);
}
}
// Isolated encoder context owned by the Java export worker, no live App.
namespace {
struct ReplayVideo {
    replay::Playback playback;
    render::GlesRenderer renderer;
    explicit ReplayVideo(replay::Archive archive):playback(std::move(archive)){}
};
}
extern "C" JNIEXPORT jlong JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_ReplayVideoExporter_open(JNIEnv* env,jclass,jbyteArray bytes){
    if(!bytes)return 0;
    try{
        const auto size=env->GetArrayLength(bytes);
        if(size<12||static_cast<std::size_t>(size)>replay::archive_limit)return 0;
        replay::Bytes data(static_cast<std::size_t>(size));
        env->GetByteArrayRegion(bytes,0,size,reinterpret_cast<jbyte*>(data.data()));
        if(env->ExceptionCheck())return 0;
        auto archive=replay::Archive::decode(data);if(!archive)return 0;
        auto video=std::make_unique<ReplayVideo>(std::move(*archive));
        try{
            if(!video->renderer.initialize()||!video->renderer.set_terrain(video->playback.ground(),120)){video->renderer.release();return 0;}
        }catch(...){video->renderer.release();return 0;}
        return static_cast<jlong>(reinterpret_cast<std::uintptr_t>(video.release()));
    }catch(...){return 0;}
}
extern "C" JNIEXPORT jboolean JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_ReplayVideoExporter_render(JNIEnv* env,jclass,jlong owner,jint width,jint height,jlong time,jboolean coil,jboolean material,jboolean texture,jboolean models,jboolean fxaa,jint brightness,jint msaa,jdoubleArray camera_override){
    auto* video=reinterpret_cast<ReplayVideo*>(static_cast<std::uintptr_t>(owner));
    if(!video||time<0||static_cast<std::uint64_t>(time)>video->playback.duration()||
        brightness<80||brightness>120||(msaa!=0&&msaa!=2&&msaa!=4)||
        !((width==640&&height==360)||(width==1280&&height==720)||(width==1920&&height==1080)))return JNI_FALSE;
    try{
        auto& player=video->playback;
        if(!player.select(static_cast<std::uint64_t>(time),true,coil==JNI_TRUE?render::SpringStyle::coil:render::SpringStyle::simple,0,0,1,0,0,models==JNI_TRUE))return JNI_FALSE;
        auto camera=player.camera();
        if(!replay_camera_override(env,camera_override,camera))return JNI_FALSE;
        auto matrix=camera.matrix(double(width)/height);if(!matrix)return JNI_FALSE;
        auto result=video->renderer.render(player.batches(),*matrix,width,height,100,true,material==JNI_TRUE,fxaa==JNI_TRUE,texture==JNI_TRUE,brightness,msaa);
        // Exports are explicit quality requests; never silently degrade them.
        return result&&!result->post_fallback&&!result->msaa_fallback&&!result->scale_fallback&&
            result->texture==bool(texture)&&result->fxaa==bool(fxaa)&&result->brightness==brightness&&result->samples==msaa&&
            result->render_width==width&&result->render_height==height?JNI_TRUE:JNI_FALSE;
    }catch(...){return JNI_FALSE;}
}
extern "C" JNIEXPORT jlongArray JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_ReplayVideoExporter_audioTrack(JNIEnv* env,jclass,jlong owner,jlong start,jlong end){
    auto* video=reinterpret_cast<ReplayVideo*>(static_cast<std::uintptr_t>(owner));
    if(!video||start<0||end<=start||static_cast<std::uint64_t>(end)>video->playback.duration()||end-start>120000000)return nullptr;
    try{
        const auto track=video->playback.audio_track(static_cast<std::uint64_t>(start),static_cast<std::uint64_t>(end));
        std::vector<jlong> values;values.reserve(track.size());
        for(auto value:track)values.push_back(static_cast<jlong>(value));
        auto out=env->NewLongArray(static_cast<jsize>(values.size()));
        if(out&&!values.empty())env->SetLongArrayRegion(out,0,static_cast<jsize>(values.size()),values.data());
        return out;
    }catch(...){return nullptr;}
}
extern "C" JNIEXPORT void JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_ReplayVideoExporter_close(JNIEnv*,jclass,jlong owner){
    auto* video=reinterpret_cast<ReplayVideo*>(static_cast<std::uintptr_t>(owner));
    if(video){video->renderer.release();delete video;}
}
extern "C" JNIEXPORT jlong JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_replayAudio(JNIEnv*,jclass,jlong handle,jlong from,jlong time){
    auto* a=get(handle);
    if(!a||!a->playback||from<-1||time<0)return 0;
    return static_cast<jlong>(a->playback->audio_between(static_cast<std::int64_t>(from),static_cast<std::uint64_t>(time)));
}
extern "C" JNIEXPORT jlong JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_stepReplay(JNIEnv*,jclass,jlong handle,jlong time,jint direction){
    auto* a=get(handle);if(!a||!a->playback||time<0)return -1;
    return static_cast<jlong>(a->playback->step(static_cast<std::uint64_t>(time),direction));
}
extern "C" JNIEXPORT void JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_closeReplay(JNIEnv*,jclass,jlong handle){
    if(auto* a=get(handle);a&&a->playback){
        a->playback.reset();a->uploaded_terrain=UINT64_MAX;
        a->replay_frame_last={};a->reset_clock();
    }
}
extern "C" JNIEXPORT jdoubleArray JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_replayCameraPose(JNIEnv* env,jclass,jlong handle){
    auto* a=get(handle);if(!a||!a->playback)return nullptr;
    const auto& camera=a->playback->camera();
    const jdouble pose[]={camera.target.x,camera.target.y,camera.target.z,camera.yaw,camera.pitch,camera.distance,camera.fov};
    auto result=env->NewDoubleArray(7);
    if(result)env->SetDoubleArrayRegion(result,0,7,pose);
    return result;
}
static jlongArray replay_context_values(JNIEnv* env,const replay::Sample* sample,bool empty_if_missing){
    if(!sample||(!sample->roster&&!sample->cargo&&!sample->local&&!sample->ai))return empty_if_missing?env->NewLongArray(0):nullptr;
    try{
        const auto* r=sample->roster?&*sample->roster:nullptr;const auto* c=sample->cargo?&*sample->cargo:nullptr;
        std::vector<jlong> values{r?static_cast<jlong>(r->competition):-1,r?static_cast<jlong>(r->phase):0,r?r->round:0,r?static_cast<jlong>(r->elapsed):0,r?r->capture.first:0,r?r->capture.second:0,r?r->capture.occupancy:0,r?r->countdown:0,c?c->completed:0,c?c->total:0,c?static_cast<jlong>(c->result):-1,r?static_cast<jlong>(r->members.size()):0,sample->viewer.value_or(0)};
        if(r)for(const auto& m:r->members){values.push_back(m.id);values.push_back(m.team);values.push_back(m.alive?1:0);values.push_back(m.checkpoints);values.push_back(m.finish_tick);}
        if(sample->local){const auto& o=*sample->local;values={-2,static_cast<jlong>(o.kind),static_cast<jlong>(o.result),o.completed,o.total,static_cast<jlong>(o.elapsed_ticks),static_cast<jlong>(o.score),static_cast<jlong>(o.medal)};}
        if(sample->convoy){const auto& d=*sample->convoy;
            for(const auto v:{d.flags,d.selected,d.credits,d.services,d.switches,d.service,d.staging,d.relay_vehicle,d.cargo_owner,d.states})values.push_back(v);
            for(const auto& point:d.waypoints){values.push_back(point?1:0);values.push_back(point?static_cast<jlong>(std::llround(point->x)):0);values.push_back(point?static_cast<jlong>(std::llround(point->z)):0);}
        }
        if(sample->details.condition){
            const auto& condition=*sample->details.condition;
            for(double integrity:condition.integrity)values.push_back(static_cast<jlong>(std::llround(integrity*100)));
            values.push_back(static_cast<jlong>(std::ceil(std::max(0.0,condition.maintenance_damage-1e-8))));
            values.push_back(condition.overhaul_price);
        }
        if(sample->ai){const auto& m=*sample->ai;values={-3,m.mode,m.result,m.ticks,m.friendly,m.enemy,m.progress,m.opponent_progress,m.gates,m.finish,m.opponent_finish,m.countdown,m.first_score,m.second_score,m.occupancy,m.done,m.total,m.credits,m.services,m.layout};}
        auto out=env->NewLongArray(static_cast<jsize>(values.size()));if(out)env->SetLongArrayRegion(out,0,static_cast<jsize>(values.size()),values.data());return out;
    }catch(...){return nullptr;}
}
extern "C" JNIEXPORT jlongArray JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_replayContext(JNIEnv* env,jclass,jlong handle){
    auto* a=get(handle);if(!a||!a->playback)return nullptr;
    return replay_context_values(env,a->playback->context(),false);
}
extern "C" JNIEXPORT jlongArray JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_ReplayVideoExporter_context(JNIEnv* env,jclass,jlong owner){
    const auto* video=reinterpret_cast<ReplayVideo*>(static_cast<std::uintptr_t>(owner));
    if(!video)return nullptr;
    return replay_context_values(env,video->playback.context(),true);
}
extern "C" JNIEXPORT jboolean JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_frameReplay(JNIEnv* env,jclass,jlong handle,jint width,jint height,jlong time,jboolean original,jfloat yaw,jfloat pitch,jfloat zoom,jfloat dx,jfloat dz,jboolean coil,jint cap,jint scale,jboolean linear,jboolean material,jboolean fxaa,jboolean texture,jint brightness,jint samples,jboolean models,jint vegetation_quality,jdoubleArray camera_override){
    auto* a=get(handle);if(!a||!a->playback||width<=0||height<=0||time<0)return JNI_FALSE;
    try{
        if(cap>0&&diagnostics::valid_fps_cap(cap)&&a->replay_frame_last!=Clock::time_point{})
            std::this_thread::sleep_until(a->replay_frame_last+std::chrono::nanoseconds(1000000000/cap));
        a->replay_frame_last=Clock::now();
        auto& player=*a->playback;
        if(!player.select(static_cast<std::uint64_t>(time),original==JNI_TRUE,coil==JNI_TRUE?render::SpringStyle::coil:render::SpringStyle::simple,yaw,pitch,zoom,dx,dz,models==JNI_TRUE))return JNI_FALSE;
        auto camera=player.camera();
        if(!replay_camera_override(env,camera_override,camera))return JNI_FALSE;
        auto matrix=camera.matrix(double(width)/height);
        if(!matrix)return JNI_FALSE;
        a->renderer.set_vegetation_quality(static_cast<unsigned>(vegetation_quality));
        return a->renderer.render(player.batches(),*matrix,width,height,std::clamp(static_cast<int>(scale),50,100),
            linear==JNI_TRUE,material==JNI_TRUE,fxaa==JNI_TRUE,texture==JNI_TRUE,std::clamp(static_cast<int>(brightness),80,120),samples==2||samples==4?samples:0)?JNI_TRUE:JNI_FALSE;
    }catch(...){return JNI_FALSE;}
}
extern "C" JNIEXPORT jbyteArray JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_checkpointReplay(JNIEnv* env,jclass,jlong handle,jlong serial,jint first){
    auto* a=get(handle);if(!a||serial<=0||first<0)return nullptr;
    try{
        auto bytes=a->recording.checkpoint(static_cast<std::uint64_t>(serial),static_cast<std::size_t>(first));
        if(!bytes)return nullptr;
        auto out=env->NewByteArray(static_cast<jsize>(bytes->size()));
        if(out)env->SetByteArrayRegion(out,0,static_cast<jsize>(bytes->size()),reinterpret_cast<const jbyte*>(bytes->data()));
        return out;
    }catch(...){return nullptr;}
}
extern "C" JNIEXPORT jbyteArray JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_exportReplay(JNIEnv* env,jclass,jlong handle,jlong serial){
    auto* a=get(handle);if(!a||serial<=0)return nullptr;
    try{
        auto bytes=a->recording.archive(static_cast<std::uint64_t>(serial));if(!bytes)return nullptr;
        auto out=env->NewByteArray(static_cast<jsize>(bytes->size()));
        if(out)env->SetByteArrayRegion(out,0,static_cast<jsize>(bytes->size()),reinterpret_cast<const jbyte*>(bytes->data()));
        return out;
    }catch(...){return nullptr;}
}
