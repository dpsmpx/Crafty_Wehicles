// Read-only catalog viewer, GL owner only. Independent renderer and
// camera ensure the active terrain, editor draft and session stay intact.
extern "C" JNIEXPORT jboolean JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_galleryFrame(JNIEnv*,jclass,jlong handle,jint index,jint width,jint height,jboolean detailed,jboolean texture,jint orientation,jint health,jint state,jfloat yaw,jfloat pitch,jfloat zoom,jboolean reset){
    auto* a=get(handle);
    if(!a||index<0||width<=0||height<=0||orientation<0||health<0||health>100||state<-1||state>100)return JNI_FALSE;
    try{
        if(a->session.lan()||!a->session.shared_status().empty())return JNI_FALSE;
        if(!a->gallery_renderer.initialize())return JNI_FALSE;
        const bool changed=a->gallery_index!=index;
        if(changed||a->gallery_detailed!=bool(detailed)||a->gallery_orientation!=orientation||
           a->gallery_health!=health||a->gallery_state!=state){
            auto models=render::gallery_models(static_cast<std::size_t>(index),static_cast<unsigned>(orientation),
                health/100.0,state<0?-1.0:state/100.0,detailed);
            if(!models)return JNI_FALSE;
            a->gallery_batches=std::move(*models);
            a->gallery_index=index;a->gallery_detailed=detailed;a->gallery_orientation=orientation;
            a->gallery_health=health;a->gallery_state=state;
        }
        const double aspect=double(width)/height;
        if(changed||reset){
            a->gallery_camera={};
            a->gallery_camera.distance=std::clamp(1.7*render::gallery_extent(static_cast<std::size_t>(index))/std::min(1.0,aspect),2.0,80.0);
        }
        a->gallery_camera.orbit(yaw,pitch);a->gallery_camera.zoom(zoom);
        const auto vp=a->gallery_camera.matrix(aspect);
        return vp&&a->gallery_renderer.render(a->gallery_batches,*vp,width,height,100,true,false,false,texture)?JNI_TRUE:JNI_FALSE;
    }catch(...){return JNI_FALSE;}
}
// Matched square capture on the GL owner thread. Reuse the gallery's
// renderer, but not its camera or cached batches; no simulation advances.
// The caller redraws the regular viewport before presentation.
extern "C" JNIEXPORT jintArray JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_galleryCapture(JNIEnv* env,jclass,jlong handle,jint index,jint side,jboolean texture,jint orientation,jint health,jint state){
    auto* a=get(handle);
    if(!a||index<0||side<=0||side>render::gallery_capture_limit||orientation<0||
       health<0||health>100||state<-1||state>100)return nullptr;
    try{
        if(a->session.lan()||!a->session.shared_status().empty()||!a->gallery_renderer.initialize())return nullptr;
        const auto extent=render::gallery_extent(static_cast<std::size_t>(index));
        if(extent<=0)return nullptr;
        auto camera=render::OrbitCamera{};
        camera.distance=std::clamp(1.7*extent,2.0,80.0);
        const auto vp=camera.matrix(1.0);if(!vp)return nullptr;
        const auto count=std::size_t(side)*side;
        std::vector<std::uint8_t> rgba(count*4);
        std::vector<std::uint32_t> argb;
        std::vector<jint> pixels(count*2);
        for(unsigned mode=0;mode<2;++mode){
            auto models=render::gallery_models(static_cast<std::size_t>(index),static_cast<unsigned>(orientation),
                health/100.0,state<0?-1.0:state/100.0,mode==1);
            if(!models)return nullptr;
            auto stats=a->gallery_renderer.render(*models,*vp,side,side,100,true,false,false,texture);
            if(!stats||stats->texture!=bool(texture)||stats->render_width!=side||stats->render_height!=side)return nullptr;
            glReadPixels(0,0,side,side,GL_RGBA,GL_UNSIGNED_BYTE,rgba.data());
            if(glGetError()!=GL_NO_ERROR||!render::gallery_argb(rgba,side,argb))return nullptr;
            for(std::size_t k=0;k<count;++k)pixels[mode*count+k]=static_cast<jint>(argb[k]);
        }
        auto result=env->NewIntArray(static_cast<jsize>(pixels.size()));
        if(result)env->SetIntArrayRegion(result,0,static_cast<jsize>(pixels.size()),pixels.data());
        return result;
    }catch(...){return nullptr;}
}
extern "C" JNIEXPORT void JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_galleryClose(JNIEnv*,jclass,jlong handle,jboolean current_context){
    if(auto* a=get(handle)){
        if(current_context)a->gallery_renderer.release();else a->gallery_renderer.abandon();
        a->gallery_batches={};a->gallery_index=-1;
        a->reset_clock();
    }
}
