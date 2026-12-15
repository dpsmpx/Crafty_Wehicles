extern "C" JNIEXPORT jstring JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_orientationCatalog(JNIEnv* env,jclass){
    std::string out;
    for(const auto& basis:cv::domain::bases){
        if(!out.empty())out+='\n';
        bool first=true;
        for(const auto& axis:{basis.x,basis.y,basis.z})
            for(int v:{axis.x,axis.y,axis.z}){
                if(!first)out+='\t';
                first=false;out+=std::to_string(v);
            }
    }
    return str(env,out);
}
extern "C" JNIEXPORT jstring JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_catalog(JNIEnv* env,jclass){
    std::string out;
    for(const auto& part:cv::domain::specs){
        const char* category=part.has(cv::domain::Flag::wheel)||part.has(cv::domain::Flag::wheel_mount)||part.id=="suspension_hinge"||part.id=="suspension_carrier"||part.id=="suspension_arm"||part.id=="steering_pivot"||part.power>0?"Drive and wheels":part.has(cv::domain::Flag::weapon)||part.armor>0?"Combat and armor":!part.logic.empty()?"Sensors and logic":!part.actuator.empty()||!part.equipment.empty()||part.has(cv::domain::Flag::freight)||part.has(cv::domain::Flag::coupler)?"Mechanisms and freight":part.has(cv::domain::Flag::electric)||part.capacity>0||part.generation>0||part.draw>0?"Power and electricity":"Structure and cab";
        out+=part.id;out+='\t';out+=part.name;out+='\t';out+=category;out+='\t';out+=std::to_string(part.size.x)+"×"+std::to_string(part.size.y)+"×"+std::to_string(part.size.z);out+='\t';out+=std::to_string(part.mass);out+='\n';
    }
    return str(env,out);
}

extern "C" JNIEXPORT jstring JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_galleryCatalog(JNIEnv* env,jclass cls){
    // Reuse the exact normal catalog order; only gallery adds hybrid rows.
    auto base=Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_catalog(env,cls);
    if(!base)return nullptr;
    const char* text=env->GetStringUTFChars(base,nullptr);if(!text)return nullptr;
    std::string out(text);env->ReleaseStringUTFChars(base,text);env->DeleteLocalRef(base);
    for(const auto& item:render::gallery_hybrid){
        out+=item.id;out+='\t';out+=item.name;out+="\tMechanisms and freight\t";out+=item.dimensions;out+="\t0\n";
    }
    return str(env,out);
}
extern "C" JNIEXPORT jstring JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_discoverLan(JNIEnv* env,jclass,jstring destinations,jobject cancel_token){
    // Scan-owned cancellation token; no renderer or simulation state.
    if(!cancel_token)return str(env,"ERROR: discovery token unavailable");
    auto token_class=env->GetObjectClass(cancel_token);
    if(!token_class)return nullptr;
    auto get=env->GetMethodID(token_class,"get","()Z");
    env->DeleteLocalRef(token_class);
    if(!get)return nullptr;
    const auto cancelled=[&]{return env->ExceptionCheck()||env->CallBooleanMethod(cancel_token,get)==JNI_TRUE||env->ExceptionCheck();};
    const auto cancelled_result=[&]()->jstring{return env->ExceptionCheck()?nullptr:str(env,"CANCELLED");};
    try{
        cv::net::SocketRuntime runtime;if(!runtime.ready())return str(env,"ERROR: network unavailable");
        std::random_device random;const auto nonce=(std::uint64_t(random())<<32)^std::uint64_t(random());
        auto probe=cv::net::DiscoveryProbe::create(nonce?nonce:1);
        if(!probe)return str(env,"ERROR: discovery socket unavailable");
        std::string extra;
        if(destinations&&env->GetStringUTFLength(destinations)<=128){
            const char* data=env->GetStringUTFChars(destinations,nullptr);
            if(!data)return nullptr;
            extra=data;env->ReleaseStringUTFChars(destinations,data);
        }
        const auto targets=net::discovery_destinations(extra);
        bool sent=false;
        const auto query=[&]{
            for(const auto& ip:targets){
                if(cancelled())break;
                if(probe->query(ip))sent=true;
                if(probe->query(ip,net::editor_discovery_fallback_port))sent=true;
            }
        };
        const auto start=Clock::now();
        if(cancelled())return cancelled_result();
        query();
        unsigned rounds=1;
        while(Clock::now()-start<std::chrono::milliseconds(750)){
            if(cancelled())return cancelled_result();
            probe->poll();
            if(rounds<3&&Clock::now()-start>=std::chrono::milliseconds(250*rounds)){
                ++rounds;query();
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        if(cancelled())return cancelled_result();
        if(!sent)return str(env,"ERROR: discovery send failed");
        probe->poll();std::string out;
        for(const auto& room:probe->rooms()){
            const auto& info=room.info;
            out+=room.ip+"\t"+std::to_string(info.tcp_port)+"\t"+std::to_string(info.players)+"\t"+std::to_string(info.capacity)+"\t"+(info.shared?"Shared editor":info.cooperative?"co-op":net::competition_name(info.competition))+"\t"+(info.code_required?"1":"0")+"\n";
        }
        return str(env,out);
    }catch(...){return str(env,"ERROR: discovery failed");}
}
