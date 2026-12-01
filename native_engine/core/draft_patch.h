#pragma once
#include "draft_merge.h"
namespace cv::net {
// Compact row transactions. Reuse the canonical blueprint codec for all
// settings and geometry validation; do not introduce a second design schema.
inline void patch_quote(std::string& out,std::string_view value){
    constexpr char hex[]="0123456789abcdef";
    out+='"';
    for(unsigned char c:value){
        if(c=='"'||c=='\\'){out+='\\';out+=static_cast<char>(c);}
        else if(c<32){out+="\\u00";out+=hex[c>>4];out+=hex[c&15];}
        else out+=static_cast<char>(c);
    }
    out+='"';
}
inline void patch_json(std::string& out,const json::Value& v){
    if(auto n=v.as<double>())domain::write_number(out,*n);
    else if(auto b=v.as<bool>())out+=*b?"true":"false";
    else if(auto s=v.as<std::string>())patch_quote(out,*s);
    else if(auto a=v.as<json::Value::Array>()){
        out+='[';bool first=true;
        for(const auto& item:*a){if(!first)out+=',';first=false;patch_json(out,item);}
        out+=']';
    }else if(auto o=v.as<json::Value::Object>()){
        out+='{';bool first=true;
        for(const auto& [key,item]:*o){if(!first)out+=',';first=false;patch_quote(out,key);out+=':';patch_json(out,item);}
        out+='}';
    }else out+="null";
}
using PatchRows=std::array<std::map<int,std::string>,4>;
inline bool draft_rows(std::string_view text,PatchRows& rows,int& next){
    json::Value root;if(!json::Parser(text).parse(root))return false;
    auto o=root.as<json::Value::Object>();if(!o)return false;
    auto b=json::get(*o,"blocks");auto blocks=b?b->as<json::Value::Object>():nullptr;
    if(!blocks||!domain::integer(json::get(*blocks,"next_id"),1,100000001,next))return false;
    const std::array<const json::Value*,4> fields{json::get(*blocks,"parts"),json::get(*o,"nodes"),json::get(*o,"beams"),json::get(*o,"flex")};
    for(unsigned k=0;k<fields.size();++k){
        if(k==3&&!fields[k])continue;
        auto a=fields[k]?fields[k]->as<json::Value::Array>():nullptr;if(!a)return false;
        for(const auto& row:*a){
            auto obj=row.as<json::Value::Object>();int id=0;
            if(!obj||!domain::integer(json::get(*obj,"id"),1,100000000,id))return false;
            std::string value;patch_json(value,row);
            if(!rows[k].emplace(id,std::move(value)).second)return false;
        }
    }
    return true;
}
inline std::optional<std::string> encode_draft_patch(std::string_view base,std::string_view local){
    PatchRows b,l;int old_next=0,next=0;
    if(!draft_rows(base,b,old_next)||!draft_rows(local,l,next))return std::nullopt;
    std::string out="["+std::to_string(next)+",[";
    bool first=true;
    for(unsigned k=0;k<b.size();++k){
        const auto append=[&](int id,std::string_view value){
            if(!first){out+=',';}
            first=false;out+="["+std::to_string(k)+","+std::to_string(id)+",";
            out+=value;out+=']';
        };
        for(const auto& [id,row]:b[k])if(!l[k].contains(id))append(id,"null");
        for(const auto& [id,row]:l[k]){
            auto it=b[k].find(id);if(it==b[k].end()||it->second!=row)append(id,row);
        }
    }
    out+="]]";if(out.size()>json::max_bytes)return std::nullopt;
    return out;
}
inline std::optional<std::string> apply_draft_patch(std::string_view base,std::string_view patch){
    PatchRows rows;int next=0;
    if(!draft_rows(base,rows,next))return std::nullopt;
    json::Value root;if(!json::Parser(patch).parse(root))return std::nullopt;
    const auto a=root.as<json::Value::Array>();
    if(!a||a->size()!=2||!domain::integer(&(*a)[0],1,100000001,next))return std::nullopt;
    const auto ops=(*a)[1].as<json::Value::Array>();
    if(!ops||ops->size()>1024)return std::nullopt;
    std::set<std::pair<int,int>> seen;
    for(const auto& op:*ops){
        auto row=op.as<json::Value::Array>();int k=0,id=0;
        if(!row||row->size()!=3||!domain::integer(&(*row)[0],0,3,k)||!domain::integer(&(*row)[1],1,100000000,id)||!seen.emplace(k,id).second)return std::nullopt;
        auto& table=rows[static_cast<std::size_t>(k)];const auto& value=(*row)[2];
        if(value.as<std::nullptr_t>()){if(!table.erase(id))return std::nullopt;}
        else{
            auto obj=value.as<json::Value::Object>();int inner=0;
            if(!obj||!domain::integer(json::get(*obj,"id"),1,100000000,inner)||inner!=id)return std::nullopt;
            std::string encoded;patch_json(encoded,value);table[id]=std::move(encoded);
        }
    }
    const auto array=[](const auto& table){
        std::string out="[";bool first=true;
        for(const auto& [id,row]:table){(void)id;if(!first){out+=',';}first=false;out+=row;}
        return out+"]";
    };
    const auto candidate="{\"format\":\"cv-hybrid\",\"version\":2,\"blocks\":{\"schema\":8,\"next_id\":"+std::to_string(next)+",\"parts\":"+array(rows[0])+"},\"nodes\":"+array(rows[1])+",\"beams\":"+array(rows[2])+",\"flex\":"+array(rows[3])+"}";
    frame::Design design;if(!frame::decode_json(candidate,design))return std::nullopt;
    return frame::encode_json(std::move(design));
}
}
