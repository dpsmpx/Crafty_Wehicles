#pragma once
#include "lan_session.h"
#include <charconv>
#include <sstream>
namespace cv::net {
enum class AdminAction {status,lock,unlock,kick,stop,build_allow,build_deny,build_clear};
struct AdminCommand {std::uint64_t epoch{},serial{};AdminAction action{};PlayerId player{};};
inline std::optional<AdminCommand> parse_admin(std::string_view text){
    if(text.empty()||text.size()>256||text.find('\0')!=std::string_view::npos)return std::nullopt;
    std::istringstream input{std::string(text)};
    std::string epoch,serial,action,player,extra;
    if(!(input>>epoch>>serial>>action))return std::nullopt;
    const auto number=[](std::string_view s,std::uint64_t& value){
        auto result=std::from_chars(s.data(),s.data()+s.size(),value);return result.ec==std::errc{}&&result.ptr==s.data()+s.size();
    };
    AdminCommand c;
    if(!number(epoch,c.epoch)||!number(serial,c.serial)||!c.epoch||!c.serial)return std::nullopt;
    if(action=="status")c.action=AdminAction::status;
    else if(action=="lock")c.action=AdminAction::lock;
    else if(action=="unlock")c.action=AdminAction::unlock;
    else if(action=="stop")c.action=AdminAction::stop;
    else if(action=="build-clear")c.action=AdminAction::build_clear;
    else if(action=="kick"||action=="build-allow"||action=="build-deny"){
        c.action=action=="kick"?AdminAction::kick:action=="build-allow"?AdminAction::build_allow:AdminAction::build_deny;
        std::uint64_t id=0;
        if(!(input>>player)||!number(player,id)||(action=="kick"&&!id)||id>1000000)return std::nullopt;
        c.player=static_cast<PlayerId>(id);
    }else return std::nullopt;
    if(input>>extra)return std::nullopt;
    return c;
}
class LocalAdmin {
    std::uint64_t serial_{};
public:
    // The local operator supplies the current process epoch, so old files
    // left by a previous process cannot issue commands to a new room.
    std::optional<bool> apply(LanHost& host,const AdminCommand& c,bool& stop){
        if(c.epoch!=host.epoch()||c.serial<=serial_)return std::nullopt;
        serial_=c.serial;
        switch(c.action){
            case AdminAction::status:return true;
            case AdminAction::lock:host.lock_admission(true);return true;
            case AdminAction::unlock:host.lock_admission(false);return true;
            case AdminAction::kick:return host.kick(c.player);
            case AdminAction::stop:stop=true;return true;
            case AdminAction::build_allow:return host.set_dedicated_build(c.player,true);
            case AdminAction::build_deny:return host.set_dedicated_build(c.player,false);
            case AdminAction::build_clear:return host.dedicated_cleanup();
        }
        return false;
    }
};
}
