extern "C" JNIEXPORT jbyteArray JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_exportBlueprint(JNIEnv* env,jclass,jlong handle){
    auto* a=get(handle);if(!a)return nullptr;
    try{
        auto bytes=a->session.save();if(!bytes||bytes->size()>cv::json::max_bytes)return nullptr;
        auto out=env->NewByteArray(static_cast<jsize>(bytes->size()));
        if(out)env->SetByteArrayRegion(out,0,static_cast<jsize>(bytes->size()),reinterpret_cast<const jbyte*>(bytes->data()));
        return out;
    }catch(...){return nullptr;}
}
extern "C" JNIEXPORT jbyteArray JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_exportRecoveryDraft(JNIEnv* env,jclass,jlong handle,jboolean maps){
    auto* a=get(handle);if(!a)return nullptr;
    try{
        auto bytes=a->session.recovery_snapshot(maps==JNI_TRUE);
        if(!bytes||bytes->empty()||bytes->size()>cv::json::max_bytes)return nullptr;
        auto out=env->NewByteArray(static_cast<jsize>(bytes->size()));
        if(out)env->SetByteArrayRegion(out,0,static_cast<jsize>(bytes->size()),reinterpret_cast<const jbyte*>(bytes->data()));
        return out;
    }catch(...){return nullptr;}
}
extern "C" JNIEXPORT jboolean JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_validateLibraryPayload(JNIEnv* env,jclass,jboolean maps,jbyteArray bytes){
    if(!bytes)return JNI_FALSE;
    try{
        const auto size=env->GetArrayLength(bytes);
        if(size<=0||static_cast<std::size_t>(size)>cv::json::max_bytes)return JNI_FALSE;
        std::string data(static_cast<std::size_t>(size),'\0');
        env->GetByteArrayRegion(bytes,0,size,reinterpret_cast<jbyte*>(data.data()));
        if(env->ExceptionCheck())return JNI_FALSE;
        if(maps){cv::maps::Editor scratch;return scratch.import(data)?JNI_TRUE:JNI_FALSE;}
        cv::editor::Editor scratch;return scratch.load(data)?JNI_TRUE:JNI_FALSE;
    }catch(...){return JNI_FALSE;}
}
extern "C" JNIEXPORT jboolean JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_importBlueprint(JNIEnv* env,jclass,jlong handle,jbyteArray bytes){
    auto* a=get(handle);if(!a||!bytes)return JNI_FALSE;
    try{
        auto size=env->GetArrayLength(bytes);
        if(size<=0||static_cast<std::size_t>(size)>cv::json::max_bytes)return JNI_FALSE;
        std::string data(static_cast<std::size_t>(size),'\0');
        env->GetByteArrayRegion(bytes,0,size,reinterpret_cast<jbyte*>(data.data()));
        if(env->ExceptionCheck())return JNI_FALSE;
        return a->session.load(data)?JNI_TRUE:JNI_FALSE;
    }catch(...){return JNI_FALSE;}
}

extern "C" JNIEXPORT jbyteArray JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_exportSharedRoom(JNIEnv* env,jclass,jlong handle){
    auto* a=get(handle);if(!a)return nullptr;
    try{
        auto bytes=a->session.shared_checkpoint();if(!bytes||bytes->size()>cv::net::room_checkpoint_limit)return nullptr;
        auto out=env->NewByteArray(static_cast<jsize>(bytes->size()));
        if(out)env->SetByteArrayRegion(out,0,static_cast<jsize>(bytes->size()),reinterpret_cast<const jbyte*>(bytes->data()));
        return out;
    }catch(...){return nullptr;}
}
extern "C" JNIEXPORT jlong JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_sharedRoomRevision(JNIEnv*,jclass,jlong handle){
    auto* a=get(handle);
    return a?static_cast<jlong>(a->session.shared_checkpoint_revision()):0;
}
extern "C" JNIEXPORT jboolean JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_restoreSharedRoom(JNIEnv* env,jclass,jlong handle,jbyteArray bytes,jint port,jstring invitation){
    auto* a=get(handle);if(!a||!bytes||!invitation||port<1024||port>65535||env->GetStringUTFLength(invitation)>64)return JNI_FALSE;
    const char* code=env->GetStringUTFChars(invitation,nullptr);if(!code)return JNI_FALSE;
    bool ok=false;
    try{
        auto size=env->GetArrayLength(bytes);
        if(size>0&&static_cast<std::size_t>(size)<=cv::net::room_checkpoint_limit){
            std::string data(static_cast<std::size_t>(size),'\0');
            env->GetByteArrayRegion(bytes,0,size,reinterpret_cast<jbyte*>(data.data()));
            if(!env->ExceptionCheck())ok=a->session.restore_shared(data,static_cast<std::uint16_t>(port),code);
        }
    }catch(...){}
    env->ReleaseStringUTFChars(invitation,code);return ok?JNI_TRUE:JNI_FALSE;
}

