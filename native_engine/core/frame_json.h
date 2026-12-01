#pragma once
#include "frame_domain.h"
#include "blueprint_json.h"
namespace cv::frame {
inline bool read_cell(const json::Value* v,Cell& out,int low,int high){
    const auto* a=v?v->as<json::Value::Array>():nullptr;
    return a&&a->size()==3&&domain::integer(&(*a)[0],low,high,out.x)&&domain::integer(&(*a)[1],low,high,out.y)&&domain::integer(&(*a)[2],low,high,out.z);
}
inline bool read_id(const json::Value* v,Id& out){
    int id=0;if(!domain::integer(v,1,100000000,id))return false;
    out=static_cast<Id>(id);return true;
}
inline bool decode_json(std::string_view bytes,Design& target){
    json::Value root;
    if(!json::Parser(bytes).parse(root))return false;
    const auto* obj=root.as<json::Value::Object>();if(!obj)return false;
    Design d;
    auto* tag=json::get(*obj,"format");
    if(!tag){
        if(!domain::decode_value(root,d.blocks))return false;
        return replace(target,std::move(d))==Fault::none;
    }
    const auto* format=tag->as<std::string>();
    int version=0;
    if(!format||*format!="cv-hybrid"||!domain::integer(json::get(*obj,"version"),1,2,version))return false;
    auto* blocks=json::get(*obj,"blocks");
    if(!blocks||!domain::decode_value(*blocks,d.blocks))return false;
    auto* ns=json::get(*obj,"nodes");auto* bs=json::get(*obj,"beams");
    const auto* nodes=ns?ns->as<json::Value::Array>():nullptr;
    const auto* beams=bs?bs->as<json::Value::Array>():nullptr;
    if(!nodes||!beams||nodes->size()>128||beams->size()>256)return false;
    for(const auto& item:*nodes){
        const auto* o=item.as<json::Value::Object>();if(!o)return false;
        Node n;
        if(!read_id(json::get(*o,"id"),n.id)||!read_cell(json::get(*o,"quarter"),n.quarter,-66,66))return false;
        if(auto* value=json::get(*o,"port")){
            const auto* p=value->as<json::Value::Object>();if(!p)return false;
            Port port;
            if(!read_id(json::get(*p,"part"),port.part)||!read_cell(json::get(*p,"cell"),port.cell,-16,16)||!read_cell(json::get(*p,"normal"),port.normal,-1,1))return false;
            n.port=port;
        }
        d.nodes.push_back(n);
    }
    for(const auto& item:*beams){
        const auto* o=item.as<json::Value::Object>();if(!o)return false;
        Beam b;int m=0,s=0;
        if(!read_id(json::get(*o,"id"),b.id)||!read_id(json::get(*o,"a"),b.a)||!read_id(json::get(*o,"b"),b.b)||!domain::integer(json::get(*o,"material"),0,2,m)||!domain::integer(json::get(*o,"section"),0,2,s))return false;
        b.material=static_cast<Material>(m);b.section=static_cast<Section>(s);d.beams.push_back(b);
    }
    if(version==2){
        const auto* field=json::get(*obj,"flex");
        const auto* rows=field?field->as<json::Value::Array>():nullptr;
        if(!rows||rows->size()>128)return false;
        for(const auto& item:*rows){
            const auto* o=item.as<json::Value::Object>();if(!o)return false;
            Flex f;int kind=0;
            if(!read_id(json::get(*o,"id"),f.id)||!read_id(json::get(*o,"a"),f.a)||!read_id(json::get(*o,"b"),f.b)||!domain::integer(json::get(*o,"kind"),0,2,kind))return false;
            f.kind=static_cast<FlexKind>(kind);
            const auto read=[&](const char* key,double& target){
                const auto* value=json::get(*o,key);const auto* n=value?value->as<double>():nullptr;
                if(!n)return false;
                target=*n;return true;
            };
            if(!read("rest",f.rest)||!read("stiffness",f.stiffness)||!read("damping",f.damping)||!read("max_force",f.max_force)||!read("break_force",f.break_force))return false;
            d.flex.push_back(f);
        }
    }else if(json::get(*obj,"flex"))return false;
    return replace(target,std::move(d))==Fault::none;
}
inline std::string cell_json(Cell c){
    return "["+std::to_string(c.x)+","+std::to_string(c.y)+","+std::to_string(c.z)+"]";
}
inline std::optional<std::string> encode_json(Design input){
    Design d;if(replace(d,std::move(input))!=Fault::none)return std::nullopt;
    auto blocks=domain::encode_json(d.blocks);if(!blocks)return std::nullopt;
    std::string out="{\"format\":\"cv-hybrid\",\"version\":"+std::to_string(d.flex.empty()?1:2)+",\"blocks\":"+*blocks+",\"nodes\":[";
    bool first=true;
    for(const auto& n:d.nodes){
        if(!first)out+=',';
        first=false;
        out+="{\"id\":"+std::to_string(n.id)+",\"quarter\":"+cell_json(n.quarter);
        if(n.port){const auto& p=*n.port;out+=",\"port\":{\"part\":"+std::to_string(p.part)+",\"cell\":"+cell_json(p.cell)+",\"normal\":"+cell_json(p.normal)+"}";}
        out+='}';
    }
    out+="],\"beams\":[";first=true;
    for(const auto& b:d.beams){
        if(!first)out+=',';
        first=false;
        out+="{\"id\":"+std::to_string(b.id)+",\"a\":"+std::to_string(b.a)+",\"b\":"+std::to_string(b.b)+",\"material\":"+std::to_string(static_cast<unsigned>(b.material))+",\"section\":"+std::to_string(static_cast<unsigned>(b.section))+"}";
    }
    out+=']';
    if(!d.flex.empty()){
        out+=",\"flex\":[";first=true;
        for(const auto& f:d.flex){
            if(!first)out+=',';
            first=false;
            out+="{\"id\":"+std::to_string(f.id)+",\"a\":"+std::to_string(f.a)+",\"b\":"+std::to_string(f.b)+",\"kind\":"+std::to_string(static_cast<unsigned>(f.kind));
            for(const auto& [key,value]:std::array<std::pair<const char*,double>,5>{{{"rest",f.rest},{"stiffness",f.stiffness},{"damping",f.damping},{"max_force",f.max_force},{"break_force",f.break_force}}}){
                out+=",\"";out+=key;out+="\":";domain::write_number(out,value);
            }
            out+='}';
        }
        out+=']';
    }
    out+='}';
    if(out.size()>json::max_bytes)return std::nullopt;
    return out;
}
} // namespace cv::frame
