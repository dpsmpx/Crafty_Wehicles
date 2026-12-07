#pragma once
#include "map_definition.h"
namespace cv::play {
using namespace cv::physics;
struct SandboxObject {
    BodyId id{};
    bool fixed{}; // runtime removal path, including kinematic platforms
    maps::Object definition; // original placement, independent of subsequent simulation
    std::optional<BridgeDesc> bridge{};
};
inline constexpr unsigned sandbox_object_limit=12;
// Bounded canonical decimal tokens; reject empty, signed, padded or oversized input.
inline std::optional<unsigned> sandbox_unsigned(std::string_view token,unsigned lo,unsigned hi){
    if(token.empty()||token.size()>3||(token.size()>1&&token.front()=='0'))return std::nullopt;
    unsigned value=0;
    for(char c:token){
        if(c<'0'||c>'9')return std::nullopt;
        value=value*10+static_cast<unsigned>(c-'0');
    }
    if(value<lo||value>hi)return std::nullopt;
    return value;
}
inline bool sandbox_placement_clear(const World& world,Vec3 center,Vec3 half,Quat rotation={},Vec3 travel={}){
    auto box=make_box(center,half+Vec3{0.25,0.25,0.25},rotation);
    if(!box)return false;
    const auto initial=bounds(*box);
    box->center=box->center+travel;
    const auto area=unite(initial,bounds(*box));
    for(const auto& [id,b]:world.bodies()){(void)id;if(overlaps(area,collider(b).bounds))return false;}
    for(const auto& [id,b]:world.obstacles()){
        const auto path=world.platform_path_bounds(id);
        if(overlaps(area,path.value_or(bounds(b))))return false;
    }
    return true;
}
// Conservative terrain extrema: every vertex of every heightfield cell touched
// by the swept AABB is included, including clamped edge extensions.
inline std::optional<double> sandbox_platform_ground(const Ground& ground,Vec3 center,Vec3 half,Quat rotation,Vec3 travel,bool require_level=true){
    auto box=make_box(center,half,rotation);
    if(!box||!finite(travel)||!ground.valid())return std::nullopt;
    const auto initial=bounds(*box);
    box->center=box->center+travel;
    const auto area=unite(initial,bounds(*box));
    if(!maps::location({area.low.x,0,area.low.z})||!maps::location({area.high.x,0,area.high.z}))return std::nullopt;
    if(!ground.field)return ground.height;
    const auto& f=*ground.field;
    const auto index=[&](double p,double origin,std::size_t n,bool upper){
        const double t=std::clamp((p-origin)/f.spacing(),0.0,static_cast<double>(n-1));
        return static_cast<std::size_t>(upper?std::ceil(t):std::floor(t));
    };
    const auto x0=index(area.low.x,f.x_origin(),f.width(),false),x1=index(area.high.x,f.x_origin(),f.width(),true);
    const auto z0=index(area.low.z,f.z_origin(),f.depth(),false),z1=index(area.high.z,f.z_origin(),f.depth(),true);
    double low=f.heights()[z0*f.width()+x0],high=low;
    for(auto z=z0;z<=z1;++z)for(auto x=x0;x<=x1;++x){
        const auto h=f.heights()[z*f.width()+x];
        low=std::min(low,h);high=std::max(high,h);
    }
    if(require_level&&high-low>0.25)return std::nullopt;
    return ground.height+high;
}

// Shared offline and listen-server placement rules. The caller owns the
// bounded object list, validates the session and grants local authority.
inline std::string sandbox_place(Vehicle& vehicle_,const Ground& ground_,BodyId& sandbox_next_,
    std::vector<SandboxObject>& sandbox_objects_,std::size_t base_bridges,std::string_view payload){
        const auto separator=payload.find(':');
        auto direction=separator==std::string_view::npos?std::string_view("front"):payload.substr(separator+1);
        unsigned distance=10,yaw=0;
        bool relative_rotation=false;
        const auto settings=direction.find(':');
        if(settings!=std::string_view::npos){
            const auto options=direction.substr(settings+1);
            const auto split=options.find(':');
            if(split==std::string_view::npos)return "Invalid placement direction";
            const auto d=sandbox_unsigned(options.substr(0,split),5,30);
            const auto a=sandbox_unsigned(options.substr(split+1),0,345);
            if(!d||!a||*a%15!=0)return "Invalid placement distance or rotation";
            distance=*d;yaw=*a;relative_rotation=true;
            direction=direction.substr(0,settings);
        }
        if(direction!="front"&&direction!="back"&&direction!="left"&&direction!="right"&&
            direction!="front_left"&&direction!="front_right"&&direction!="back_left"&&direction!="back_right")
            return "Invalid placement direction";
        payload=payload.substr(0,separator);
        PropKind kind=PropKind::crate;Vec3 half{0.6,0.6,0.6};double mass=30;bool fixed=false;
        const bool moving=payload=="platform_slide"||payload=="platform_cross"||payload=="platform_lift";
        const bool bridge=payload=="bridge_short"||payload=="bridge_long";
        if(payload=="barrel"){kind=PropKind::barrel;half={0.45,0.7,0.45};mass=35;}
        else if(payload=="container"){kind=PropKind::container;half={1,0.8,1.5};mass=150;}
        else if(payload=="plank"){kind=PropKind::plank;half={0.5,0.15,1.5};mass=20;}
        else if(payload=="platform"||moving){kind=PropKind::platform;half={1.5,0.5,1.5};mass=100;fixed=true;}
        else if(payload!="crate"&&!bridge)return "Invalid sandbox object";
        const auto& world=vehicle_.world();
        if(sandbox_objects_.size()>=sandbox_object_limit||(!fixed&&world.body_count()>=48))return "Sandbox object limit reached";
        const auto& body=vehicle_.body();
        auto forward=rotate(body.pose().rotation,{0,0,1});forward.y=0;
        if(!vehicle_.cab_operational()||!finite(forward)||norm(forward)<1e-6||norm(body.velocity())>0.5||
            norm(body.angular_velocity())>0.3)return "Stop vehicle before placing objects";
        forward=forward/norm(forward);
        const Vec3 right{forward.z,0,-forward.x};
        const double longitudinal=direction.starts_with("front")?1.0:direction.starts_with("back")?-1.0:0.0;
        const double lateral=direction.ends_with("right")?1.0:direction.ends_with("left")?-1.0:0.0;
        const auto offset=forward*longitudinal+right*lateral;
        auto center=body.pose().center+offset*(static_cast<double>(distance)/norm(offset));
        Quat rotation{};
        if(relative_rotation){
            constexpr double pi=3.14159265358979323846;
            const double angle=std::atan2(forward.x,forward.z)+static_cast<double>(yaw)*pi/180.0;
            rotation={std::cos(angle*0.5),0,std::sin(angle*0.5),0};
        }
        if(bridge){
            BridgeDesc d;
            d.segments=payload=="bridge_short"?4u:6u;
            d.width=6;d.segment_mass=180;d.cable_height=2;
            const double span=2.0*d.segments;
            const auto base_count=base_bridges;
            const auto live_count=std::count_if(sandbox_objects_.begin(),sandbox_objects_.end(),[](const SandboxObject& item){return item.bridge.has_value();});
            if(base_count+static_cast<std::size_t>(live_count)>=8||world.body_count()+d.segments>48||
               world.pins().size()+d.segments+1>128||world.ropes().size()+2*(d.segments+1)>256)
                return "Sandbox object limit reached";
            const auto axis=rotate(rotation,{0,0,1}),side=rotate(rotation,{1,0,0});
            d.start=center-axis*(span*0.5);d.end=center+axis*(span*0.5);
            // Equal-height anchored deck; allow a valley between the ends,
            // but never put the deck through a ridge or existing obstruction.
            double low=ground_.sample(d.start).height,high=low;
            for(const auto end:{d.start,d.end})for(double x:{-d.width*0.5,0.0,d.width*0.5}){
                const auto p=end+side*x;
                const double h=ground_.sample(p).height;
                low=std::min(low,h);high=std::max(high,h);
            }
            const auto maximum=sandbox_platform_ground(ground_,center,{d.width*0.5,d.thickness*0.5,span*0.5},rotation,{},false);
            if(!maximum||high-low>0.25||*maximum>high+0.01)return "Bridge needs clear level banks";
            d.start.y=d.end.y=high+0.14;
            center.y=d.start.y+d.cable_height*0.5;
            if(!maps::location(d.start)||!maps::location(d.end)||
               !maps::location(center+Vec3{0,d.cable_height*0.5+d.thickness*0.5,0})||
               !sandbox_placement_clear(world,center,{d.width*0.5,d.cable_height*0.5+d.thickness*0.5,span*0.5},rotation))
                return "Bridge needs clear level banks";
            // Find a contiguous fresh ID range without aliasing old joint slots.
            while(sandbox_next_<=904096-d.segments){
                bool available=true;
                for(unsigned i=0;i<d.segments;++i)if(!world.id_available(sandbox_next_+i)){
                    sandbox_next_+=i+1;available=false;break;
                }
                if(available)break;
            }
            if(sandbox_next_>904096-d.segments)return "Sandbox object limit reached";
            d.first_id=sandbox_next_;
            if(!vehicle_.add_bridge(d))return "Sandbox placement failed";
            sandbox_next_+=d.segments;
            sandbox_objects_.push_back({d.first_id,false,{},d});
            return "Temporary object placed";
        }
        PlatformMotion motion{};
        if(moving){
            if(payload=="platform_lift")motion={{0,2,0},8};
            else motion={rotate(rotation,payload=="platform_slide"?Vec3{0,0,4}:Vec3{4,0,0}),12};
            const auto height=sandbox_platform_ground(ground_,center,half,rotation,motion.travel);
            if(!height)return "Moving platform needs a level clear path";
            center.y=*height+half.y;
            if(!maps::location(center)||!maps::location(center+motion.travel)||
                !sandbox_placement_clear(world,center,half,rotation,motion.travel))
                return "Moving platform needs a level clear path";
        }
        // Sample corners, edge midpoints and center of the actual rotated footprint.
        if(!moving){
        double height=ground_.sample(center).height;
        for(double x:{-half.x,0.0,half.x})for(double z:{-half.z,0.0,half.z}){
            const auto sample=center+rotate(rotation,{x,0,z});
            if(!maps::location({sample.x,0,sample.z}))return "Placement blocked; move vehicle";
            height=std::max(height,ground_.sample(sample).height);
        }
        center.y=height+half.y+(fixed?0.0:0.1);
        if(!maps::location(center)||!sandbox_placement_clear(world,center,half,rotation))return "Placement blocked; move vehicle";
        }
        while(sandbox_next_<904096&&!world.id_available(sandbox_next_))++sandbox_next_;
        if(sandbox_next_>=904096)return "Sandbox object limit reached";
        const auto id=sandbox_next_;
        const bool placed=moving?vehicle_.add_platform({id,kind,center,half,mass,rotation},motion):
            fixed?vehicle_.add_obstacle(id,center,half,rotation):vehicle_.add_prop({id,kind,center,half,mass,rotation});
        if(!placed)return "Sandbox placement failed";
        const maps::Object definition{{id,kind,center,half,mass,rotation},fixed&&!moving,
            moving?std::optional<PlatformMotion>(motion):std::nullopt};
        ++sandbox_next_;sandbox_objects_.push_back({id,fixed,definition});return "Temporary object placed";
}
}
