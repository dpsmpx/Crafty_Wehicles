extern "C" JNIEXPORT void JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_suspendNetwork(JNIEnv*,jclass,jlong handle){
    if(auto* a=get(handle))a->session.suspend_network();
}
extern "C" JNIEXPORT jstring JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_exportJournal(JNIEnv* env,jclass,jlong handle){
    auto* a=get(handle);
    try{return str(env,a?a->journal.snapshot():"No session");}catch(...){return str(env,"ERROR: journal export");}
}

extern "C" JNIEXPORT jstring JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_editorCommand(JNIEnv* env,jclass,jlong handle,jstring command,jstring payload){
    auto* a=get(handle);if(!a||!command||!payload)return str(env,"Invalid command");
    if(env->GetStringUTFLength(command)>64||env->GetStringUTFLength(payload)>static_cast<jsize>(cv::json::max_bytes))return str(env,"Command too large");
    const char* cmd=env->GetStringUTFChars(command,nullptr);
    if(!cmd)return nullptr;
    const char* data=env->GetStringUTFChars(payload,nullptr);
    if(!data){env->ReleaseStringUTFChars(command,cmd);return nullptr;}
    std::string result;
    try{
        const bool previous=a->session.editing();const auto rev=a->session.terrain_revision();
        const std::string_view action(cmd);
        if(action=="replay_status")result=a->recording.status();
        else if(action=="replay_auto"){
            a->replay_auto=std::string_view(data)=="1";
            if(!a->replay_auto&&a->recording.automatic()&&!a->lan_replay_tick)a->recording.stop();
            result=a->recording.status();
        }
        else if(action=="replay_lan_auto"){
            a->lan_replay_auto=std::string_view(data)=="1";
            if(!a->lan_replay_auto&&a->recording.automatic()&&a->lan_replay_tick)a->recording.stop();
            result=a->recording.status();
        }
        else if(action=="replay_start"){
            const auto& lan=a->session.lan();
            if(previous||a->session.draft_trial_active())result="Local driving session required";
            else if(lan&&!lan->replay_ready())result="Wait for synchronized LAN scene";
            else if(!a->start_replay(false))result="Recording active or unsaved";
            else result=a->recording.status();
        }
        else if(action=="replay_stop"){
            const auto& lan=a->session.lan();
            if(lan&&lan->roster()&&lan->roster()->competition!=net::Competition::none&&lan->roster()->phase==net::MatchPhase::running)a->lan_round_capture.mark(lan->roster()->round);
            a->recording.stop();result=a->recording.status();
        }
        else if(action=="replay_ack"){
            std::uint64_t id=0;std::string_view value(data);
            auto parsed=std::from_chars(value.data(),value.data()+value.size(),id);
            result=parsed.ec==std::errc{}&&parsed.ptr==value.data()+value.size()&&a->recording.acknowledge(id)?"OK":"Invalid replay acknowledgment";
        }
        else if(action=="career_ack")result=a->results.ack(data)?"OK":"Invalid result acknowledgment";
        else{
            a->collect_results();a->finish_automatic();
            if(action=="career_pending")result=a->results.pending();
            else if((action=="edit"||action=="match_tanks_retry")&&!previous&&a->results.backpressure())result="Save pending results before starting another run";
            else{
                result=a->session.command(cmd,data);
                if(result=="OK PLAY"){
                    a->results.new_run();a->recording.stop();a->lan_replay_tick.reset();a->lan_round_capture.reset();
                    if(a->replay_auto&&!a->session.lan()&&!a->session.draft_trial_active())a->start_replay(true);
                }else if(result=="OK EDIT")a->recording.stop();
                else if(auto event=a->results.observe(result);!event.empty())result=std::move(event);
                if(previous!=a->session.editing()||rev!=a->session.terrain_revision()){a->reset_clock();log(*a,result);}
            }
        }
        if(action=="lan_join"||action.starts_with("lan_join_")){
            // Fixed stage/result strings only: never log the payload, IP, room code or design.
            if(action!="lan_join_poll"||result!=a->last_join_stage)log(*a,"network_join stage="+result);
            a->last_join_stage=result;
        }
    }catch(...){result="Editor error";if(std::string_view(cmd).starts_with("lan_join")){a->session.command("lan_join_cancel");log(*a,"network_join stage=internal_error");}}
    env->ReleaseStringUTFChars(payload,data);env->ReleaseStringUTFChars(command,cmd);
    return str(env,result);
}
extern "C" JNIEXPORT jstring JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_mapHud(JNIEnv* env,jclass,jlong handle){
    auto* a=get(handle);if(!a)return str(env,"");
    try{return str(env,a->session.map_hud());}catch(...){return str(env,"");}
}
extern "C" JNIEXPORT jint JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_editorUiState(JNIEnv*,jclass,jlong handle){
    auto* a=get(handle);return a?static_cast<jint>(a->session.editor_ui_state()):0;
}
extern "C" JNIEXPORT jstring JNICALL Java_com_dpsmpx_craftyvehicles_nativepreview_NativeActivity_editorTap(JNIEnv* env,jclass,jlong handle,jfloat x,jfloat y,jfloat aspect){
    auto* a=get(handle);if(!a)return str(env,"No session");
    try{return str(env,a->session.tap(x,y,aspect));}catch(...){return str(env,"Editor error");}
}
