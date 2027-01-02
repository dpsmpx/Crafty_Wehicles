#pragma once
#include "map_definition.h"
namespace cv::maps {
inline bool number(const json::Value& v,double& out){auto* n=v.as<double>();if(!n||!std::isfinite(*n))return false;out=*n;return true;}
inline bool vec(const json::Value::Array& a,std::size_t i,Vec3& p){return i+3<=a.size()&&number(a[i],p.x)&&number(a[i+1],p.y)&&number(a[i+2],p.z);}
inline bool uint(const json::Value& v,int lo,int hi,unsigned& out){int n;if(!domain::integer(&v,lo,hi,n))return false;out=static_cast<unsigned>(n);return true;}
inline bool read_rules(const json::Value::Array& a,std::size_t offset,Rules& r){
    return a.size()==offset+5&&uint(a[offset],0,1024,r.max_components)&&number(a[offset+1],r.max_mass)&&
        number(a[offset+2],r.min_block_integrity)&&number(a[offset+3],r.gold_seconds)&&number(a[offset+4],r.silver_seconds);
}
inline bool decode(std::string_view bytes,Definition& target){
    json::Value root;if(!json::Parser(bytes).parse(root))return false;
    const auto* o=root.as<json::Value::Object>();if(!o)return false;
    const auto* tag=json::get(*o,"format");const auto* name=tag?tag->as<std::string>():nullptr;
    int version=0;if(!name||*name!="cv-map"||!domain::integer(json::get(*o,"version"),1,11,version))return false;
    const auto array=[&](const char* key)->const json::Value::Array*{auto* v=json::get(*o,key);return v?v->as<json::Value::Array>():nullptr;};
    const auto* spawn=array("spawn");const auto* terrain=array("terrain");const auto* heights=array("heights");const auto* materials=array("materials");
    const auto* objects=array("objects");const auto* bridges=array("bridges");const auto* links=array("links");const auto* goals=array("goals");
    const auto* limit=json::get(*o,"time_limit");
    Definition d;
    if(!spawn||spawn->size()!=3||!vec(*spawn,0,d.spawn)||!terrain||terrain->size()!=5||!heights||!materials||!objects||!bridges||!links||!goals||!limit||!number(*limit,d.time_limit))return false;
    auto& t=d.terrain;
    if(!uint((*terrain)[0],2,static_cast<int>(max_map_dimension),t.nx)||!uint((*terrain)[1],2,static_cast<int>(max_map_dimension),t.nz)||!number((*terrain)[2],t.x)||!number((*terrain)[3],t.z)||!number((*terrain)[4],t.spacing))return false;
    if(heights->size()!=t.nx*t.nz||materials->size()!=(t.nx-1)*(t.nz-1)||objects->size()>128||bridges->size()>8||links->size()>128||goals->size()>64)return false;
    t.heights.clear();t.materials.clear();
    // Reserve only bounded lengths after their count checks.
    t.heights.reserve(heights->size());t.materials.reserve(materials->size());
    d.objects.reserve(objects->size());d.bridges.reserve(bridges->size());
    d.links.reserve(links->size());d.goals.reserve(goals->size());
    for(const auto& h:*heights){double x;if(!number(h,x))return false;t.heights.push_back(x);}
    for(const auto& m:*materials){unsigned x;if(!uint(m,0,static_cast<int>(Surface::sand),x))return false;t.materials.push_back(static_cast<Surface>(x));}
    for(const auto& item:*objects){
        auto* a=item.as<json::Value::Array>();Object row;unsigned kind=0,fixed=0;auto& p=row.prop;
        if(!a||a->size()!=(version>=3?18u:14u)||!uint((*a)[0],1000,1000000,p.id)||!uint((*a)[1],0,version>=9?5:4,kind)||!uint((*a)[2],0,1,fixed)||!vec(*a,3,p.center)||!vec(*a,6,p.half)||!number((*a)[9],p.mass)||!number((*a)[10],p.rotation.w)||!number((*a)[11],p.rotation.x)||!number((*a)[12],p.rotation.y)||!number((*a)[13],p.rotation.z))return false;
        p.kind=static_cast<PropKind>(kind);row.fixed=fixed!=0;
        if(version>=3){
            PlatformMotion motion;if(!vec(*a,14,motion.travel)||!number((*a)[17],motion.period))return false;
            if(motion.period!=0)row.motion=motion;
            else if(norm(motion.travel)!=0)return false;
        }
        d.objects.push_back(row);
    }
    for(const auto& item:*bridges){
        const auto* a=item.as<json::Value::Array>();BridgeDesc b;
        if(!a||a->size()!=15||!uint((*a)[0],1000,1000000,b.first_id)||!vec(*a,1,b.start)||!vec(*a,4,b.end)||!uint((*a)[7],2,32,b.segments)||!number((*a)[8],b.width)||!number((*a)[9],b.thickness)||!number((*a)[10],b.segment_mass)||!number((*a)[11],b.break_impulse)||!number((*a)[12],b.cable_height)||!number((*a)[13],b.cable_slack)||!number((*a)[14],b.cable_break_impulse))return false;
        d.bridges.push_back(b);
    }
    for(const auto& item:*links){
        const auto* a=item.as<json::Value::Array>();Link l;unsigned kind=0;
        if(!a||a->size()!=14||!uint((*a)[0],1000,1000000,l.a)||!uint((*a)[1],0,1000000,l.b)||!uint((*a)[2],0,2,kind)||!vec(*a,3,l.pa)||!vec(*a,6,l.pb)||!number((*a)[9],l.rest)||!number((*a)[10],l.stiffness)||!number((*a)[11],l.damping)||!number((*a)[12],l.max_force)||!number((*a)[13],l.break_force))return false;
        l.kind=static_cast<frame::FlexKind>(kind);d.links.push_back(l);
    }
    for(const auto& item:*goals){
        const auto* a=item.as<json::Value::Array>();Goal g;
        if(!a||a->size()!=(version==1?8u:9u)||!uint((*a)[0],0,1000000,g.body)||!vec(*a,1,g.center)||!number((*a)[4],g.radius)||!number((*a)[5],g.vertical)||!number((*a)[6],g.max_speed)||!number((*a)[7],g.dwell))return false;
        if(version>=2){unsigned condition=0;if(!uint((*a)[8],0,2,condition))return false;g.condition=static_cast<CargoCondition>(condition);}
        d.goals.push_back(g);
    }
    if(version>=4){
        const auto* targets=array("targets");
        if(!targets||(version==4&&targets->empty())||targets->size()>32)return false;
        d.targets.reserve(targets->size());
        for(const auto& item:*targets){
            const auto* a=item.as<json::Value::Array>();Target row;
            if(!a||a->size()!=3||!uint((*a)[0],1000,1000000,row.body)||!number((*a)[1],row.health)||!uint((*a)[2],1,10000,row.points))return false;
            d.targets.push_back(row);
        }
    }
    if(version>=5){const auto* rules=array("rules");if(!rules||!read_rules(*rules,0,d.rules)||(version==5&&!d.rules.enabled()))return false;}
    if(version==6||(version>=7&&json::get(*o,"water"))){
        const auto* water=array("water");
        if(!water||water->empty()||water->size()>max_water_regions)return false;
        d.water.reserve(water->size());
        for(const auto& item:*water){
            const auto* a=item.as<json::Value::Array>();WaterRegion w;
            if(!a||a->size()!=5||!number((*a)[0],w.x_min)||!number((*a)[1],w.z_min)||
                !number((*a)[2],w.x_max)||!number((*a)[3],w.z_max)||!number((*a)[4],w.level))return false;
            d.water.push_back(w);
        }
    }else if(json::get(*o,"water"))return false;
    if(version==7||version==8||(version>=9&&json::get(*o,"plants"))){
        const auto* plants=array("plants");
        if(!plants||plants->empty()||plants->size()>max_plants)return false;
        d.plants.reserve(plants->size());
        for(const auto& item:*plants){
            const auto* a=item.as<json::Value::Array>();Plant p;unsigned kind=0;
            if(!a||a->size()!=4||!uint((*a)[0],0,version>=8?3:2,kind)||!uint((*a)[1],0,plant_coordinate_max,p.u)||
                !uint((*a)[2],0,plant_coordinate_max,p.v)||!uint((*a)[3],0,15,p.variant))return false;
            p.kind=static_cast<PlantKind>(kind);d.plants.push_back(p);
        }
        if(version==8&&std::none_of(d.plants.begin(),d.plants.end(),solid_tree))return false;
    }else if(json::get(*o,"plants"))return false;
    if(version==9&&std::none_of(d.objects.begin(),d.objects.end(),[](const auto& o){return o.prop.kind==PropKind::boulder;}))return false;
    if(version>=10){
        const auto* a=array("tanks");
        auto& setup=d.tanks.emplace();
        unsigned rule=0;
        if(!a||a->size()!=(version==11?6u:5u)||!uint((*a)[0],30,120,setup.seconds)||!uint((*a)[1],0,1,rule)||
            !uint((*a)[2],0,3,setup.profile))return false;
        setup.survive=rule!=0;
        const auto points=[](const json::Value& v,std::vector<Vec3>& out,std::size_t limit){
            const auto* rows=v.as<json::Value::Array>();
            if(!rows||rows->size()>limit)return false;
            for(const auto& item:*rows){
                const auto* pair=item.as<json::Value::Array>();Vec3 p{};
                if(!pair||pair->size()!=2||!number((*pair)[0],p.x)||!number((*pair)[1],p.z))return false;
                out.push_back(p);
            }
            return true;
        };
        if(!points((*a)[3],setup.rivals,3)||!points((*a)[4],setup.patrol,8))return false;
        if(version==11&&(!points((*a)[5],setup.cover,TankScenario::cover_limit)||setup.cover.empty()))return false;
    }else if(json::get(*o,"tanks"))return false;
    if(!valid(d))return false;
    target=std::move(d);return true;
}
inline std::optional<std::string> encode(const Definition& d){
    if(!valid(d)||d.terrain.materials.size()!=(d.terrain.nx-1)*(d.terrain.nz-1))return std::nullopt;
    const bool wet=!d.water.empty(),planted=!d.plants.empty();
    const bool physical=std::any_of(d.plants.begin(),d.plants.end(),solid_tree);
    const bool rocky=std::any_of(d.objects.begin(),d.objects.end(),[](const auto& o){return o.prop.kind==PropKind::boulder;});
    const bool rules=wet||planted||rocky||d.tanks||d.rules.enabled();
    const bool training=rules||!d.targets.empty();
    const bool moving=training||std::any_of(d.objects.begin(),d.objects.end(),[](const auto& o){return o.motion.has_value();});
    const bool extended=moving||std::any_of(d.goals.begin(),d.goals.end(),[](const auto& g){return g.condition!=CargoCondition::any;});
    std::string out="{\"format\":\"cv-map\",\"version\":"+std::to_string(d.tanks?(d.tanks->cover.empty()?10:11):rocky?9:physical?8:planted?7:wet?6:rules?5:training?4:moving?3:extended?2:1);
    // The validated schema bounds each collection. Reserve a modest
    // estimate; actual canonical bytes and final size limit are unchanged.
    out.reserve(std::min<std::size_t>(json::max_bytes,256+d.terrain.heights.size()*8+
        d.terrain.materials.size()*2+d.objects.size()*160+d.bridges.size()*160+
        d.links.size()*144+d.goals.size()*96+d.targets.size()*32+d.plants.size()*24+d.water.size()*64));
    auto row=[&](std::initializer_list<double> values){
        out+='[';bool first=true;
        for(double n:values){if(!first)out+=',';first=false;domain::write_number(out,n);}out+=']';
    };
    auto begin=[&](const char* field){out+=",\"";out+=field;out+="\":[";};
    auto next=[&](bool& first){if(!first)out+=',';first=false;};
    out+=",\"spawn\":";row({d.spawn.x,d.spawn.y,d.spawn.z});
    const auto& t=d.terrain;
    out+=",\"terrain\":";row({double(t.nx),double(t.nz),t.x,t.z,t.spacing});
    bool first=true;begin("heights");for(double h:t.heights){next(first);domain::write_number(out,h);}out+=']';
    first=true;begin("materials");for(auto m:t.materials){next(first);domain::write_number(out,double(static_cast<unsigned>(m)));}out+=']';
    first=true;begin("objects");for(const auto& o:d.objects){
        const auto& p=o.prop;next(first);
        if(moving){const auto m=o.motion.value_or(PlatformMotion{});row({double(p.id),double(static_cast<unsigned>(p.kind)),o.fixed?1.0:0.0,p.center.x,p.center.y,p.center.z,p.half.x,p.half.y,p.half.z,p.mass,p.rotation.w,p.rotation.x,p.rotation.y,p.rotation.z,m.travel.x,m.travel.y,m.travel.z,m.period});}
        else row({double(p.id),double(static_cast<unsigned>(p.kind)),o.fixed?1.0:0.0,p.center.x,p.center.y,p.center.z,p.half.x,p.half.y,p.half.z,p.mass,p.rotation.w,p.rotation.x,p.rotation.y,p.rotation.z});
    }out+=']';
    first=true;begin("bridges");for(const auto& b:d.bridges){next(first);row({double(b.first_id),b.start.x,b.start.y,b.start.z,b.end.x,b.end.y,b.end.z,double(b.segments),b.width,b.thickness,b.segment_mass,b.break_impulse,b.cable_height,b.cable_slack,b.cable_break_impulse});}out+=']';
    first=true;begin("links");for(const auto& l:d.links){next(first);row({double(l.a),double(l.b),double(static_cast<unsigned>(l.kind)),l.pa.x,l.pa.y,l.pa.z,l.pb.x,l.pb.y,l.pb.z,l.rest,l.stiffness,l.damping,l.max_force,l.break_force});}out+=']';
    first=true;begin("goals");for(const auto& g:d.goals){
        next(first);
        if(extended)row({double(g.body),g.center.x,g.center.y,g.center.z,g.radius,g.vertical,g.max_speed,g.dwell,double(static_cast<unsigned>(g.condition))});
        else row({double(g.body),g.center.x,g.center.y,g.center.z,g.radius,g.vertical,g.max_speed,g.dwell});
    }out+=']';
    if(training){
        first=true;begin("targets");for(const auto& target:d.targets){next(first);row({double(target.body),target.health,double(target.points)});}out+=']';
    }
    if(rules){out+=",\"rules\":";const auto& r=d.rules;row({double(r.max_components),r.max_mass,r.min_block_integrity,r.gold_seconds,r.silver_seconds});}
    if(d.tanks){
        const auto& setup=*d.tanks;
        begin("tanks");out+=std::to_string(setup.seconds)+(setup.survive?",1,":",0,")+std::to_string(setup.profile);
        for(const auto* points:{&setup.rivals,&setup.patrol,&setup.cover}){
            if(points==&setup.cover&&points->empty())break;
            out+=",[";first=true;
            for(const auto& p:*points){next(first);row({p.x,p.z});}
            out+=']';
        }
        out+=']';
    }
    if(wet){
        first=true;begin("water");for(const auto& w:d.water){next(first);row({w.x_min,w.z_min,w.x_max,w.z_max,w.level});}out+=']';
    }
    if(planted){
        first=true;begin("plants");for(const auto& p:d.plants){next(first);row({double(static_cast<unsigned>(p.kind)),double(p.u),double(p.v),double(p.variant)});}out+=']';
    }
    out+=",\"time_limit\":";domain::write_number(out,d.time_limit);out+='}';
    return out.size()<=json::max_bytes?std::optional<std::string>(std::move(out)):std::nullopt;
}
}
