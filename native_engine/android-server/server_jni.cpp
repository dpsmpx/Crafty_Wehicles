#include "dedicated_room.h"
#include <jni.h>
#include <random>
namespace {
using cv::net::DedicatedRoom;
DedicatedRoom* room(jlong handle){return reinterpret_cast<DedicatedRoom*>(static_cast<std::uintptr_t>(handle));}
std::string string(JNIEnv* env,jstring value){
    if(!value)return {};
    const char* bytes=env->GetStringUTFChars(value,nullptr);if(!bytes)return {};
    std::string out(bytes);env->ReleaseStringUTFChars(value,bytes);return out;
}
std::optional<std::string> map_data(JNIEnv* env,jbyteArray map){
    if(!map)return std::string{};
    const auto size=env->GetArrayLength(map);
    if(size<=0||static_cast<std::size_t>(size)>cv::json::max_bytes)return std::nullopt;
    std::string bytes(static_cast<std::size_t>(size),'\0');
    env->GetByteArrayRegion(map,0,size,reinterpret_cast<jbyte*>(bytes.data()));
    if(env->ExceptionCheck())return std::nullopt;
    return bytes;
}
}
extern "C" JNIEXPORT jlong JNICALL Java_com_dpsmpx_craftyvehicles_server_ServerService_nativeStart(
    JNIEnv* env,jclass,jint port,jint capacity,jint grace,jint mode,jboolean lan,jboolean discover,jstring journal,jbyteArray map,jstring code){
    try{
        if(port<1024||port>65535||capacity<1||capacity>8||grace<0||grace>30||mode<0||mode>10||!journal)return 0;
        cv::net::DedicatedConfig config;
        config.port=static_cast<std::uint16_t>(port);config.capacity=static_cast<unsigned>(capacity);
        config.grace_seconds=static_cast<unsigned>(grace);config.lan=lan!=0;config.discover=discover!=0;
        config.cooperative=mode==1;config.code=string(env,code);
        if(env->ExceptionCheck()||!cv::net::valid_room_code(config.code))return 0;
        if(mode>=8){
            config.highland=true;
            config.competition=mode==8?cv::net::Competition::duel:mode==9?cv::net::Competition::teams:cv::net::Competition::highland_capture;
        }else if(mode>=2)config.competition=static_cast<cv::net::Competition>(mode-1);
        auto path=string(env,journal);if(path.empty()||env->ExceptionCheck())return 0;
        std::random_device random;const auto epoch=(std::uint64_t(random())<<32)^std::uint64_t(random());
        auto bytes=map_data(env,map);if(!bytes||env->ExceptionCheck())return 0;
        if(map&&bytes->empty())return 0;
        auto instance=DedicatedRoom::create(config,epoch?epoch:1,path,*bytes);
        return static_cast<jlong>(reinterpret_cast<std::uintptr_t>(instance.release()));
    }catch(...){return 0;}
}
extern "C" JNIEXPORT jboolean JNICALL Java_com_dpsmpx_craftyvehicles_server_ServerService_nativeAdvance(
    JNIEnv*,jclass,jlong handle,jlong elapsed){
    try{return room(handle)&&room(handle)->advance(std::chrono::nanoseconds(elapsed))?JNI_TRUE:JNI_FALSE;}catch(...){return JNI_FALSE;}
}
extern "C" JNIEXPORT jstring JNICALL Java_com_dpsmpx_craftyvehicles_server_ServerService_nativeStatus(JNIEnv* env,jclass,jlong handle){
    try{if(room(handle)){const auto text=room(handle)->status();return env->NewStringUTF(text.c_str());}}catch(...){}
    return env->NewStringUTF("Server status unavailable");
}
extern "C" JNIEXPORT jstring JNICALL Java_com_dpsmpx_craftyvehicles_server_ServerService_nativeDashboard(JNIEnv* env,jclass,jlong handle){
    try{if(auto* instance=room(handle)){auto text=instance->dashboard();return env->NewStringUTF(text.c_str());}}catch(...){}
    return nullptr;
}
extern "C" JNIEXPORT jstring JNICALL Java_com_dpsmpx_craftyvehicles_server_ServerService_nativeHistory(JNIEnv* env,jclass,jlong handle){
    try{if(room(handle)){const auto text=room(handle)->history_text();return env->NewStringUTF(text.c_str());}}catch(...){}
    return env->NewStringUTF("");
}
extern "C" JNIEXPORT jstring JNICALL Java_com_dpsmpx_craftyvehicles_server_ServerService_nativeInvitation(JNIEnv* env,jclass,jlong handle){
    try{if(auto* instance=room(handle)){if(auto text=instance->invitation())return env->NewStringUTF(text->c_str());}}catch(...){}
    return nullptr;
}
extern "C" JNIEXPORT jboolean JNICALL Java_com_dpsmpx_craftyvehicles_server_ServerService_nativeAdmin(
    JNIEnv*,jclass,jlong handle,jint action,jint player){
    try{
        auto* instance=room(handle);if(!instance)return JNI_FALSE;
        if(action==0||action==1){instance->lock(action==0);return JNI_TRUE;}
        if(action==2&&player>0&&player<=1000000)return instance->kick(static_cast<cv::physics::PlayerId>(player))?JNI_TRUE:JNI_FALSE;
        if((action==3||action==4)&&player>=0&&player<=1000000)return instance->build_permission(static_cast<cv::physics::PlayerId>(player),action==3)?JNI_TRUE:JNI_FALSE;
        if(action==5&&player==0)return instance->clear_construction()?JNI_TRUE:JNI_FALSE;
    }catch(...){}
    return JNI_FALSE;
}
extern "C" JNIEXPORT void JNICALL Java_com_dpsmpx_craftyvehicles_server_ServerService_nativeStop(JNIEnv*,jclass,jlong handle){
    delete room(handle);
}

extern "C" JNIEXPORT jboolean JNICALL Java_com_dpsmpx_craftyvehicles_server_ServerService_nativeValidateMap(JNIEnv* env,jclass,jbyteArray map,jboolean cooperative){
    try{auto bytes=map_data(env,map);return bytes&&cv::net::dedicated_map(*bytes,cooperative!=0)?JNI_TRUE:JNI_FALSE;}catch(...){return JNI_FALSE;}
}
