#pragma once
#include "match_session.h"
namespace cv::play {
inline maps::Definition convoy_yard(){
    maps::Definition d;
    auto& t=d.terrain;t.nx=t.nz=33;t.x=t.z=-32;t.spacing=2;
    t.heights.assign(33*33,0);t.materials.assign(32*32,Surface::asphalt);
    // One ordinary physical crate, shared by every vehicle. The player
    // must use actual equipment; no inventory copy or teleport.
    d.objects={{{1000,PropKind::crate,{-10,1.8,-5},{0.5,0.5,0.5},20,{}},false},
               {{1001,PropKind::barrel,{-5,0.7,12},{0.5,0.7,0.5},35,{}},false},
               {{1002,PropKind::barrel,{-15,0.7,12},{0.5,0.7,0.5},35,{}},false}};
    d.goals={{1000,{-10,0.5,-5},3,3,100,0.1,maps::CargoCondition::attached},
             {1000,{-10,0.5,20},3,3,2,0.25,maps::CargoCondition::attached},
             {1000,{-10,0.5,20},3,1,0.5,1.0,maps::CargoCondition::released}};
    d.time_limit=300;return d;
}
inline maps::Definition convoy_route(){
    auto d=convoy_yard();
    d.objects.push_back({{1003,PropKind::crate,{10,0.5,-5},{0.5,0.5,0.5},30,{}},false});
    for(unsigned z=0;z+1<d.terrain.nz;++z)for(unsigned x=0;x+1<d.terrain.nx;++x){
        const auto wz=d.terrain.z+d.terrain.spacing*z;
        if(wz>=4&&wz<12)d.terrain.materials[z*(d.terrain.nx-1)+x]=Surface::gravel;
        if(wz>=12&&wz<18)d.terrain.materials[z*(d.terrain.nx-1)+x]=Surface::mud;
    }
    d.goals.insert(d.goals.end(),{
        {1003,{10,0.5,-5},3,2,2,0.1,maps::CargoCondition::attached},
        {1003,{10,0.5,22},3,2,2,0.25,maps::CargoCondition::attached},
        {1003,{10,0.5,22},3,1,0.5,1,maps::CargoCondition::released}});
    d.time_limit=600;return d;
}
inline maps::Definition convoy_relay_route(){
    auto d=convoy_yard();
    // One persistent physical cargo: the first tow truck must deliver and
    // release at the exchange pad before the support truck can take over.
    const Vec3 origin{-10,0.5,-5},exchange{-10,0.5,8},destination{10,0.5,22};
    d.goals={{1000,origin,3,3,100,0.1,maps::CargoCondition::attached},
             {1000,exchange,3,3,2,0.25,maps::CargoCondition::attached},
             {1000,exchange,3,1,0.5,1.0,maps::CargoCondition::released},
             {1000,exchange,3,3,2,0.1,maps::CargoCondition::attached},
             {1000,destination,3,3,2,0.25,maps::CargoCondition::attached},
             {1000,destination,3,1,0.5,1.0,maps::CargoCondition::released}};
    d.time_limit=600;d.rules.gold_seconds=180;d.rules.silver_seconds=360;
    return d;
}
inline PlayerId convoy_relay_vehicle(std::size_t completed){return completed<3?2:completed<6?3:0;}
inline maps::Definition convoy_supply_route(){
    auto d=convoy_route();
    // Supply is a separate physical crate. Move the original load back
    // so the first pickup has a clear approach from the tow truck.
    d.objects.front().prop.center={-10,0.5,-12};
    d.goals.front().center={-10,0.5,-12};
    d.objects.push_back({{1004,PropKind::crate,{-10,0.5,-5},{0.5,0.5,0.5},25,{}},false});
    d.goals.insert(d.goals.begin(),{
        {1004,{-10,0.5,-5},3,2,2,0.1,maps::CargoCondition::attached},
        {1004,{0,0.5,12},3,2,2,0.25,maps::CargoCondition::attached},
        {1004,{0,0.5,12},3,1,0.5,1,maps::CargoCondition::released}});
    d.time_limit=900;return d;
}
inline maps::Definition convoy_funded_workshop_yard(){
    auto d=convoy_supply_route();
    // Keep delivered supplies clear of the reconstruction pad and fragments.
    d.goals[1].center=d.goals[2].center={12,0.5,12};
    return d;
}
inline maps::Definition convoy_maintenance_yard(){
    auto d=convoy_yard();d.time_limit=420;
    d.rules.gold_seconds=150;d.rules.silver_seconds=270;
    return d;
}
inline maps::Definition convoy_recovery_yard(){
    auto d=convoy_yard();d.objects.clear();d.goals.clear();
    d.time_limit=420;return d;
}
// A completed physical delivery is credited at most once per run.
struct ConvoySupply {
    bool delivered{};
    static constexpr unsigned reward=75,capacity=100;
    bool observe(std::size_t completed,unsigned& credits){
        if(delivered||completed<3)return false;
        delivered=true;credits=std::min(capacity,credits+reward);return true;
    }
};
// Prefer the current operational cab, otherwise the first available
// cab in deterministic roster order. Zero means no operational cab.
inline PlayerId convoy_control_choice(PlayerId selected,const std::map<PlayerId,bool>& operational){
    auto it=operational.find(selected);
    if(it!=operational.end()&&it->second)return selected;
    for(const auto& [id,alive]:operational)if(alive)return id;
    return 0;
}
class ConvoySession {
    Arena arena_;
    std::optional<maps::Mission> mission_;
    std::optional<VehicleReport> report_;
    core::FixedStep clock_;
    render::Scene scene_storage_;
    render::CaptureScratch capture_storage_;
    PlayerId selected_=1;
    std::set<PlayerId> followers_;
    std::optional<PlayerId> service_order_,staging_order_;
    std::map<PlayerId,Vec3> waypoints_;
    std::map<PlayerId,BotNavigation> navigation_;
    bool route_{},supply_route_{},recovery_{},neutral_rearm_{},maintenance_{},maintenance_complete_{},overhaul_{},funded_repair_{},relay_{};
    static constexpr unsigned overhaul_cost_=80;
    static constexpr PlayerId repair_vehicle_=2;
    BodyId recovery_body_{};
    ConvoySupply supply_;
    unsigned credits_{},services_{},automatic_switches_{};
    std::uint64_t ticks_{};
    static constexpr Vec3 station_{0,1,12},staging_{8,1,26};
    static constexpr PlayerId casualty_=3;
    ConvoySession(Arena arena,const maps::Definition& map,bool route,bool supply):arena_(std::move(arena)),mission_(map),route_(route||supply),supply_route_(supply),credits_(supply?25:route?100:0){}
public:
    render::OrbitCamera camera;
    render::SpringStyle spring_style=render::SpringStyle::simple;
    bool detailed_models=false;
    static constexpr BodyId cargo_id=1000;
    static std::optional<ConvoySession> create(const frame::Design& player,bool route=false,bool supply=false,bool recovery=false,bool maintenance=false,bool overhaul=false,bool fundedRepair=false,bool relay=false){
        if(fundedRepair&&recovery)return std::nullopt;
        if(relay&&(route||supply||recovery||maintenance||overhaul||fundedRepair))return std::nullopt;
        const bool fundedWorkshop=fundedRepair&&overhaul;
        maintenance=maintenance||overhaul||fundedRepair;
        supply=supply||fundedRepair;
        auto map=relay?convoy_relay_route():fundedWorkshop?convoy_funded_workshop_yard():fundedRepair?convoy_supply_route():maintenance?convoy_maintenance_yard():recovery?convoy_recovery_yard():supply?convoy_supply_route():route?convoy_route():convoy_yard();
        auto arena=Arena::create(map);
        auto tow=engineering::preset("tow"),carrier=engineering::preset(fundedWorkshop||relay?"tow":recovery?"rover":"carrier");
        if(!arena||!tow||!carrier||!arena->spawn(1,player,{0,1,-10})||
           !arena->spawn(2,*tow,maintenance&&(!fundedRepair||fundedWorkshop)?station_:Vec3{-10,1,0})||!arena->spawn(3,*carrier,fundedWorkshop?Vec3{-10,1,0}:recovery?Vec3{-10,1,-7}:Vec3{10,1,0}))return std::nullopt;
        if(overhaul){if(!arena->prepare_overhaul_damage(repair_vehicle_))return std::nullopt;}
        else if(maintenance&&!arena->prepare_service_damage(repair_vehicle_))return std::nullopt;
        BodyId recoveryBody=0;
        if(recovery){
            if(!arena->disable_recovery_cab(casualty_))return std::nullopt;
            recoveryBody=arena->recovery_body(casualty_);
            if(!recoveryBody)return std::nullopt;
            const auto start=arena->world().body(recoveryBody)->pose().center;
            map.rules.gold_seconds=120;map.rules.silver_seconds=240;
            // Runtime-only goal references the actual Arena body, not an
            // exported map object. Existing Mission checks rope and speed.
            map.goals={{recoveryBody,start,3,3,2,0.1,maps::CargoCondition::attached},
                       {recoveryBody,station_,4,3,2,0.25,maps::CargoCondition::attached},
                       {recoveryBody,station_,4,3,0.5,1,maps::CargoCondition::released}};
        }
        ConvoySession s(std::move(*arena),map,route||maintenance||relay,supply);
        s.relay_=relay;if(relay)s.selected_=2;
        if(maintenance){s.maintenance_=true;s.overhaul_=overhaul;s.funded_repair_=fundedRepair;s.credits_=fundedWorkshop?5:fundedRepair?0:overhaul?120:60;s.selected_=fundedWorkshop?3:repair_vehicle_;}
        s.recovery_=recovery;s.recovery_body_=recoveryBody;
        s.camera.distance=14;s.camera.pitch=0.48;s.camera.yaw=std::acos(-1.0);return s;
    }
    const Arena& arena()const{return arena_;}
    const Vehicle& vehicle()const{return *arena_.vehicle(selected_);}
    const Ground& ground()const{return arena_.ground();}
    const std::optional<maps::Mission>& mission()const{return mission_;}
    const std::optional<VehicleReport>& report()const{return report_;}
    PlayerId selected()const{return selected_;}
    bool following()const{return std::any_of(followers_.begin(),followers_.end(),[&](PlayerId id){return id!=selected_;});}
    bool following(PlayerId id)const{return id!=selected_&&followers_.contains(id);}
    bool route()const{return route_;}
    bool relay()const{return relay_;}
    PlayerId relay_vehicle()const{return relay_&&mission_->result()==maps::Result::running?convoy_relay_vehicle(mission_->completed()):0;}
    std::string_view relay_attachment_blocker()const{
        if(!relay_)return {};
        const auto* goal=mission_->active_goal();if(!goal)return "Convoy mission finished";
        if(goal->condition==maps::CargoCondition::released)return "Release cargo at relay checkpoint";
        if(selected_!=relay_vehicle())return "Select assigned relay vehicle";
        return {};
    }
    bool maintenance()const{return maintenance_;}
    bool overhaul()const{return overhaul_;}
    unsigned overhaul_price()const{return overhaul_&&maintenance_pending()?overhaul_cost_:0;}
    bool maintenance_pending()const{return maintenance_&&!maintenance_complete_;}
    bool funded_repair()const{return funded_repair_;}
    bool repair_gate()const{return maintenance_pending()&&(!funded_repair_||supplied());}
    double maintenance_damage()const{return maintenance_?arena_.vehicle(repair_vehicle_)->repairable_damage():0;}
    unsigned credits()const{return credits_;}
    unsigned services()const{return services_;}
    bool supply_route()const{return supply_route_;}
    bool recovery()const{return recovery_;}
    BodyId recovery_body()const{return recovery_body_;}
    bool supplied()const{return supply_.delivered;}
    unsigned automatic_switches()const{return automatic_switches_;}
    BodyId active_cargo()const{
        if(repair_gate())return 0;
        const auto* goal=mission_->active_goal();
        return goal?goal->body:0;
    }
    bool carrying(const Vehicle& v)const{
        // Include explicit recovery ropes and any surviving physical equipment
        // attachment, even when it is not the active mission objective.
        for(auto id:v.winch_ids())if(auto w=v.winch_state(id);w&&w->attached)return true;
        for(auto id:v.gripper_ids())if(auto g=v.grip_state(id);g&&(g->attached||g->queued))return true;
        return false;
    }
    std::optional<PlayerId> recovery_custodian(PlayerId casualty)const{
        const auto* v=arena_.vehicle(casualty);if(!v||v->cab_operational())return std::nullopt;
        for(auto body:v->owned_bodies())for(const auto& [id,other]:arena_.vehicles())
            if(id!=casualty&&other.cargo_attached(body))return id;
        return std::nullopt;
    }
    bool towing_casualty(PlayerId id)const{
        for(const auto& [other,v]:arena_.vehicles())if(!v.cab_operational()&&recovery_custodian(other)==id)return true;
        return false;
    }
    std::string recover_vehicle(PlayerId casualty){
        if(!route_||recovery_)return "General recovery is unavailable in this mission";
        if(mission_->result()!=maps::Result::running)return "Convoy mission finished";
        const auto* target=arena_.vehicle(casualty);
        if(casualty==selected_||!target||target->cab_operational()||!vehicle().cab_operational())return "Select a disabled vehicle";
        if(recovery_custodian(casualty))return "Disabled vehicle already attached";
        if(carrying(vehicle()))return "Release cargo before recovery";
        const auto winches=vehicle().winch_ids();
        if(winches.empty())return "Recovery requires a working winch";
        for(auto part:winches)if(arena_.recovery_attach(selected_,part,casualty))return "Disabled vehicle attached";
        return "No reachable disabled vehicle";
    }
    std::uint64_t ticks()const{return ticks_;}
    std::optional<PlayerId> cargo_owner(BodyId cargo)const{
        if(!cargo)return std::nullopt;
        for(const auto& [id,v]:arena_.vehicles())if(v.cargo_attached(cargo))return id;
        return std::nullopt;
    }
    std::optional<PlayerId> cargo_owner()const{return cargo_owner(active_cargo());}
    std::optional<PlayerId> service_order()const{return service_order_;}
    std::optional<PlayerId> staging_order()const{return staging_order_;}
    static bool stopped_at(const Vehicle& v,Vec3 target,double radius){
        const auto d=v.body().pose().center-target;
        return std::hypot(d.x,d.z)<=radius&&std::abs(d.y)<=3&&norm(v.body().velocity())<=0.5&&norm(v.body().angular_velocity())<=0.3;
    }
    bool service_pad_close(const Vehicle& v)const{
        const auto d=v.body().pose().center-station_;
        return std::hypot(d.x,d.z)<=2.5&&std::abs(d.y)<=3;
    }
    bool service_waiting()const{
        if(!service_order_||!staging_order_)return false;
        const auto* v=arena_.vehicle(*staging_order_);
        if(!v)return false;
        // A staged vehicle must clear the approach before a second dispatch
        // moves. Use the actual chassis pose, not a timer or predicted arrival.
        const auto d=v->body().pose().center-station_;
        return std::hypot(d.x,d.z)<8.0&&std::abs(d.y)<=3;
    }
    bool service_arrived(PlayerId id)const{
        const auto* v=arena_.vehicle(id);
        return service_order_==id&&v&&!service_waiting()&&stopped_at(*v,station_,2.5);
    }
    std::optional<Vec3> waypoint(PlayerId id)const{
        const auto it=waypoints_.find(id);
        return it==waypoints_.end()?std::nullopt:std::optional<Vec3>(it->second);
    }
    bool order_waypoint(PlayerId id,int x,int z){
        const auto* v=arena_.vehicle(id);
        if(mission_->result()!=maps::Result::running||id==selected_||!v||!v->cab_operational()||
           carrying(*v)||x< -28||x>28||z< -28||z>28)return false;
        Vec3 destination{double(x),1,double(z)};
        // Reserve separation from other orders and the shared service area.
        if(route_&&(std::hypot(destination.x-station_.x,destination.z-station_.z)<6||
                   std::hypot(destination.x-staging_.x,destination.z-staging_.z)<6))return false;
        for(const auto& [other,target]:waypoints_)if(other!=id&&
            std::hypot(destination.x-target.x,destination.z-target.z)<6)return false;
        if(service_order_==id)service_order_.reset();
        if(staging_order_==id)staging_order_.reset();
        followers_.erase(id);navigation_.erase(id);waypoints_[id]=destination;return true;
    }
    void validate_waypoints(){
        for(auto it=waypoints_.begin();it!=waypoints_.end();){
            const auto* v=arena_.vehicle(it->first);
            if(mission_->result()!=maps::Result::running||it->first==selected_||!v||!v->cab_operational()||carrying(*v)){
                navigation_.erase(it->first);it=waypoints_.erase(it);
            }else ++it;
        }
    }
    bool order_service(PlayerId id){
        const auto* v=arena_.vehicle(id);
        if(!route_||mission_->result()!=maps::Result::running||id==selected_||!v||!v->cab_operational()||carrying(*v))return false;
        // Serialize dispatches to the shared pad; do not silently replace an order.
        if(service_order_)return *service_order_==id;
        if(staging_order_==id)staging_order_.reset();
        followers_.erase(id);waypoints_.erase(id);navigation_.erase(id);service_order_=id;return true;
    }
    bool order_staging(){
        if(!route_||mission_->result()!=maps::Result::running||!service_order_||staging_order_)return false;
        const auto id=*service_order_;const auto* v=arena_.vehicle(id);
        if(!v||!v->cab_operational()||carrying(*v)||!service_arrived(id)||(maintenance_pending()&&id==repair_vehicle_))return false;
        service_order_.reset();navigation_.erase(id);staging_order_=id;return true;
    }
    bool order(PlayerId id,bool follow){
        if(id==selected_||!arena_.vehicle(id)||!arena_.vehicle(id)->cab_operational())return false;
        if(service_order_==id){service_order_.reset();navigation_.erase(id);}
        if(staging_order_==id){staging_order_.reset();navigation_.erase(id);}
        if(waypoints_.erase(id))navigation_.erase(id);
        if(follow)followers_.insert(id);else{followers_.erase(id);navigation_.erase(id);}
        return true;
    }
    bool select(PlayerId id){
        const auto* v=arena_.vehicle(id);
        if(!v||!v->cab_operational())return false;
        selected_=id;followers_.erase(id);waypoints_.erase(id);if(service_order_==id)service_order_.reset();if(staging_order_==id)staging_order_.reset();navigation_.clear();report_.reset();return true;
    }
    // Component service uses the same physical station and mission gates as
    // bulk service. The explicit vehicle and part IDs bind each confirmation.
    std::string_view component_service_blocker(PlayerId id)const{
        const auto* v=arena_.vehicle(id);
        if(!route_)return "Service mode not enabled";
        if(mission_->result()!=maps::Result::running)return "Convoy mission finished";
        if(funded_repair_&&!supplied())return "Deliver supplies first";
        if(maintenance_pending()&&id!=repair_vehicle_)return "Select the damaged tow truck first";
        if(overhaul_&&maintenance_pending())return "Use workshop overhaul for destroyed parts";
        if(!v||!v->cab_operational())return "Vehicle unavailable";
        if(id!=selected_&&!service_arrived(id))return "Wait for dispatched vehicle at service pad";
        if(!stopped_at(*v,station_,4.0))return "Stop on the green service pad with damaged attached parts";
        if(carrying(*v))return "Release cargo before service";
        if(!credits_)return "No service credits";
        return {};
    }
    std::string purchase_component(PlayerId id,PartId part,unsigned max_charge){
        if(const auto reason=component_service_blocker(id);!reason.empty())return std::string(reason);
        const auto* target=arena_.vehicle(id);
        const auto points=target->repairable_damage(part);
        if(!part||points<=1e-8)return "Component cannot be repaired";
        const auto cost=static_cast<unsigned>(std::ceil(std::min({points,25.0,double(credits_)})));
        if(cost>max_charge)return "Repair quote changed; request another quote";
        const auto restored=arena_.service(id,station_,std::min({25.0,double(credits_),double(max_charge)}),part);
        if(restored<=0)return "Component cannot be repaired";
        credits_-=std::min(credits_,static_cast<unsigned>(std::ceil(restored)));++services_;
        if(maintenance_pending()&&id==repair_vehicle_&&target->block_integrity()>=1-1e-8&&maintenance_damage()<1e-6){
            maintenance_complete_=true;return "Tow truck repaired; freight objective unlocked";
        }
        return "Component repaired";
    }
    // Workshop purchases name the actual target rather than following a changed
    // dispatch or cab selection after a confirmation dialog was opened.
    std::string_view workshop_blocker(PlayerId id)const{
        const auto* v=arena_.vehicle(id);
        if(!route_)return "Service mode not enabled";
        if(mission_->result()!=maps::Result::running)return "Convoy mission finished";
        if(funded_repair_&&!supplied())return "Deliver supplies first";
        if(maintenance_pending()&&(!overhaul_||id!=repair_vehicle_))return "Complete required repair first";
        if(!v)return "Vehicle unavailable";
        const bool disabled=!v->cab_operational();
        if(disabled){
            // Never replace a runtime recovery objective body, or resurrect
            // a convoy when no operational operator remains.
            if(recovery_||!vehicle().cab_operational())return "Vehicle unavailable";
        }else if(id!=selected_&&!service_arrived(id))return "Wait for dispatched vehicle at service pad";
        if(v->damage().destroyed().empty())return "No destroyed parts to rebuild";
        for(const auto& part:v->design().parts)if(domain::find_spec(part.kind)->has(domain::Flag::weapon))return "Workshop is for civilian vehicles only";
        if(carrying(*v))return "Release cargo before service";
        if(credits_<overhaul_cost_)return "No service credits";
        if(!arena_.workshop_ready(id,station_,disabled))return "Stop all damaged parts on a clear workshop pad";
        return {};
    }
    std::string purchase_workshop(PlayerId id){
        if(const auto reason=workshop_blocker(id);!reason.empty())return std::string(reason);
        if(!arena_.workshop_overhaul(id,station_,true))return "Stop all damaged parts on a clear workshop pad";
        credits_-=overhaul_cost_;++services_;
        const bool required=maintenance_pending()&&id==repair_vehicle_;
        if(required)maintenance_complete_=true;
        // Retain a dispatched rebuilt vehicle at the pad for staging, and
        // preserve other assignments. Only a reconstructed manual cab rearms.
        navigation_.clear();report_.reset();followers_.erase(id);waypoints_.erase(id);if(id==selected_)neutral_rearm_=true;
        return required?"Workshop overhaul complete; freight objective unlocked":"Vehicle reconstruction complete";
    }
#ifdef CV_NETWORK_TEST_HOOKS
    bool test_workshop_damage_at_pad(PlayerId id){
        return arena_.test_place(id,station_)&&arena_.prepare_overhaul_damage(id);
    }
    bool test_workshop_disable(PlayerId id,Vec3 at){
        return arena_.test_place(id,at)&&arena_.disable_recovery_cab(id);
    }
    bool test_recovery_place(PlayerId id,Vec3 at){return arena_.test_place(id,at);}
#endif
    void resume(){clock_.reset_phase();}
    bool tick(DriverInput human,diagnostics::WorldTickMetrics* metrics=nullptr){
        if(!std::isfinite(human.throttle)||!std::isfinite(human.steer)||std::abs(human.throttle)>1||std::abs(human.steer)>1)return false;
        if(!vehicle().cab_operational()){
            std::map<PlayerId,bool> operational;
            for(const auto& [id,v]:arena_.vehicles())operational.emplace(id,v.cab_operational());
            const auto next=convoy_control_choice(selected_,operational);
            if(next&&next!=selected_&&select(next)){
                ++automatic_switches_;followers_.clear();service_order_.reset();staging_order_.reset();waypoints_.clear();neutral_rearm_=true;
            }
        }
        // Never apply held driving input to a newly selected emergency cab.
        if(neutral_rearm_){
            if(std::abs(human.throttle)<0.05&&std::abs(human.steer)<0.05)neutral_rearm_=false;
            human={0,0,true};
        }
        const auto validate_order=[&](auto& order){
            if(!order)return;
            const auto* assigned=arena_.vehicle(*order);
            if(mission_->result()!=maps::Result::running||!assigned||!assigned->cab_operational()||carrying(*assigned)){
                navigation_.erase(*order);order.reset();
            }
        };
        validate_order(service_order_);validate_order(staging_order_);validate_waypoints();
        std::map<PlayerId,DriverInput> inputs;
        const auto& leader=vehicle().body();
        auto heading=rotate(leader.pose().rotation,{0,0,1});heading.y=0;
        if(norm(heading)<1e-6)heading={0,0,1};else heading=heading/norm(heading);
        for(const auto& [id,v]:arena_.vehicles()){
            DriverInput input{0,0,true};
            if(v.cab_operational()){
                if(id==selected_)input=human;
                else if(service_order_==id&&service_waiting())navigation_.erase(id);
                else if(service_order_==id||staging_order_==id||waypoints_.contains(id)){
                    const auto destination=service_order_==id?station_:staging_order_==id?staging_:waypoints_.at(id);
                    const auto delta=v.body().pose().center-destination;
                    if(std::hypot(delta.x,delta.z)>2.5||std::abs(delta.y)>3){
                        auto& nav=navigation_[id];
                        const auto next=nav.update(arena_,v,destination,ticks_);
                        if(nav.recover(arena_,v,destination,ticks_,2.5))input={-0.25,0,false};
                        else if(next)input=bot_drive(v,*next,nav.detour()?0.8:2.5);
                        if(norm(v.body().velocity())>3)input={0,0,true};
                    }else navigation_.erase(id);
                }
                else if(following(id)){
                    // Distinct stable lanes for every leader choice. A vehicle
                    // carrying any mission cargo always waits for manual control.
                    if(!carrying(v)){
                        const auto offset=Vec3{heading.z,0,-heading.x}*(id<selected_?-5.0:5.0);
                        const auto distance=8.0+4.0*std::abs(int(id)-int(selected_)-1);
                        auto& nav=navigation_[id];
                        const auto destination=leader.pose().center-heading*distance+offset;
                        const auto next=nav.update(arena_,v,destination,ticks_);
                        if(nav.recover(arena_,v,destination,ticks_,3))input={-0.35,0,false};
                        else if(next)input=bot_drive(v,*next,nav.detour()?0.8:3.0);
                        if(norm(v.body().velocity())>5)input={0,0,true};
                    }else navigation_.erase(id);
                }
            }else navigation_.erase(id);
            inputs.emplace(id,input);
        }
        auto r=arena_.step(inputs);if(!r)return false;
        if(metrics)metrics->observe(r->world);
        ++ticks_;
        report_=std::move(r->vehicles.at(selected_));report_->world=std::move(r->world);
        // Use the physical custodian for attached goals. Release checks
        // all world constraints through cargo_free, not the selected cab.
        const Vehicle* responsible=&vehicle();
        if(auto owner=cargo_owner())responsible=arena_.vehicle(*owner);
        else if(!responsible->cab_operational())for(const auto& [id,v]:arena_.vehicles()){
            (void)id;if(v.cab_operational()){responsible=&v;break;}
        }
        if(repair_gate())responsible=arena_.vehicle(repair_vehicle_);
        if(const auto assigned=relay_vehicle())responsible=arena_.vehicle(assigned);
        mission_->tick(*responsible,1.0/120,!repair_gate());
        if(supply_route_)supply_.observe(mission_->completed(),credits_);
        validate_order(service_order_);validate_order(staging_order_);validate_waypoints();
        return true;
    }
    std::optional<std::string> career_record()const{
        auto row=mission_->career_record();if(!row)return std::nullopt;
        if(!row->starts_with("FREIGHT\t"))return std::nullopt;
        row->replace(0,7,"CONVOY");
        // Stable scenario-version identities, not transient runtime body IDs.
        const char* key=relay_?"convoy_relay_0000000000000001":funded_repair_&&overhaul_?"convoy_funded_workshop_0000000000000001":funded_repair_?"convoy_funded_repair_0000000000000001":overhaul_?"convoy_overhaul_0000000000000001":maintenance_?"convoy_maintenance_0000000000000001":recovery_?"convoy_recovery_0000000000000001":
            supply_route_?"convoy_supply_0000000000000001":
            route_?"convoy_route_0000000000000001":"convoy_peaceful_0000000000000001";
        return *row+"\t"+key;
    }
    std::string command(std::string_view action,std::string_view payload={}){
        if(action=="convoy_select"){
            json::Value value;int id=0;
            if(!json::Parser(payload).parse(value)||!domain::integer(&value,1,3,id)||!select(static_cast<PlayerId>(id)))return "Vehicle unavailable";
            return "Controlling vehicle "+std::to_string(id);
        }
        if(action=="convoy_follow"){
            for(const auto& [id,v]:arena_.vehicles()){(void)v;order(id,true);}
            return "Unselected vehicles follow";
        }
        if(action=="convoy_hold"){followers_.clear();service_order_.reset();staging_order_.reset();waypoints_.clear();navigation_.clear();return "Unselected vehicles hold";}
        if(action=="convoy_workshop_quote"||action=="convoy_workshop_purchase"){
            json::Value value;int raw=0;
            if(!json::Parser(payload).parse(value)||!domain::integer(&value,1,3,raw))return "Vehicle unavailable";
            const auto id=static_cast<PlayerId>(raw);
            if(action=="convoy_workshop_purchase")return purchase_workshop(id);
            auto reason=workshop_blocker(id);
            if(reason.empty()&&!arena_.workshop_can_rebuild(id,station_,true))reason="Workshop pad obstructed";
            const auto* v=arena_.vehicle(id);
            return "CONVOY WORKSHOP\n"+std::to_string(id)+"\t"+std::to_string(v?v->damage().destroyed().size():0)+"\t"+std::to_string(reason.empty()?overhaul_cost_:0)+"\t"+std::string(reason.empty()?std::string_view("Ready"):reason);
        }
        if(action=="convoy_recover_vehicle"){
            json::Value value;int id=0;
            if(!json::Parser(payload).parse(value)||!domain::integer(&value,1,3,id))return "Vehicle unavailable";
            return recover_vehicle(static_cast<PlayerId>(id));
        }
        if(action=="convoy_component_list"){
            json::Value value;int raw=0;
            if(!json::Parser(payload).parse(value)||!domain::integer(&value,1,3,raw))return "Vehicle unavailable";
            const auto id=static_cast<PlayerId>(raw);
            if(const auto reason=component_service_blocker(id);!reason.empty())return std::string(reason);
            const auto* v=arena_.vehicle(id);std::string out="CONVOY COMPONENTS\n"+std::to_string(id);
            for(const auto& p:v->design().parts){
                const auto points=v->repairable_damage(p.id);if(points<=1e-8)continue;
                const auto price=static_cast<unsigned>(std::ceil(std::min({points,25.0,double(credits_)})));
                out+="\n"+std::to_string(p.id)+"\t"+p.kind+"\t"+std::to_string(static_cast<unsigned>(std::ceil(points)))+"\t"+std::to_string(price);
            }
            return out=="CONVOY COMPONENTS\n"+std::to_string(id)?"No repairable components":out;
        }
        if(action=="convoy_component_purchase"){
            // Fixed numeric tuple; reject extra fields, fractional values and zero cost.
            json::Value value;int id=0,part=0,maxCharge=0;
            if(!json::Parser(payload).parse(value))return "Vehicle unavailable";
            const auto* a=value.as<json::Value::Array>();
            if(!a||a->size()!=3||!domain::integer(&(*a)[0],1,3,id)||!domain::integer(&(*a)[1],1,100000000,part)||!domain::integer(&(*a)[2],1,25,maxCharge))return "Vehicle unavailable";
            return purchase_component(static_cast<PlayerId>(id),static_cast<PartId>(part),static_cast<unsigned>(maxCharge));
        }
        if(action=="convoy_stage_order")return order_staging()?"Vehicle ordered to staging area":"Staging dispatch unavailable";
        if(action=="convoy_service_quote"){
            const auto id=service_order_.value_or(selected_);const auto* v=arena_.vehicle(id);
            const auto damage=v->repairable_damage();
            const auto price=static_cast<unsigned>(std::ceil(std::min({damage,25.0,double(credits_)})));
            const bool arrived=service_order_?service_arrived(id):stopped_at(*v,station_,4.0);
            const bool ready=route_&&mission_->result()==maps::Result::running&&v->cab_operational()&&arrived&&!carrying(*v)&&price>0&&(!funded_repair_||supplied())&&(!maintenance_pending()||(!overhaul_&&id==repair_vehicle_));
            return "CONVOY SERVICE\n"+std::to_string(id)+"\t"+std::to_string(static_cast<unsigned>(std::ceil(damage)))+"\t"+std::to_string(ready?price:0)+"\t"+(ready?"Ready":"Unavailable");
        }
        if(action=="convoy_waypoint"){
            json::Value value;int id=0,x=0,z=0;
            if(!json::Parser(payload).parse(value))return "Waypoint order unavailable";
            const auto* a=value.as<json::Value::Array>();
            if(!a||a->size()!=3||!domain::integer(&(*a)[0],1,3,id)||
               !domain::integer(&(*a)[1],-28,28,x)||!domain::integer(&(*a)[2],-28,28,z))
                return "Waypoint order unavailable";
            return order_waypoint(static_cast<PlayerId>(id),x,z)?"Vehicle ordered to waypoint":"Waypoint order unavailable";
        }
        if(action=="convoy_service_order"){
            json::Value value;int id=0;
            if(!json::Parser(payload).parse(value)||!domain::integer(&value,1,3,id))return "Vehicle unavailable";
            return order_service(static_cast<PlayerId>(id))?"Vehicle ordered to service pad":"Service dispatch unavailable";
        }
        if(action=="convoy_follow_one"||action=="convoy_hold_one"){
            json::Value value;int id=0;
            if(!json::Parser(payload).parse(value)||!domain::integer(&value,1,3,id)||!order(static_cast<PlayerId>(id),action=="convoy_follow_one"))
                return "Vehicle unavailable";
            return action=="convoy_follow_one"?"Vehicle follows":"Vehicle holds";
        }
        if(action=="convoy_status"){
            std::string out="CONVOY STATUS\n";
            for(const auto& [id,v]:arena_.vehicles()){
                const char* state=!v.cab_operational()?(recovery_custodian(id)?"Under tow":"Disabled"):towing_casualty(id)?"Recovery tow":id==selected_?"Manual":carrying(v)?"Cargo hold":service_order_==id?(service_waiting()?"Waiting for clear service pad":service_arrived(id)?"At service pad":"To service pad"):staging_order_==id?(stopped_at(v,staging_,2.5)?"At staging area":"To staging area"):waypoints_.contains(id)?(stopped_at(v,waypoints_.at(id),2.5)?"At waypoint":"To waypoint"):following(id)?"Follow":"Hold";
                out+=std::to_string(id)+"\t"+state;
                if(const auto target=waypoint(id))out+="\t"+std::to_string(static_cast<int>(target->x))+"\t"+std::to_string(static_cast<int>(target->z));
                out+="\n";
            }
            out+=std::to_string(active_cargo())+"\t"+std::to_string(cargo_owner().value_or(0))+"\t"+std::to_string(credits_)+"\t"+std::to_string(services_)+"\t"+(supply_route_?(supplied()?"Delivered":"Pending"):"N/A")+"\t"+std::to_string(automatic_switches_);
            if(maintenance_)out+="\t"+std::string(maintenance_pending()?(funded_repair_&&!supplied()?"Deliver supplies first":overhaul_?"Overhaul required":"Pending"):"Repaired")+"\t"+std::to_string(static_cast<unsigned>(std::ceil(maintenance_damage()-1e-8)));
            if(overhaul_)out+="\t"+std::to_string(overhaul_price());
            if(relay_)out+="\t"+std::to_string(relay_vehicle());
            return out;
        }
        if(action=="convoy_overhaul"||action=="convoy_remote_overhaul"){
            const bool remote=action=="convoy_remote_overhaul";
            if(!overhaul_||!maintenance_pending())return "No workshop overhaul required";
            if(mission_->result()!=maps::Result::running)return "Convoy mission finished";
            if(funded_repair_&&!supplied())return "Deliver supplies first";
            if(remote&&(!service_order_||!service_arrived(*service_order_)))return "Wait for dispatched vehicle at service pad";
            const auto id=remote?*service_order_:selected_;
            if(id!=repair_vehicle_)return "Select the damaged tow truck first";
            return purchase_workshop(id);
        }
        if(action=="match_service"||action=="convoy_remote_service"){
            const bool remote=action=="convoy_remote_service";
            if(remote&&(!service_order_||!service_arrived(*service_order_)))return "Wait for dispatched vehicle at service pad";
            const auto id=remote?*service_order_:selected_;const auto& target=*arena_.vehicle(id);
            if(!route_)return "Service mode not enabled";
            if(mission_->result()!=maps::Result::running)return "Convoy mission finished";
            if(funded_repair_&&!supplied())return "Deliver supplies first";
            if(maintenance_pending()&&id!=repair_vehicle_)return "Select the damaged tow truck first";
            if(overhaul_&&maintenance_pending())return "Use workshop overhaul for destroyed parts";
            if(!credits_)return "No service credits";
            if(carrying(target))return "Release cargo before service";
            const auto restored=arena_.service(id,station_,std::min(25.0,double(credits_)));
            if(restored<=0)return "Stop on the green service pad with damaged attached parts";
            credits_-=std::min(credits_,static_cast<unsigned>(std::ceil(restored)));++services_;
            if(maintenance_pending()&&id==repair_vehicle_&&target.block_integrity()>=1-1e-8&&maintenance_damage()<1e-6){
                maintenance_complete_=true;
                return "Tow truck repaired; freight objective unlocked";
            }
            return "Service completed; credits "+std::to_string(credits_);
        }
        if(action=="equipment_list"){
            std::string out="EQUIPMENT\n";
            for(auto id:vehicle().winch_ids())out+=std::to_string(id)+"\twinch\n";
            for(auto id:vehicle().gripper_ids())out+=std::to_string(id)+"\tgripper\n";
            for(const auto& m:vehicle().mechanism_states())out+=std::to_string(m.part)+"\t"+(m.kind==JointKind::hinge?"servo":"piston")+"\n";
            return out;
        }
        if(action=="shift_up"||action=="shift_down")return arena_.shift(selected_,action=="shift_up"?1:-1)?"Gear shifted":"Shift unavailable";
        json::Value value;int id=0;
        if(!json::Parser(payload).parse(value)||!domain::integer(&value,1,100000000,id))return "Choose convoy equipment in TOOLS";
        const auto part=static_cast<PartId>(id);
        if(action=="winch_attach"){
            if(const auto reason=relay_attachment_blocker();!reason.empty())return std::string(reason);
            if(repair_gate())return "Repair the tow truck before loading cargo";
            if(recovery_)return active_cargo()&&active_cargo()==arena_.recovery_body(casualty_)&&arena_.recovery_attach(selected_,part,casualty_)?"Disabled vehicle attached":"No reachable disabled vehicle";
            return active_cargo()&&arena_.winch_attach(selected_,part,active_cargo())?"Cargo attached":"No reachable free cargo";
        }
        if(action=="winch_release")return arena_.winch_release(selected_,part)?"Cargo released":"No attached cargo";
        if(action=="winch_in"||action=="winch_out"||action=="winch_stop"){
            const auto state=vehicle().winch_state(part);
            if(!state||!state->attached)return "Attach cargo first";
            const auto target=action=="winch_stop"?state->length:state->target+(action=="winch_in"?-1:1);
            return arena_.winch_target(selected_,part,std::clamp(target,0.6,8.0))?"Winch target updated":"Unavailable";
        }
        if(action=="grip_close"){if(const auto reason=relay_attachment_blocker();!reason.empty())return std::string(reason);if(repair_gate())return "Repair the tow truck before loading cargo";if(recovery_)return "Use winch for vehicle recovery";return active_cargo()&&arena_.grip_close(selected_,part,active_cargo())?"Grip requested":"No reachable free cargo";}
        if(action=="grip_open")return arena_.grip_open(selected_,part)?"Grip released":"No manual grip";
        if(action=="mechanism_hold")return arena_.mechanism_hold(selected_,part)?"Position held":"Unavailable";
        if(action=="mechanism_min"||action=="mechanism_mid"||action=="mechanism_max"){
            const double fraction=action=="mechanism_min"?0:action=="mechanism_mid"?0.5:1;
            return arena_.mechanism_fraction(selected_,part,fraction)?"Target updated":"Unavailable";
        }
        return "Unavailable in peaceful convoy";
    }
    std::optional<Frame> advance(std::chrono::nanoseconds elapsed,DriverInput input,bool record_scene=false,render::Batches* reuse=nullptr){
        const auto before=clock_.dropped_ticks();const auto n=clock_.advance(elapsed);
        AudioFrame audio;
        diagnostics::WorldTickMetrics world_metrics;
        for(unsigned i=0;i<n;++i){
            const auto prior=mission_->result();const auto goals=mission_->completed();
            if(!tick(input,&world_metrics))return std::nullopt;
            if(report_)audio.observe(report_->motor_force,report_->speed,report_->pulse_activations>0,report_->damage_events>0);
            audio.objective(static_cast<unsigned>(goals),static_cast<unsigned>(mission_->completed()),prior==maps::Result::running&&mission_->result()!=maps::Result::running,mission_->result()==maps::Result::success);
        }
        const auto alpha=clock_.alpha();
        camera.target=render::interpolated(vehicle().body(),alpha).center+Vec3{0,0.6,0};
        auto& scene=scene_storage_;
        render::capture_into(scene,arena_,alpha,&capture_storage_);
        for(auto& inst:scene.instances)if(inst.key.player&&inst.key.player!=selected_)inst.color=inst.color*0.65+Vec3{0.12,0.25,0.35};
        // Optional caller-owned storage is transferred into this owned frame.
        // Existing callers without a reuse buffer retain value semantics.
        auto batches=reuse?std::move(*reuse):render::Batches{};
        render::scene_batches_into(batches,scene,spring_style,detailed_models);
        if(route_||recovery_){
            const Vec3 p{station_.x,ground().sample(station_).height+0.07,station_.z};
            for(unsigned k=0;k<24;++k){
                const double a=2*std::acos(-1.0)*k/24,b=2*std::acos(-1.0)*(k+1)/24;
                render::append_link(batches,p+Vec3{4*std::cos(a),0,4*std::sin(a)},p+Vec3{4*std::cos(b),0,4*std::sin(b)},0.06,{0.15,0.85,0.4});
            }
        }
        if(route_&&!recovery_)for(const auto& [id,v]:arena_.vehicles())if(!v.cab_operational()){
            const auto body=arena_.world().body(arena_.recovery_body(id));if(!body)continue;
            const auto center=render::interpolated(*body,alpha).center;
            const Vec3 p{center.x,ground().sample(center).height+0.09,center.z};
            const Vec3 color=recovery_custodian(id)?Vec3{0.25,0.65,0.95}:Vec3{0.95,0.55,0.12};
            for(unsigned k=0;k<16;++k){
                const double a=2*std::acos(-1.0)*k/16,b=2*std::acos(-1.0)*(k+1)/16;
                render::append_link(batches,p+Vec3{3*std::cos(a),0,3*std::sin(a)},p+Vec3{3*std::cos(b),0,3*std::sin(b)},0.06,color);
            }
        }
        for(const auto& [id,target]:waypoints_){
            const Vec3 p{target.x,ground().sample(target).height+0.08,target.z};
            const double radius=2.5;
            const Vec3 color=id==2?Vec3{0.95,0.65,0.15}:Vec3{0.65,0.4,0.95};
            const std::array<Vec3,4> corners{p+Vec3{-radius,0,-radius},p+Vec3{radius,0,-radius},p+Vec3{radius,0,radius},p+Vec3{-radius,0,radius}};
            for(unsigned k=0;k<4;++k)render::append_link(batches,corners[k],corners[(k+1)%4],0.06,color);
        }
        if(staging_order_){
            const Vec3 p{staging_.x,ground().sample(staging_).height+0.07,staging_.z};
            const std::array<Vec3,4> corners{p+Vec3{-2.5,0,-2.5},p+Vec3{2.5,0,-2.5},p+Vec3{2.5,0,2.5},p+Vec3{-2.5,0,2.5}};
            for(unsigned k=0;k<4;++k)render::append_link(batches,corners[k],corners[(k+1)%4],0.06,{0.2,0.6,0.95});
        }
        if(!repair_gate())if(const auto* goal=mission_->active_goal()){
            const Vec3 p{goal->center.x,ground().sample(goal->center).height+0.07,goal->center.z};
            const double r=goal->radius;
            const std::array<Vec3,4> corners{p+Vec3{-r,0,-r},p+Vec3{r,0,-r},p+Vec3{r,0,r},p+Vec3{-r,0,r}};
            for(unsigned k=0;k<4;++k)render::append_link(batches,corners[k],corners[(k+1)%4],0.04,{0.25,0.85,0.35});
        }
        return Frame{n,static_cast<unsigned>(std::min<std::uint64_t>(clock_.dropped_ticks()-before,UINT32_MAX)),alpha,std::move(batches),audio,record_scene?std::optional<render::Scene>(std::move(scene)):std::nullopt,world_metrics};
    }
};
}
