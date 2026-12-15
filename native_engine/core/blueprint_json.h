#pragma once
#include "blueprint_domain.h"
#include "bounded_json.h"
#include <limits>
#include <iomanip>
#include <charconv>
#include <cstdint>
namespace cv::domain {
inline bool integer(const json::Value* v,int low,int high,int& out){
    if(!v)return false;
    const auto* n=v->as<double>();
    if(!n||*n<low||*n>high||std::floor(*n)!=*n)return false;
    out=static_cast<int>(*n);return true;
}
inline bool scalar(const json::Value& v,Scalar& out){
    if(auto p=v.as<double>()){out=*p;return true;}
    if(auto p=v.as<bool>()){out=*p;return true;}
    if(auto p=v.as<std::string>()){out=*p;return true;}
    return false;
}
// Accept Godot schemas 1..8; never mutate target until all fields pass.
inline bool decode_value(const json::Value& root,Blueprint& target){
    auto* o=root.as<json::Value::Object>();if(!o)return false;
    int schema=0;if(!integer(json::get(*o,"schema"),1,8,schema))return false;
    auto* parts=json::get(*o,"parts");
    auto* rows=parts?parts->as<json::Value::Array>():nullptr;
    if(!rows||rows->size()>vehicle::max_parts)return false;
    Blueprint candidate;
    unsigned max_id=0;
    for(const auto& row:*rows){
        auto* r=row.as<json::Value::Object>();if(!r)return false;
        auto* k=json::get(*r,"kind");auto* kind=k?k->as<std::string>():nullptr;
        if(!kind||!find_spec(*kind))return false;
        int id=0,yaw=0;
        if(!integer(json::get(*r,"id"),1,100000000,id)||!integer(json::get(*r,"yaw"),0,schema==1?3:23,yaw))return false;
        auto* coord=json::get(*r,"cell");auto* a=coord?coord->as<json::Value::Array>():nullptr;
        Cell cell{};
        if(!a||a->size()!=3||!integer(&(*a)[0],-16,16,cell.x)||!integer(&(*a)[1],0,16,cell.y)||!integer(&(*a)[2],-16,16,cell.z))return false;
        Part p{static_cast<unsigned>(id),*kind,cell,static_cast<unsigned>(yaw)};
        if(auto* paint=json::get(*r,"paint")){int color=0;if(!integer(paint,0,8,color))return false;p.settings["paint"]["value"]=static_cast<double>(color);}
        for(auto name:{"logic","wheel_config","transmission","weapon_config","actuator_config","suspension_joint"}){
            auto* val=json::get(*r,name);if(!val)continue;
            auto* object=val->as<json::Value::Object>();if(!object)return false;
            Config cfg;
            for(const auto& [key,value]:*object){
                // Logic and weapon normalizers in the legacy implementation ignore unknown fields.
                if(std::string_view(name)=="logic"&&key!="a"&&key!="b"&&key!="out"&&key!="threshold")continue;
                if(std::string_view(name)=="weapon_config"&&key!="group"&&key!="powered")continue;
                Scalar v;if(!scalar(value,v))return false;cfg.emplace(key,std::move(v));
            }
            p.settings.emplace(name,std::move(cfg));
        }
        if(!normalize_settings(p.kind,p.settings))return false;
        candidate.parts.push_back(std::move(p));max_id=std::max(max_id,static_cast<unsigned>(id));
    }
    int sequence=static_cast<int>(max_id+1);
    if(auto* n=json::get(*o,"next_id");n&&!integer(n,sequence,100000001,sequence))return false;
    candidate.next_id=static_cast<unsigned>(sequence);
    return replace(target,std::move(candidate))==Fault::none;
}
inline bool decode_json(std::string_view bytes,Blueprint& target){
    json::Value root;
    return json::Parser(bytes).parse(root)&&decode_value(root,target);
}
inline void write_number(std::string& out,double n){
    // All exact integers in this range have at most 16 decimal digits:
    // classic defaultfloat/max_digits10 never uses scientific notation here.
    // Avoid a stream/locale allocation for material IDs, coordinates, etc.
    constexpr double limit=9007199254740992.0;
    if(n>=-limit&&n<=limit&&std::trunc(n)==n){
        if(n==0&&std::signbit(n)){out+="-0";return;}
        char buffer[32];
        const auto result=std::to_chars(buffer,buffer+sizeof(buffer),static_cast<std::int64_t>(n));
        if(result.ec==std::errc{}){out.append(buffer,result.ptr);return;}
    }
    std::ostringstream stream;
    stream.imbue(std::locale::classic());
    stream<<std::setprecision(std::numeric_limits<double>::max_digits10)<<n;
    out+=stream.str();
}
// All keys and string values here are checked against the fixed schema/catalog.
inline void write_scalar(std::string& out,const Scalar& v){
    if(auto n=std::get_if<double>(&v))write_number(out,*n);
    else if(auto b=std::get_if<bool>(&v))out+=*b?"true":"false";
    else {out+='"';out+=std::get<std::string>(v);out+='"';}
}
inline std::optional<std::string> encode_json(Blueprint b){
    Blueprint normalized;
    if(replace(normalized,std::move(b))!=Fault::none)return std::nullopt;
    std::string out="{\"schema\":8,\"parts\":[";
    bool first=true;
    for(const auto& p:normalized.parts){
        if(!first)out+=',';
        first=false;
        out+="{\"id\":"+std::to_string(p.id)+",\"kind\":\""+p.kind+"\",\"yaw\":"+std::to_string(p.yaw)+",\"cell\":["+std::to_string(p.anchor.x)+","+std::to_string(p.anchor.y)+","+std::to_string(p.anchor.z)+"]";
        for(const auto& [name,cfg]:p.settings){
            out+=",\""+name+"\":";
            if(name=="paint"){write_scalar(out,cfg.at("value"));continue;}
            out+='{';bool initial=true;
            for(const auto& [key,v]:cfg){
                if(!initial)out+=',';
                initial=false;out+='"';out+=key;out+="\":";write_scalar(out,v);
            }
            out+='}';
        }
        out+='}';
    }
    out+="],\"next_id\":"+std::to_string(normalized.next_id)+"}";
    return out;
}
} // namespace cv::domain
