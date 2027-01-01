#pragma once
#include "legacy_catalog.h"
#include <string>
#include <variant>
namespace cv::domain {
using Scalar=std::variant<double,bool,std::string>;
using Config=std::map<std::string,Scalar>;
using Settings=std::map<std::string,Config>;
struct Field { const char* name; double low,high,initial; };
// Same persisted palette indices and RGB values as scripts/domain/paint.gd.
inline constexpr std::array<Vec3,9> paint_palette{{
    {1,1,1},{0.78,0.20,0.18},{0.18,0.42,0.82},{0.23,0.64,0.34},
    {0.86,0.72,0.18},{0.88,0.43,0.17},{0.84,0.85,0.84},{0.24,0.26,0.30},{0.55,0.33,0.72}
}};
inline unsigned paint_index(const Settings& settings){
    const auto it=settings.find("paint");if(it==settings.end())return 0;
    const auto field=it->second.find("value");if(field==it->second.end())return 0;
    const auto* v=std::get_if<double>(&field->second);
    return v&&std::isfinite(*v)&&*v>=0&&*v<=8&&std::floor(*v)==*v?static_cast<unsigned>(*v):0;
}
inline Vec3 paint_color(Vec3 factory,const Settings& settings){
    const auto index=paint_index(settings);return index?paint_palette[index]:factory;
}
inline bool fields(Config& cfg,std::initializer_list<Field> rules,bool allow_unknown=false) {
    Config out;
    for(const auto& r:rules){
        auto it=cfg.find(r.name);
        double v=r.initial;
        if(it!=cfg.end()){
            const auto* n=std::get_if<double>(&it->second);
            if(!n||!std::isfinite(*n)||std::floor(*n)!=*n||*n<r.low||*n>r.high)return false;
            v=*n;
        }
        out.emplace(r.name,v);
    }
    if(!allow_unknown)for(const auto& [key,v]:cfg){(void)v;if(!out.contains(key))return false;}
    cfg=std::move(out);return true;
}
inline bool normalize_settings(std::string_view kind,Settings& settings) {
    const auto* s=find_spec(kind);
    if(!s)return false;
    Settings out;
    for(auto [name,cfg]:settings){
        Config defaults;
        if(name=="paint"){
            if(!fields(cfg,{{"value",0,8,0}}))return false;
            defaults={{"value",0.0}};
        }else if(name=="wheel_config"){
            // Additional static hub drop, in centimetres. Keep zero omitted
            // so existing non-default wheel settings retain canonical JSON.
            double ride=0;
            if(auto it=cfg.find("ride_height");it!=cfg.end()){
                const auto* n=std::get_if<double>(&it->second);
                if(!n||!std::isfinite(*n)||std::floor(*n)!=*n||*n<0||*n>60)return false;
                ride=*n;cfg.erase(it);
            }
            if(!s->has(Flag::wheel)||!fields(cfg,{{"spring",60,150,100},{"travel",75,125,100},{"damping",70,150,100},{"grip",80,120,100},{"steering",-100,150,100},{"drive",0,100,100},{"brake",0,150,100}}))return false;
            for(const auto& [key,v]:cfg){(void)v;defaults.emplace(key,100.0);}
            if(ride!=0)cfg.emplace("ride_height",ride);
        }else if(name=="logic"){
            if(s->logic.empty()&&s->actuator.empty()&&kind!="lamp"&&kind!="switch"&&kind!="gripper"&&kind!="winch"&&kind!="cab")return false;
            double threshold=0.5;
            if(auto it=cfg.find("threshold");it!=cfg.end()){
                auto* n=std::get_if<double>(&it->second);
                if(!n||!std::isfinite(*n)||*n<0||*n>1)return false;
                threshold=*n;
            }
            if(!fields(cfg,{{"a",0,16,0},{"b",0,16,0},{"out",0,16,0}},true))return false;
            cfg.emplace("threshold",threshold);
            out.emplace(name,std::move(cfg));continue;
        }else if(name=="weapon_config"){
            if(!s->has(Flag::weapon))return false;
            bool powered=false;
            if(auto it=cfg.find("powered");it!=cfg.end()){
                auto* v=std::get_if<bool>(&it->second);if(!v)return false;powered=*v;
            }
            if(!fields(cfg,{{"group",1,4,1}},true))return false;
            cfg.emplace("powered",powered);
            defaults={{"group",1.0},{"powered",false}};
        }else if(name=="suspension_joint"){
            if((kind!="suspension_hinge"&&kind!="steering_pivot")||!fields(cfg,{{"angle_deg",5,60,30},{"joint_strength",25,200,100}}))return false;
            defaults={{"angle_deg",30.0},{"joint_strength",100.0}};
        }else if(name=="actuator_config"){
            if(s->actuator.empty())return false;
            bool bipolar=false;
            if(auto it=cfg.find("bipolar");it!=cfg.end()){
                auto* v=std::get_if<bool>(&it->second);if(!v||(*v&&s->actuator!="servo"))return false;
                bipolar=*v;cfg.erase(it);
            }
            if(!fields(cfg,{{"range",25,100,100},{"speed",50,150,100},{"force",50,150,100},{"initial",0,100,0}}))return false;
            cfg.emplace("bipolar",bipolar);
            defaults={{"range",100.0},{"speed",100.0},{"force",100.0},{"initial",0.0},{"bipolar",false}};
        }else if(name=="transmission"){
            if(kind!="cab")return false;
            std::string mode="direct",profile="road",steering="axle",tires="force";
            for(const auto& [key,value]:cfg){
                const auto* v=std::get_if<std::string>(&value);if(!v)return false;
                if(key=="mode")mode=*v;else if(key=="profile")profile=*v;else if(key=="steering_mode")steering=*v;else if(key=="tire_model")tires=*v;else return false;
            }
            if(mode!="direct"&&mode!="auto"&&mode!="manual")return false;
            if(profile!="road"&&profile!="crawl"&&profile!="sport")return false;
            if(mode=="direct")profile="road";
            cfg={{"mode",mode},{"profile",profile}};
            defaults={{"mode",std::string("direct")},{"profile",std::string("road")}};
            if(steering!="axle"&&steering!="differential"&&steering!="tracked")return false;
            // Keep the canonical representation of existing axle drafts.
            if(steering!="axle")cfg.emplace("steering_mode",steering);
            if(tires!="force"&&tires!="rotational")return false;
            if(tires=="rotational")cfg.emplace("tire_model",tires);
        }else return false;
        if(cfg!=defaults)out.emplace(name,std::move(cfg));
    }
    settings=std::move(out);return true;
}
// Shared by the simulation and construction preview; wheel radius does
// not depend on ride height or the off-road profile.
inline constexpr double wheel_radius=0.49;
struct SuspensionGeometry {double rest,travel;};
 // Fixed bearing installation: short tire/contact compliance, not a second
 // long-travel suspension. Physical wheel center remains a contact proxy.
inline constexpr SuspensionGeometry hub_compliance{0.10,0.025};
inline constexpr double wheel_spring_per_mass(bool offroad,bool explicit_hub){
    return explicit_hub?(offroad?320.0:400.0):(offroad?92.0:120.0);
}
inline SuspensionGeometry suspension_geometry(const Spec& spec,const Settings& settings){
    const auto number=[&](const char* key,double fallback){
        auto cfg=settings.find("wheel_config");if(cfg==settings.end())return fallback;
        auto field=cfg->second.find(key);if(field==cfg->second.end())return fallback;
        auto value=std::get_if<double>(&field->second);return value&&std::isfinite(*value)?*value:fallback;
    };
    const bool off=spec.has(Flag::offroad);
    const double factor=std::clamp(number("travel",100),75.0,125.0)/100;
    return {(off?0.38:0.30)*factor+std::clamp(number("ride_height",0),0.0,60.0)/100,
            (off?0.34:0.24)*factor};
}
} // namespace cv::domain
