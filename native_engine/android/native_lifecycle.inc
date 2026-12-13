extern "C" JNIEXPORT jlong JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_create(JNIEnv*,jclass,jboolean pre){
    try{
        auto s=cv::editor::Workbench::create();
        if(!s)return 0;
        return static_cast<jlong>(reinterpret_cast<std::uintptr_t>(new App(std::move(*s),pre==JNI_TRUE)));
    }catch(...){return 0;}
}
extern "C" JNIEXPORT void JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_destroy(JNIEnv*,jclass,jlong handle){
    // UI calls only after GLSurfaceView's render thread has been paused.
    delete get(handle);
}
extern "C" JNIEXPORT jstring JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_surface(JNIEnv* env,jclass,jlong handle){
    auto* a=get(handle);if(!a)return str(env,"ERROR: no session");
    try{
        // GLSurfaceView supplies a newly created current context. Old GL
        // handles no longer belong to it; never delete them in the new context.
        a->renderer.abandon();a->gallery_renderer.abandon();a->gallery_index=-1;a->gpu.abandon();a->reset_clock();a->cap=-1;a->swap=-1;a->last_scale=-1;a->last_render_width=a->last_render_height=0;
        if(!a->renderer.initialize()||!a->renderer.set_terrain(a->playback?a->playback->ground():a->session.ground(),120))
            return str(env,"ERROR: "+a->renderer.error());
        a->uploaded_terrain=a->playback?UINT64_MAX:a->session.terrain_revision();
        a->gpu.initialize();
        const auto display=eglGetCurrentDisplay();
        a->swap_ok=display!=EGL_NO_DISPLAY&&eglSwapInterval(display,a->policy.vsync?1:0)==EGL_TRUE;
        const auto* gpu=glGetString(GL_RENDERER);
        std::string msg="OK GLES3 GPU="+std::string(gpu?reinterpret_cast<const char*>(gpu):"N/A")+" fps_limit="+std::to_string(a->policy.fps_limit)+" swap_request="+(a->swap_ok?"accepted":"unavailable");
        msg+=" gpu_timer="+std::string(a->gpu.supported()?"supported":"N/A");
        log(*a,msg);return str(env,msg);
    }catch(...){return str(env,"ERROR: surface setup");}
}
