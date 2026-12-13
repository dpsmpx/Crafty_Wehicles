#pragma once
// Inline definitions included after Workbench is declared.
namespace cv::editor {
inline std::string Workbench::join_failure(const char* reason){pending_join_.reset();return std::string("LAN join failed: ")+reason;}

inline std::string Workbench::begin_join(std::string_view payload,bool shared_mode){
        if(pending_join_)return "LAN join already pending";
        if(!editing_||map_editing_||shared_)return "Open the private vehicle editor first";
        json::Value value;int port=0;
        if(!json::Parser(payload).parse(value))return "LAN join failed: invalid settings";
        const auto* row=value.as<json::Value::Array>();
        if(!row||row->size()!=3||!domain::integer(&(*row)[1],1024,65535,port))return "LAN join failed: invalid address or port";
        const auto* ip=(*row)[0].as<std::string>();const auto* code=(*row)[2].as<std::string>();
        if(!ip||!net::TcpSocket::valid_ipv4(*ip))return "LAN join failed: invalid IPv4 address";
        if(!code||!net::valid_room_code(*code))return "LAN join failed: invalid room code";
        if(!shared_mode&&!play::LanPlay::valid_join_design(editor_.design()))return "LAN join failed: invalid vehicle";
        auto next=std::make_unique<PendingJoin>();
        next->shared_mode=shared_mode;
        next->runtime=std::make_unique<net::SocketRuntime>();
        if(!next->runtime->ready())return "LAN join failed: socket runtime";
        next->ip=*ip;next->code=*code;next->port=static_cast<std::uint16_t>(port);
        int error=0;
        next->socket=net::TcpSocket::begin_connect(next->ip,next->port,next->tcp_pending,&error);
        if(!next->socket)return std::string("LAN join failed: ")+net::tcp_connect_failure(error);
        next->deadline=std::chrono::steady_clock::now()+std::chrono::seconds(5);
        pending_join_=std::move(next);return pending_join_->stage;
    }

inline std::string Workbench::poll_join(){
        if(!pending_join_)return "LAN join not pending";
        auto& j=*pending_join_;
        const auto now=std::chrono::steady_clock::now();
        if(now>=j.deadline)return join_failure(j.stage=="LAN JOIN TCP"?"TCP timeout":j.stage=="LAN JOIN TLS"?"TLS timeout":j.stage=="LAN JOIN GAME"?"room admission timeout":j.stage=="LAN JOIN READY"?"commit expired":"first snapshot timeout");
        if(j.stage=="LAN JOIN READY")return j.stage;
        if(j.socket){
            int error=0;
            const auto state=j.tcp_pending?j.socket->connect_status(&error):net::IoStatus::progress;
            if(state==net::IoStatus::again)return j.stage;
            if(state!=net::IoStatus::progress)return join_failure(net::tcp_connect_failure(error));
            if(j.shared_mode)j.shared_candidate=net::SharedEditorRoom::join_socket(j.ip,j.port,j.code,std::move(j.runtime),std::move(*j.socket));
            else j.candidate=play::LanPlay::join_socket(editor_.design(),j.ip,j.port,j.code,std::move(j.runtime),std::move(*j.socket));
            j.socket.reset();
            if(!j.code.empty())OPENSSL_cleanse(j.code.data(),j.code.size());
            j.code.clear();
            if(!j.candidate&&!j.shared_candidate)return join_failure("TLS setup");
            j.stage="LAN JOIN TLS";j.deadline=now+std::chrono::seconds(5);return j.stage;
        }
        if(j.shared_mode){
            if(!j.shared_candidate||!j.shared_candidate->pump())return join_failure(j.stage=="LAN JOIN TLS"?"TLS or transport closed":"room admission or transport closed");
            const std::string stage=j.shared_candidate->ready()?"LAN JOIN READY":j.shared_candidate->secure()?"LAN JOIN GAME":"LAN JOIN TLS";
            if(stage!=j.stage){j.stage=stage;j.deadline=now+std::chrono::seconds(5);}
            return j.stage;
        }
        if(!j.candidate||!j.candidate->poll_initial_join())
            return join_failure(j.stage=="LAN JOIN TLS"?"TLS or transport closed":j.stage=="LAN JOIN GAME"?"room admission or transport closed":"first snapshot or transport closed");
        const std::string stage=j.candidate->initial_join_stage();
        if(stage!=j.stage){j.stage=stage;j.deadline=now+std::chrono::seconds(5);}
        return j.stage;
    }

inline std::string Workbench::commit_join(){
        if(!pending_join_||pending_join_->stage!="LAN JOIN READY")return "LAN join not ready";
        if(pending_join_->shared_mode){
            if(std::chrono::steady_clock::now()>=pending_join_->deadline)return join_failure("commit expired");
            auto& room=pending_join_->shared_candidate;
            if(!room||!room->pump()||!room->ready())return join_failure("connection closed before commit");
            Editor workspace;
            if(!workspace.load(room->latest())||!room->pulled())return join_failure("room admission or transport closed");
            private_editor_=editor_;shared_=std::move(*room);room.reset();pending_join_.reset();
            editor_=std::move(workspace);clear_selection();
            return "Shared editor opened. Latest draft loaded.";
        }
        if(!pending_join_->candidate)return "LAN join not ready";
        if(std::chrono::steady_clock::now()>=pending_join_->deadline)return join_failure("commit expired");
        if(!pending_join_->candidate->poll_initial_join()||!pending_join_->candidate->connected())return join_failure("connection closed before commit");
        lan_=std::move(*pending_join_->candidate);pending_join_->candidate.reset();pending_join_.reset();
        editing_=false;map_editing_=false;++terrain_revision_;return "OK PLAY";
    }

inline void Workbench::stop_shared_auto(){shared_auto_=false;shared_submitted_.clear();}

inline bool Workbench::pull_shared(){
        if(!shared_||!shared_->ready()||shared_->pending())return false;
        Editor workspace;if(!workspace.load(shared_->latest())||!shared_->pulled())return false;
        editor_=std::move(workspace);clear_selection();return true;
    }

inline void Workbench::sync_shared(){
        if(!shared_){stop_shared_auto();return;}
        shared_->pump();
        if(!shared_->ready()){stop_shared_auto();return;}
        if(!shared_auto_||shared_->pending())return;
        const auto now=std::chrono::steady_clock::now();if(now<shared_due_)return;
        shared_due_=now+std::chrono::milliseconds(200);
        if(!shared_->ready()||!shared_->base()){stop_shared_auto();return;}
        auto local=editor_.save();if(!local){stop_shared_auto();return;}
        if(!shared_submitted_.empty()){
            const auto answer=shared_->result();
            if(answer!=net::DraftResult::accepted&&answer!=net::DraftResult::merged){stop_shared_auto();return;}
            if(shared_->needs_pull()){
                if(*local!=shared_submitted_||!pull_shared()){stop_shared_auto();return;}
                local=editor_.save();if(!local){stop_shared_auto();return;}
            }
            shared_submitted_.clear();
        }
        if(shared_->needs_pull()){stop_shared_auto();return;}
        if(*local==shared_->base_json()){
            if(shared_->revision()!=shared_->base()&&!pull_shared())stop_shared_auto();
            return;
        }
        if(shared_->publish(editor_.design(),true))shared_submitted_=std::move(*local);
        else stop_shared_auto();
    }

inline void Workbench::suspend_network(){pending_join_.reset();if(lan_)lan_->suspend();if(shared_)shared_->close();stop_shared_auto();}

inline std::optional<std::string> Workbench::shared_snapshot()const{
        if(!editing_||!shared_||!shared_->hosting()||!shared_->ready())return std::nullopt;
        return shared_->latest();
    }

inline std::optional<std::string> Workbench::shared_checkpoint()const{
        if(!editing_||!shared_)return std::nullopt;
        return shared_->checkpoint();
    }

inline std::uint64_t Workbench::shared_checkpoint_revision()const{
        return editing_&&shared_&&shared_->hosting()&&shared_->ready()?shared_->revision():0;
    }

inline bool Workbench::restore_shared(std::string_view bytes,std::uint16_t port,std::string_view code,std::string_view bind){
        // Zero requests an OS-assigned port for native integration tests or
        // embedded callers; the Android UI still requires an explicit port.
        if(!editing_||map_editing_||shared_||(port&&port<1024)||!net::valid_room_code(code))return false;
        auto room=net::SharedEditorRoom::restore(bytes,port,code,bind);
        if(!room)return false;
        Editor workspace;if(!workspace.load(room->latest()))return false;
        room->enable_discovery();
        private_editor_=editor_;shared_=std::move(*room);
        editor_=std::move(workspace);clear_selection();return true;
    }

inline std::optional<std::string> Workbench::recovery_snapshot(bool maps)const{
        if(!editing_||shared_||pending_join_||map_editing_!=maps)return std::nullopt;
        return maps?map_editor_.save():editor_.save();
    }
} // namespace cv::editor
