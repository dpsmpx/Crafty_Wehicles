#pragma once
#include "play_session.h"
#include "arena_scene.h"
#include "engineering_presets.h"
#include "bot_combat.h"
#include "tank_training.h"
#include "turret_control.h"
#include "highland_arena.h"
#include "net_protocol.h"
#include "render_match_markers.h"
#include "render_battle_map.h"
namespace cv::play {
using namespace cv::physics;
enum class MatchMode {duel,teams,service_duel,patrol,freight,free_for_all,capture,resource_duel,race_sprint,race_slalom,race_mixed,race_circuit};
enum class MatchResult {running,win,loss,draw};
struct MatchStats {
    std::uint64_t ticks{},activations{},contacts{},damage_received{};
    unsigned friendly_alive{},enemy_alive{};
    MatchResult result=MatchResult::running;
    unsigned credits{},service_actions{};
    double restored{};
};
inline MatchResult match_result(unsigned friendly,unsigned enemy,bool timeout){
    if(friendly==0&&enemy==0)return MatchResult::draw;
    if(enemy==0)return MatchResult::win;
    if(friendly==0)return MatchResult::loss;
    if(!timeout)return MatchResult::running;
    if(friendly==enemy)return MatchResult::draw;
    return friendly>enemy?MatchResult::win:MatchResult::loss;
}
// No shared team victory or life-count tiebreak in free-for-all.
// Survive as the last active car; a deadline with several survivors draws.
inline MatchResult free_match_result(bool player_alive,unsigned rivals,bool timeout){
    if(!player_alive)return rivals?MatchResult::loss:MatchResult::draw;
    if(!rivals)return MatchResult::win;
    return timeout?MatchResult::draw:MatchResult::running;
}
inline bool race_match(MatchMode mode){return mode==MatchMode::race_sprint||mode==MatchMode::race_slalom||mode==MatchMode::race_mixed||mode==MatchMode::race_circuit;}
inline net::Competition race_competition(MatchMode mode){return mode==MatchMode::race_sprint?net::Competition::race:net::Competition::slalom;}
inline const char* race_id(MatchMode mode){return mode==MatchMode::race_sprint?"sprint":mode==MatchMode::race_slalom?"slalom":mode==MatchMode::race_mixed?"mixed":"circuit";}
inline MatchResult offline_race_result(const net::MatchMember& a,const net::MatchMember& b,std::uint64_t elapsed,std::uint64_t limit){
    switch(net::race_outcome(a,b,elapsed,limit)){
        case net::MatchPhase::first_wins:return MatchResult::win;
        case net::MatchPhase::second_wins:return MatchResult::loss;
        case net::MatchPhase::draw:return MatchResult::draw;
        default:return MatchResult::running;
    }
}
// Aim beyond the next gate, returning behind it first if a crossing was missed.
inline Vec3 race_bot_goal(net::Competition mode,unsigned progress,Vec3 center){
    if(progress>=net::gate_count(mode))return center;
    const auto gate=net::race_gate(mode,progress);
    if(center.z>=gate.z)return {gate.x,1,gate.z-4};
    return {gate.x,1,gate.z+3};
}
// A missed gate requires a full approach from behind, not an immediate
// target flip at the plane. Reset the retry phase only on progress or retreat.
struct RaceBotRoute {
    unsigned progress{};
    bool retry{};
    Vec3 goal(net::Competition mode,unsigned completed,Vec3 center){
        if(completed!=progress){progress=completed;retry=false;}
        if(completed>=net::gate_count(mode))return center;
        const auto gate=net::race_gate(mode,completed);
        if(center.z>=gate.z)retry=true;
        if(retry&&center.z<=gate.z-3&&std::abs(center.x-gate.x)<=gate.half_width*0.75)retry=false;
        return retry?Vec3{gate.x,1,gate.z-5}:race_bot_goal(mode,completed,center);
    }
};
inline void circuit_observe(net::MatchMember& member,Vec3 before,Vec3 after,std::uint64_t tick){
    if(!member.alive||member.finish_tick||member.checkpoints>=circuit_total||!tick||tick>21600||!finite(before)||!finite(after))return;
    const auto& gate=circuit_gates[member.checkpoints%circuit_gates.size()];
    const double a=dot(before-gate.center,gate.forward),b=dot(after-gate.center,gate.forward);
    if(a>=0||b<0)return;
    const auto crossing=before+(after-before)*(-a/(b-a));
    const Vec3 lateral{gate.forward.z,0,-gate.forward.x};
    if(std::abs(dot(crossing-gate.center,lateral))>gate.half_width||std::abs(crossing.y-gate.center.y)>3)return;
    if(++member.checkpoints==circuit_total)member.finish_tick=static_cast<std::uint32_t>(tick);
}
struct CircuitBotRoute {
    unsigned progress{};
    bool retry{};
    Vec3 goal(unsigned completed,Vec3 center){
        if(completed!=progress){progress=completed;retry=false;}
        if(completed>=circuit_total)return center;
        const auto& gate=circuit_gates[completed%circuit_gates.size()];
        const auto delta=center-gate.center;
        const double along=dot(delta,gate.forward);
        const Vec3 lateral{gate.forward.z,0,-gate.forward.x};
        if(along>=0)retry=true;
        if(retry&&along<=-3&&std::abs(dot(delta,lateral))<=gate.half_width*0.75)retry=false;
        return gate.center+gate.forward*(retry?-5.0:3.0);
    }
};
inline double race_speed_limit(Surface surface,double steer){
    const double base=surface==Surface::ice?4:surface==Surface::mud?5:surface==Surface::gravel?7:surface==Surface::grass?6:9;
    return base*(1-0.45*std::clamp(std::abs(steer),0.0,1.0));
}
inline unsigned offline_capture_mask(const Arena& arena,bool highland=false){
    unsigned mask=0;
    for(const auto& [id,v]:arena.vehicles())if(v.cab_operational()){
        const unsigned side=id==1||arena.allies(1,id)?0u:1u;
        for(unsigned zone=0;zone<net::capture_x.size();++zone)
            if(inside_offline_zone(arena.ground(),v.body().pose().center,zone,highland))mask|=1u<<(2*zone+side);
    }
    return mask;
}
inline MatchResult offline_capture_result(const net::CaptureState& score,unsigned friendly,unsigned enemy,std::uint64_t elapsed,std::uint64_t limit){
    switch(net::capture_outcome(score,friendly,enemy,elapsed,limit)){
        case net::MatchPhase::first_wins:return MatchResult::win;
        case net::MatchPhase::second_wins:return MatchResult::loss;
        case net::MatchPhase::draw:return MatchResult::draw;
        default:return MatchResult::running;
    }
}
inline Vec3 capture_bot_goal(PlayerId id,bool highland=false){
    // Southern ally takes east, northern flank bot takes west, other
    // opponent contests the center. Human chooses their own objective.
    const unsigned zone=highland?(id==3?2u:id==4?1u:0u):(id==3?1u:id==4?2u:0u);
    return {offline_zone_x(zone,highland),1,0};
}
inline Vec3 highland_capture_goal(const Arena& arena,PlayerId id){
    const auto* v=arena.vehicle(id);
    const auto preferred=capture_bot_goal(id,true);
    if(!v)return preferred;
    const PlayerId partner=id==2?4:id==4?2:1;
    const auto* ally=arena.vehicle(partner);
    if(ally&&ally->cab_operational())return preferred;
    const auto center=v->body().pose().center;
    // Do not repeatedly abandon a held zone when the partner is lost.
    for(unsigned zone=0;zone<net::capture_x.size();++zone)
        if(inside_offline_zone(arena.ground(),center,zone,true))return {offline_zone_x(zone,true),1,0};
    const auto mask=offline_capture_mask(arena,true);
    const unsigned own=id==3?1u:2u;
    double best=std::numeric_limits<double>::infinity();Vec3 goal=preferred;
    for(unsigned zone=0;zone<net::capture_x.size();++zone){
        if(((mask>>(2*zone))&3u)==own)continue;
        const Vec3 p{offline_zone_x(zone,true),1,0};
        const double distance=std::hypot(center.x-p.x,center.z-p.z);
        if(distance<best){best=distance;goal=p;}
    }
    return goal;
}
inline maps::Definition match_yard(){
    maps::Definition d;d.terrain.nx=d.terrain.nz=33;d.terrain.x=d.terrain.z=-32;d.terrain.spacing=2;
    d.terrain.heights.assign(33*33,0);d.terrain.materials.assign(32*32,Surface::asphalt);
    // Closed, simple arcade course with space for large hybrid drafts.
    d.objects={{{1000,PropKind::platform,{-32,1,0},{0.5,1,32},100,{}},true},
               {{1001,PropKind::platform,{32,1,0},{0.5,1,32},100,{}},true},
               {{1002,PropKind::platform,{0,1,-32},{31,1,0.5},100,{}},true},
               {{1003,PropKind::platform,{0,1,32},{31,1,0.5},100,{}},true}};
    return d;
}
// Shared order of the four profiles encoded in cv-map. A mixed roster
// belongs to free matches and cannot be expressed as a scenario profile.
inline constexpr std::array tank_profiles{BotStyle::standard,BotStyle::learner,BotStyle::pressure,BotStyle::distance};
// The drill menu can override the profile on a private copy of a template.
inline std::optional<maps::Definition> tank_scenario_template(std::string_view key,std::optional<BotStyle> style={}){
    if(key!="flank"&&key!="crossroads")return std::nullopt;
    auto map=match_yard();
    auto& setup=map.tanks.emplace();
    setup.survive=key=="crossroads";
    setup.seconds=setup.survive?45:90;
    const auto selected=style.value_or(setup.survive?BotStyle::standard:BotStyle::learner);
    const auto profile=std::find(tank_profiles.begin(),tank_profiles.end(),selected);
    if(profile==tank_profiles.end())return std::nullopt;
    setup.profile=static_cast<unsigned>(profile-tank_profiles.begin());
    map.spawn={0,1,-20};
    setup.rivals={{0,0,20}};
    if(setup.survive)setup.cover={{0,0,-6},{-14,0,8}};
    else setup.cover={{0,0,6}};
    setup.patrol={{15,0,12},{15,0,-13},{-15,0,-13},{-15,0,12}};
    map.objects.push_back({{1100,PropKind::platform,{0,2,0},{8,2,2},100,{}},true});
    map.objects.push_back({{1101,PropKind::platform,{8,2,-13},{2,2,4},100,{}},true});
    map.objects.push_back({{1102,PropKind::platform,{-8,2,13},{2,2,4},100,{}},true});
    if(setup.survive){
        // Block the flank shot at spawn. The lane straight to the first
        // position stays open, and the patrol can still round the corner.
        map.objects.push_back({{1103,PropKind::platform,{-8,2,-15},{1.5,2,3},100,{}},true});
        setup.rivals.push_back({-22,0,-5});
        setup.rivals.push_back({22,0,5});
    }
    return map;
}
inline maps::Definition circuit_race_yard(){
    auto d=match_yard();
    d.objects.push_back({{1100,PropKind::platform,{0,1,0},{8,1,8},100,{}},true});
    auto& t=d.terrain;
    for(unsigned z=0;z+1<t.nz;++z)for(unsigned x=0;x+1<t.nx;++x){
        const double wx=t.x+t.spacing*x+1,wz=t.z+t.spacing*z+1;
        if(std::abs(wx)>25||std::abs(wz)>25|| (std::abs(wx)<10&&std::abs(wz)<10))t.materials[z*(t.nx-1)+x]=Surface::grass;
    }
    return d;
}
// A distinct offline course using the same ordered slalom gates.
// Broad low rise keeps existing gate height tolerance valid.
inline maps::Definition mixed_race_yard(){
    auto d=match_yard();auto& t=d.terrain;
    for(unsigned z=0;z<t.nz;++z)for(unsigned x=0;x<t.nx;++x){
        const double wz=t.z+t.spacing*z;
        t.heights[z*t.nx+x]=std::max(0.0,1.2-std::abs(wz-6)*0.12);
    }
    for(unsigned z=0;z+1<t.nz;++z)for(unsigned x=0;x+1<t.nx;++x){
        const double wz=t.z+t.spacing*z;
        t.materials[z*(t.nx-1)+x]=wz<-10?Surface::asphalt:wz<0?Surface::gravel:wz<10?Surface::mud:wz<20?Surface::ice:Surface::grass;
    }
    return d;
}
// Symmetric finite match-only supply. Each side owns two one-use
// physical containers; neither a lead nor an elimination grants credits.
struct MatchSupply {
    static constexpr unsigned initial=25,reward=25,maximum=75;
    static constexpr std::array<Vec3,4> positions{{{-8,0.6,-18},{8,0.6,-18},{-8,0.6,18},{8,0.6,18}}};
    std::array<unsigned,2> credits{{initial,initial}};
    unsigned claimed{};
    static constexpr unsigned owner(unsigned index){return index<2?1u:2u;}
    bool available(unsigned index)const{return index<positions.size()&&!(claimed&(1u<<index));}
    bool collect(PlayerId id,unsigned index,Vec3 center,double speed){
        if(id<1||id>2||!available(index)||id!=owner(index)||!finite(center)||!std::isfinite(speed)||speed<0||speed>1)return false;
        const auto delta=center-positions[index];
        if(std::hypot(delta.x,delta.z)>3||std::abs(delta.y)>2||credits[id-1]>maximum-reward)return false;
        claimed|=1u<<index;credits[id-1]+=reward;return true;
    }
    unsigned remaining(PlayerId id)const{
        unsigned count=0;for(unsigned i=0;i<positions.size();++i)if(available(i)&&owner(i)==id)++count;return count;
    }
    unsigned balance(PlayerId id)const{return id>=1&&id<=2?credits[id-1]:0;}
    bool debit(PlayerId id,unsigned amount){
        if(id<1||id>2||!amount||amount>credits[id-1])return false;
        credits[id-1]-=amount;return true;
    }
};
inline maps::Definition resource_yard(){
    auto d=match_yard();
    for(unsigned i=0;i<MatchSupply::positions.size();++i)
        d.objects.push_back({{1300+i,PropKind::crate,MatchSupply::positions[i],{0.6,0.6,0.6},20,{}},true});
    return d;
}
inline Vec3 resource_station(PlayerId id){return {0,1,id==1?-12.0:12.0};}
inline bool resource_service_safe(const Arena& arena,PlayerId id){
    const auto* car=arena.vehicle(id);
    if(!car||!car->cab_operational()||!arena.at_service_pad(id,resource_station(id)))return false;
    for(const auto& [other,v]:arena.vehicles())if(other!=id&&!arena.allies(id,other)&&v.cab_operational()){
        const auto delta=v.body().pose().center-resource_station(id);
        if(std::hypot(delta.x,delta.z)<8)return false;
    }
    return true;
}
inline bool combined_match(MatchMode mode){return mode==MatchMode::patrol||mode==MatchMode::freight;}
inline maps::Definition combat_course(MatchMode mode,unsigned seconds){
    auto d=match_yard();d.time_limit=seconds;
    d.rules={64,5000,0.6,seconds*0.4,seconds*0.75};
    d.objects.push_back({{1100,PropKind::platform,{0,1,3},{4,1,0.6},100,{}},true});
    d.objects.push_back({{1101,PropKind::platform,{12,1,-3},{0.6,1,4},100,{}},true});
    if(mode==MatchMode::patrol)d.goals={{0,{0,1,-2},3,3,100,0},{0,{-12,1,6},3,3,2,0.5},{0,{0,1,23},3,3,0.8,1}};
    else{
        d.objects.push_back({{1200,PropKind::crate,{0,0.5,-17},{0.5,0.5,0.5},20,{}},false});
        d.goals={{1200,{0,0.5,-17},3,2,2,0.1,maps::CargoCondition::attached},
            {1200,{-12,0.5,20},3,2,2,0.25,maps::CargoCondition::attached},
            {1200,{-12,0.5,20},3,1,0.5,1,maps::CargoCondition::released},
            {0,{0,1,24},3,3,0.8,1}};
    }
    return d;
}
inline MatchResult combined_match_result(bool alive,unsigned enemies,maps::Result mission,bool timeout,bool integrity){
    if(!alive||!integrity||mission==maps::Result::failed)return MatchResult::loss;
    if(timeout||mission==maps::Result::timeout)return MatchResult::loss;
    return !enemies&&mission==maps::Result::success?MatchResult::win:MatchResult::running;
}
class MatchSession {
    Arena arena_;
    MatchMode mode_;
    core::FixedStep clock_;
    render::Scene scene_storage_;
    render::CaptureScratch capture_storage_;
    std::optional<VehicleReport> report_;
    MatchStats stats_;
    std::optional<TankTraining> tanks_;
    net::CaptureState capture_{};
    std::array<net::MatchMember,2> racers_{};
    unsigned countdown_{};
    RaceBotRoute race_route_{};
    CircuitBotRoute circuit_route_{};
    MatchSupply supply_{};
    unsigned restocked_{};
    std::optional<maps::Mission> objectives_;
    std::map<PlayerId,BotNavigation> navigation_;
    std::map<PlayerId,BotCombat> combat_;
    BotMemory player_sight_;
    BotStyle bot_style_=BotStyle::standard;
    NavTerrainCache terrain_navigation_cache_;
    unsigned initial_enemies_{};
    std::size_t recorded_done_{};
    unsigned group_=1;
    static constexpr Vec3 station_{0,1,-12};
    bool guide_=true;
    bool minimap_=true;
    bool camera_aim_=true;
    TargetLock lock_;
    GunnerScope scope_;
    std::optional<Vec3> lock_point()const{
        if(const auto* v=arena_.vehicle(lock_.target()))return v->body().pose().center;
        return std::nullopt;
    }
    bool highland_=false;
    std::uint64_t limit_ticks_=120*180;
    explicit MatchSession(Arena arena,MatchMode mode):arena_(std::move(arena)),mode_(mode){}
    unsigned team(PlayerId id)const{return mode_==MatchMode::free_for_all?id:(id==1||id==3?1u:2u);}
    bool resource_service(PlayerId id){
        if(!resource_enabled()||!resource_service_safe(arena_,id))return false;
        const auto balance=supply_.balance(id);
        if(!balance)return false;
        const auto restored=arena_.service(id,resource_station(id),std::min(25.0,double(balance)));
        if(restored>0){
            supply_.debit(id,static_cast<unsigned>(std::ceil(restored)));
            if(id==1){stats_.restored+=restored;++stats_.service_actions;}
        }else{
            const auto added=arena_.service_reserve(id,resource_station(id),std::min(8u,balance/2));
            if(!added)return false;
            supply_.debit(id,added*2);
            if(id==1){restocked_+=added;++stats_.service_actions;}
        }
        stats_.credits=supply_.balance(1);
        return true;
    }
    bool uses_sightings()const{
        return !highland_&&(mode_==MatchMode::duel||mode_==MatchMode::free_for_all);
    }
    void count_alive(){
        stats_.friendly_alive=stats_.enemy_alive=0;
        for(const auto& [id,v]:arena_.vehicles())if(v.cab_operational()){
            if(team(id)==1)++stats_.friendly_alive;else ++stats_.enemy_alive;
        }
    }
public:
    render::OrbitCamera camera;
    render::SpringStyle spring_style=render::SpringStyle::simple;
    bool detailed_models=false;
    static std::optional<MatchSession> create(const frame::Design& player,MatchMode mode,unsigned seconds=180,bool highland=false,BotStyle style=BotStyle::standard){
        if(style!=BotStyle::standard&&(highland||(mode!=MatchMode::duel&&mode!=MatchMode::free_for_all)))return std::nullopt;
        if(style==BotStyle::mixed&&mode!=MatchMode::free_for_all)return std::nullopt;
        if(seconds<1||seconds>600||(race_match(mode)&&seconds>180)||(highland&&mode!=MatchMode::duel&&mode!=MatchMode::teams&&mode!=MatchMode::capture))return std::nullopt;
        auto map=highland?highland_battlefield():combined_match(mode)?combat_course(mode,seconds):mode==MatchMode::resource_duel?resource_yard():mode==MatchMode::race_mixed?mixed_race_yard():mode==MatchMode::race_circuit?circuit_race_yard():match_yard();
        if(combined_match(mode)&&(!maps::valid(map)||!maps::admission(map,player).empty()))return std::nullopt;
        auto arena=Arena::create(map);
        auto bot=engineering::preset(race_match(mode)?"rover":"pulse_rover");
        if(highland){
            if(!arena)return std::nullopt;
            for(const auto& p:highland_starts)if(!highland_spawn_clear(arena->ground(),p))return std::nullopt;
        }
        const auto start=highland?highland_starts[0]:mode==MatchMode::race_circuit?Vec3{-20,1,-20}:race_match(mode)?Vec3{-5,1,-24}:Vec3{0,1,-12};
        const auto rival=highland?highland_starts[1]:mode==MatchMode::race_circuit?Vec3{-12,1,-20}:race_match(mode)?Vec3{5,1,-24}:Vec3{0,1,12};
        const bool face_player=highland?highland_reverse_heading(1):style!=BotStyle::standard;
        if(!arena||!bot||!arena->spawn(1,player,start)||!arena->spawn(2,*bot,rival,face_player))return std::nullopt;
        if(combined_match(mode)&&!arena->spawn(4,*bot,{14,1,8}))return std::nullopt;
        if((mode==MatchMode::teams||mode==MatchMode::capture)&&(!arena->spawn(3,*bot,highland?highland_starts[2]:Vec3{-12,1,-8})||!arena->spawn(4,*bot,highland?highland_starts[3]:Vec3{12,1,8},highland&&highland_reverse_heading(3))))return std::nullopt;
        if(mode==MatchMode::free_for_all&&(!arena->spawn(3,*bot,{-12,1,0})||!arena->spawn(4,*bot,{12,1,0})))return std::nullopt;
        MatchSession m(std::move(*arena),mode);m.highland_=highland;m.bot_style_=style;
        for(const auto& [id,v]:m.arena_.vehicles()){(void)v;if(!m.arena_.set_team(id,m.team(id)))return std::nullopt;}
        m.limit_ticks_=std::uint64_t(seconds)*120;m.count_alive();
        if(race_match(mode)){
            m.countdown_=net::race_countdown_ticks;
            for(unsigned i=0;i<2;++i){m.racers_[i].id=i+1;m.racers_[i].team=i+1;m.racers_[i].alive=true;}
        }
        if(mode==MatchMode::service_duel)m.stats_.credits=100;
        if(mode==MatchMode::resource_duel)m.stats_.credits=MatchSupply::initial;
        if(combined_match(mode)){m.objectives_.emplace(map);m.initial_enemies_=m.stats_.enemy_alive;}
        if(m.uses_sightings())m.player_sight_.scan(m.arena_,1,0);
        m.camera.distance=14;m.camera.pitch=0.48;m.camera.yaw=std::acos(-1.0);
        return m;
    }
    static std::optional<MatchSession> create_tanks(TankDrill drill,BotStyle style=BotStyle::standard,
            std::shared_ptr<const maps::Definition> scenario={}){
        if(scenario){
            if(!scenario->tanks||!scenario->tanks->valid()||scenario->tanks->rivals.empty())return std::nullopt;
            drill=scenario->tanks->rivals.size()==1?TankDrill::duel:TankDrill::melee;
            style=tank_profiles[scenario->tanks->profile];
        }
        if(style==BotStyle::mixed&&drill!=TankDrill::melee)return std::nullopt;
        maps::Definition map;
        if(!scenario){map=match_yard();TankTraining::layout(map,drill);}
        auto arena=Arena::create(scenario?*scenario:map);
        const auto design=engineering::preset("tracked_rover");
        if(!arena||!design)return std::nullopt;
        const bool spawned=scenario?TankTraining::spawn_scenario(*arena,*design,*scenario):TankTraining::spawn(*arena,*design,drill);
        if(!spawned)return std::nullopt;
        if(!arena->configure_training_hulls(TankTraining::lives,TankTraining::interval))return std::nullopt;
        MatchSession m(std::move(*arena),drill==TankDrill::melee?MatchMode::free_for_all:MatchMode::duel);
        const auto weapons=m.vehicle().weapon_states();
        if(weapons.size()!=1||!weapons.front().turret)return std::nullopt;
        m.bot_style_=style;
        m.tanks_=TankTraining{drill,weapons.front().part};
        for(const auto& [id,v]:m.arena_.vehicles()){
            (void)v;
            if(!m.arena_.set_team(id,m.team(id)))return std::nullopt;
        }
        m.tanks_->scenario=scenario;
        // Stagger the search along a shared loop instead of piling onto
        // the first point. Contact pursuit still uses normal visibility.
        if(scenario&&!scenario->tanks->cover.empty()){
            const auto& setup=*scenario->tanks;
            for(std::size_t i=0;i<setup.rivals.size();++i)
                m.tanks_->patrol_index[i+2]=i*setup.patrol.size()/setup.rivals.size();
        }
        m.limit_ticks_=(scenario?scenario->tanks->seconds:TankTraining::duration)*120;
        m.count_alive();
        m.player_sight_.scan(m.arena_,1,0);
        m.camera.distance=11;m.camera.pitch=0.36;
        m.camera.yaw=drill==TankDrill::corner?-TankTraining::pi+std::atan2(22.0,11.0):TankTraining::pi;
        return m;
    }
    std::string tank_attempt()const{
        if(!tanks_||stats_.result==MatchResult::running)return {};
        return std::string(status())+"\t"+std::to_string(stats_.ticks)+"\t"+std::to_string(stats_.activations)+
            "\t"+std::to_string(tanks_->hits)+"\t"+std::to_string(tanks_->first_hit)+
            "\t"+std::to_string(std::lround(100*arena_.cab_health(1)))+"\t"+std::to_string(stats_.enemy_alive)+
            (tanks_->cover_total()?"\t"+std::to_string(tanks_->secured)+"\t"+std::to_string(tanks_->cover_total()):"");
    }
    std::optional<MatchSession> retry_tanks()const{
        if(!tanks_)return std::nullopt;
        auto next=create_tanks(tanks_->drill,bot_style_,tanks_->scenario);
        if(next)next->tanks_->previous=stats_.result==MatchResult::running?tanks_->previous:tank_attempt();
        return next;
    }
    BotStyle style()const{return bot_style_;}
    const BotContact* player_contact(PlayerId id)const{return player_sight_.find(id);}
    const BotContact* bot_contact(PlayerId observer,PlayerId target)const{
        const auto it=combat_.find(observer);
        return it==combat_.end()?nullptr:it->second.memory.find(target);
    }
    const std::optional<TankTraining>& tanks()const{return tanks_;}
    const Arena& arena()const{return arena_;}
    const Vehicle& vehicle()const{return *arena_.vehicle(1);}
    const Ground& ground()const{return arena_.ground();}
    const std::optional<VehicleReport>& report()const{return report_;}
    const MatchStats& stats()const{return stats_;}
    MatchMode mode()const{return mode_;}
    bool highland()const{return highland_;}
    const auto& navigation()const{return navigation_;}
    const std::optional<maps::Mission>& objectives()const{return objectives_;}
    std::size_t objective_done()const{return objectives_?objectives_->completed()+initial_enemies_-stats_.enemy_alive:0;}
    std::size_t objective_total()const{return objectives_?objectives_->total()+initial_enemies_:0;}
    std::optional<std::string> career_record()const{
        if(!objectives_||stats_.result==MatchResult::running)return std::nullopt;
        const bool win=stats_.result==MatchResult::win;
        const bool timeout=!win&&stats_.ticks>=limit_ticks_;
        const unsigned medal=win?(stats_.ticks<=limit_ticks_*4/10?3u:stats_.ticks<=limit_ticks_*3/4?2u:1u):0u;
        const auto done=win?objective_total():std::min(recorded_done_,objective_total()-1);
        return std::string("COMBINED\t")+(win?"SUCCESS":timeout?"TIMEOUT":"FAILED")+"\t"+std::to_string(stats_.ticks)+"\t"+std::to_string(medal)+"\t"+std::to_string(done)+"\t"+std::to_string(objective_total())+"\t0\t"+(mode_==MatchMode::patrol?"combat_patrol_0000000000000001":"combat_freight_0000000000000001");
    }
    bool camera_aim()const{return camera_aim_||scope_.active();}
    bool scoped()const{return scope_.active();}
    void append_minimap(render::Batches& out,double aspect)const{
        if(minimap_&&!racing()&&!scoped()&&stats_.result==MatchResult::running)
            render::append_battle_map(out,arena_,camera,aspect,locked_target(),
                uses_sightings()?&player_sight_:nullptr,tanks_?tanks_->destination():std::nullopt);
    }
    const render::OrbitCamera& view_camera()const{return scope_.view(camera);}
    void camera_input(double yaw,double pitch,double zoom){scope_.input(camera,yaw,pitch,zoom,locked_target()!=0);}
    PlayerId locked_target()const{return lock_.target();}
    unsigned selected_group()const{return group_;}
    double remaining()const{return double(limit_ticks_-std::min(limit_ticks_,stats_.ticks))/120;}
    const char* status()const{
        switch(stats_.result){case MatchResult::win:return "WIN";case MatchResult::loss:return "LOSS";case MatchResult::draw:return "DRAW";default:return "running";}
    }
    bool racing()const{return race_match(mode_);}
    unsigned countdown()const{return countdown_;}
    const auto& racers()const{return racers_;}
    bool circuit()const{return mode_==MatchMode::race_circuit;}
    unsigned race_gates()const{return circuit()?circuit_total:racing()?net::gate_count(race_competition(mode_)):0;}
    unsigned race_laps(unsigned racer)const{return circuit()&&racer<racers_.size()?circuit_completed_laps(racers_[racer].checkpoints):0;}
    bool resource_enabled()const{return mode_==MatchMode::resource_duel;}
    bool service_enabled()const{return mode_==MatchMode::service_duel||resource_enabled();}
    const MatchSupply& supply()const{return supply_;}
    unsigned restocked()const{return restocked_;}
    bool free_for_all()const{return mode_==MatchMode::free_for_all;}
    bool capture_enabled()const{return mode_==MatchMode::capture;}
    const net::CaptureState& capture_state()const{return capture_;}
    const char* mode_name()const{
        if(tanks_&&tanks_->scenario)return tanks_->scenario->tanks->survive?"Tanks / Survive":"Tanks / Elimination";
        if(tanks_)return tank_title(tanks_->drill);
        if(highland_)return mode_==MatchMode::capture?"Highland capture 2 vs 2":mode_==MatchMode::teams?"Highland battle 2 vs 2":"Highland duel";
        switch(mode_){case MatchMode::teams:return "Team match";case MatchMode::service_duel:return "Service duel";case MatchMode::patrol:return "Combat patrol";case MatchMode::freight:return "Contested freight";case MatchMode::free_for_all:return "Free for all";case MatchMode::capture:return "Zone capture 2 vs 2";case MatchMode::resource_duel:return "Resource duel";case MatchMode::race_sprint:return "Sprint race vs AI";case MatchMode::race_slalom:return "Slalom race vs AI";case MatchMode::race_mixed:return "Mixed-surface race vs AI";case MatchMode::race_circuit:return "Circuit race vs AI";default:return "Duel";}
    }
    void resume(){clock_.reset_phase();}
    bool tick(DriverInput human,diagnostics::WorldTickMetrics* metrics=nullptr){
        if(stats_.result!=MatchResult::running)return true;
        if(!std::isfinite(human.throttle)||!std::isfinite(human.steer)||std::abs(human.throttle)>1||std::abs(human.steer)>1)return false;
        // Freeze the initial scene during the shared three-second countdown.
        if(countdown_){--countdown_;return true;}
        std::array<Vec3,2> previous{};
        if(racing())for(unsigned i=0;i<2;++i)previous[i]=arena_.vehicle(i+1)->body().pose().center;
        std::map<PlayerId,DriverInput> input{{1,vehicle().cab_operational()?human:DriverInput{0,0,true}}};
        if(!racing()&&camera_aim())arena_.request_traverse(1,group_,scope_.aim(camera.yaw,lock_point()));
        // Match NPCs use ordinary driver and equipment requests. Replan
        // on opponent changes, otherwise retain the bounded navigation cadence.
        for(const auto& [id,v]:arena_.vehicles())if(id!=1){
            auto& nav=navigation_[id];
            if(racing()){
                if(!v.cab_operational()){input.emplace(id,DriverInput{0,0,true});continue;}
                const auto center=v.body().pose().center;
                const auto goal=circuit()?circuit_route_.goal(racers_[id-1].checkpoints,center):race_route_.goal(race_competition(mode_),racers_[id-1].checkpoints,center);
                // Bounded obstacle recovery and ordinary steering, with a
                // surface-dependent speed target; no privileged progress.
                const auto next=nav.update(arena_,v,goal,stats_.ticks,0,&terrain_navigation_cache_);
                if(nav.recover(arena_,v,goal,stats_.ticks,0.5))input.emplace(id,DriverInput{-0.3,0,false});
                else if(next){
                    auto drive=bot_drive(v,*next,0.5);
                    const auto cap=race_speed_limit(ground().sample(center).surface,drive.steer);
                    if(norm(v.body().velocity())>cap){drive.throttle=0;drive.brake=true;}
                    input.emplace(id,drive);
                }else input.emplace(id,DriverInput{0,0,true});
                continue;
            }
            if(!v.cab_operational()){input.emplace(id,DriverInput{0,0,true});continue;}
            auto& controller=combat_[id];
            nav.authored=tanks_&&tanks_->scenario;
            const bool stationary=tanks_&&tanks_->drill==TankDrill::corner;
            const auto profile=BotProfile::choose(bot_style_,id,tanks_.has_value(),stationary);
            nav.set_opponent(uses_sightings()?controller.select(arena_,id,stats_.ticks,free_for_all()&&!profile.classic):
                bot_opponent(arena_,id,nav.opponent));
            if(!nav.opponent){
                controller.lose_target();
                // Search a public landmark after losing contact, never a hidden pose.
                DriverInput search{0,0,true};
                if(uses_sightings()){
                    const auto forward=rotate(v.body().pose().rotation,{0,0,1});
                    arena_.request_traverse(id,0,{forward,false});
                }
                if(uses_sightings()&&!stationary){
                    const auto center=tanks_?tanks_->search_goal(id,v.body().pose().center):Vec3{0,1,0};
                    const auto next=nav.update(arena_,v,center,stats_.ticks,0,&terrain_navigation_cache_);
                    search=controller.drive(arena_,v,nav,center,next,stats_.ticks,true,profile);
                }
                input.emplace(id,search);
                continue;
            }
            BotContact direct;
            const auto* contact=controller.memory.find(nav.opponent);
            if(!uses_sightings()){
                direct.position=arena_.vehicle(nav.opponent)->body().pose().center;
                direct.visible=true;
                contact=&direct;
            }
            controller.update(arena_,id,nav.opponent,stats_.ticks,profile,*contact);
            if(stationary){
                input.emplace(id,DriverInput{0,0,true});
                continue;
            }
            auto goal=capture_enabled()?(highland_?highland_capture_goal(arena_,id):capture_bot_goal(id)):contact->position;
            bool objective=capture_enabled();
            if(resource_enabled()&&v.repairable_damage()>=10){
                if(supply_.balance(id)){goal=resource_station(id);objective=true;}
                else for(unsigned slot=0;slot<MatchSupply::positions.size();++slot)
                    if(supply_.available(slot)&&MatchSupply::owner(slot)==id){goal=MatchSupply::positions[slot];objective=true;break;}
            }
            const auto next=nav.update(arena_,v,goal,stats_.ticks,objective?0:nav.opponent,&terrain_navigation_cache_);
            input.emplace(id,controller.drive(arena_,v,nav,goal,next,stats_.ticks,objective||!contact->visible,profile));
        }
        auto r=arena_.step(input);if(!r)return false;
        if(uses_sightings()){
            player_sight_.scan(arena_,1,r->tick);
            player_sight_.shots(arena_,1,*r,0);
            const auto known=tanks_?static_cast<unsigned>(std::lround(TankTraining::interval*120)):0u;
            for(auto& [id,controller]:combat_)controller.memory.shots(arena_,id,*r,known);
        }
        if(metrics)metrics->observe(r->world);
        ++stats_.ticks;
        report_=std::move(r->vehicles.at(1));report_->world=std::move(r->world);
        if(tanks_&&report_->damaging_hits){
            if(!tanks_->hits)tanks_->first_hit=stats_.ticks;
            tanks_->hits+=report_->damaging_hits;
        }
        stats_.activations+=report_->pulse_activations;stats_.contacts+=report_->pulse_hits;stats_.damage_received+=report_->damage_events;
        count_alive();
        if(resource_enabled()){
            for(const auto& [id,v]:arena_.vehicles())if(v.cab_operational())
                for(unsigned slot=0;slot<MatchSupply::positions.size();++slot)
                    supply_.collect(id,slot,v.body().pose().center,norm(v.body().velocity()));
            stats_.credits=supply_.balance(1);
            if(stats_.ticks%120==0)resource_service(2);
        }
        if(objectives_){
            objectives_->tick(vehicle(),1.0/120);
            stats_.result=combined_match_result(vehicle().cab_operational(),stats_.enemy_alive,objectives_->result(),stats_.ticks>=limit_ticks_,
                vehicle().block_integrity()+1e-9>=objectives_->rules().min_block_integrity);
            recorded_done_=objective_done();
        }else if(racing()){
            for(unsigned i=0;i<2;++i){
                const auto* v=arena_.vehicle(i+1);
                racers_[i].alive=v->cab_operational();
                if(circuit())circuit_observe(racers_[i],previous[i],v->body().pose().center,stats_.ticks);
                else net::race_observe(racers_[i],previous[i],v->body().pose().center,stats_.ticks,race_competition(mode_));
            }
            stats_.result=offline_race_result(racers_[0],racers_[1],stats_.ticks,limit_ticks_);
        }else if(capture_enabled()){
            capture_.step(offline_capture_mask(arena_,highland_));
            stats_.result=offline_capture_result(capture_,stats_.friendly_alive,stats_.enemy_alive,stats_.ticks,limit_ticks_);
        }else if(tanks_&&tanks_->scenario){
            if(!vehicle().cab_operational()){
                stats_.result=stats_.enemy_alive?MatchResult::loss:MatchResult::draw;
            }else{
                bool seen=false;
                for(const auto& [id,controller]:combat_){
                    const auto* contact=controller.memory.find(1);
                    if(contact&&contact->visible&&arena_.vehicle(id)->cab_operational()){seen=true;break;}
                }
                tanks_->update_cover(vehicle().body().pose().center,seen);
                const bool deadline=stats_.ticks>=limit_ticks_;
                const bool battle_won=!stats_.enemy_alive||(deadline&&tanks_->scenario->tanks->survive);
                if(battle_won&&!tanks_->destination())stats_.result=MatchResult::win;
                else if(deadline)stats_.result=MatchResult::loss;
            }
        }else if(free_for_all())stats_.result=free_match_result(vehicle().cab_operational(),stats_.enemy_alive,stats_.ticks>=limit_ticks_);
        else stats_.result=match_result(stats_.friendly_alive,stats_.enemy_alive,stats_.ticks>=limit_ticks_);
        if(stats_.result!=MatchResult::running){lock_.clear();scope_.close();}
        else lock_.update(arena_,group_,stats_.ticks,scope_.elevation());
        return true;
    }
    std::string command(std::string_view action,std::string_view payload={}){
        if(action=="match_tanks_review"&&tanks_&&payload.empty()){
            if(stats_.result==MatchResult::running)return "Finish the match first";
            const auto key=tanks_->scenario?(tanks_->scenario->tanks->survive?"survive":"eliminate"):
                tanks_->drill==TankDrill::corner?"corner":free_for_all()?"ffa":"duel";
            return std::string("TANK_REVIEW1\t")+key+"\n"+tank_attempt()+
                (tanks_->previous.empty()?"":"\n"+tanks_->previous);
        }
        if(action=="match_result"){
            if(objectives_)return "Record combined result in mission results";
            if(stats_.result==MatchResult::running)return "Finish the match first";
            if(racing())return std::string("MATCH RESULT\nRACE1\t")+race_id(mode_)+"\t"+status()+"\t"+
                std::to_string(stats_.ticks)+"\t"+std::to_string(racers_[0].checkpoints)+"\t"+std::to_string(racers_[1].checkpoints)+"\t"+
                std::to_string(racers_[0].finish_tick)+"\t"+std::to_string(racers_[1].finish_tick);
            return std::string("MATCH RESULT\n")+status()+"\t"+std::to_string(stats_.ticks)+"\t"+
                std::to_string(stats_.activations)+"\t"+std::to_string(stats_.contacts)+"\t"+
                std::to_string(stats_.service_actions);
        }
        if(racing()&&action=="equipment_list")return "EQUIPMENT\n";
        if(racing()&&action.starts_with("weapon_"))return "Equipment disabled in racing";
        if(action=="equipment_list"){
            std::string out="EQUIPMENT\n";
            if(mode_==MatchMode::freight)for(auto id:vehicle().winch_ids())out+=std::to_string(id)+"\twinch\n";
            for(const auto& w:vehicle().weapon_states())if(w.available)
                out+=std::to_string(w.part)+"\t"+(w.turret&&!tanks_?"pulse turret":"pulse")+"\n";
            return out;
        }
        if(action=="weapon_guide"){guide_=!guide_;return guide_?"Direction guide ON":"Direction guide OFF";}
        if(stats_.result!=MatchResult::running)return "Match finished; return to EDIT to restart";
        if(action=="match_minimap"&&!racing()){
            minimap_=!minimap_;return minimap_?"Minimap ON":"Minimap OFF";
        }
        if(action=="weapon_scope"){
            if(!vehicle().has_turret(group_))return "Select a turret group";
            if(!scoped())scope_.open();
            return "Scope ON";
        }
        if(action=="weapon_unscope"){scope_.close();return "Scope OFF";}
        if(action=="weapon_unlock"){lock_.clear();return "Target released";}
        if(action=="weapon_lock"){
            if(locked_target())return "Target locked";
            if(!vehicle().has_turret(group_))return "Select a turret group";
            if(!lock_.acquire(arena_,group_,camera.yaw,scope_.elevation()))return "No clear target";
            camera_aim_=true;
            return "Target locked";
        }
        if(action=="weapon_camera"){
            if(tanks_)return "Aim by rotating the camera";
            if(!vehicle().has_turret(group_))return "Select a turret group";
            lock_.clear();
            camera_aim_=!camera_aim();scope_.close();
            return camera_aim_?"Camera aim ON":"Camera aim OFF";
        }
        if(action=="match_service"){
            if(!service_enabled())return "Service mode not enabled";
            if(resource_enabled()){
                if(!resource_service_safe(arena_,1))return "Stop on your service pad away from opponents";
                if(!stats_.credits)return "No service credits";
                return resource_service(1)?"Resource service completed":"No repair or reserve refill needed";
            }
            if(stats_.credits==0)return "No service credits";
            const auto restored=arena_.service(1,station_,std::min(25.0,double(stats_.credits)));
            if(restored<=0)return "Stop on the green service pad with damaged attached parts";
            const auto cost=static_cast<unsigned>(std::ceil(restored));
            stats_.credits-=std::min(cost,stats_.credits);stats_.restored+=restored;++stats_.service_actions;
            return "Service completed; credits "+std::to_string(stats_.credits);
        }
        if((objectives_||racing())&&(action=="shift_up"||action=="shift_down"))return arena_.shift(1,action=="shift_up"?1:-1)?"Gear shifted":"Shift unavailable";
        if(mode_==MatchMode::freight&&action.starts_with("winch_")){
            json::Value value;int id=0;
            if(!json::Parser(payload).parse(value)||!domain::integer(&value,1,100000000,id))return "Choose convoy equipment in TOOLS";
            const auto part=static_cast<PartId>(id);
            if(action=="winch_attach")return arena_.winch_attach(1,part,1200)?"Cargo attached":"No reachable free cargo";
            if(action=="winch_release")return arena_.winch_release(1,part)?"Cargo released":"No attached cargo";
            const auto state=vehicle().winch_state(part);
            if(!state||!state->attached)return "Attach cargo first";
            if(action!="winch_in"&&action!="winch_out"&&action!="winch_stop")return "Unavailable";
            const auto target=action=="winch_stop"?state->length:state->target+(action=="winch_in"?-1:1);
            return arena_.winch_target(1,part,std::clamp(target,0.6,8.0))?"Winch target updated":"Unavailable";
        }
        if(tanks_){
            if(action=="weapon_left"||action=="weapon_right"||action=="weapon_center")return "Aim by rotating the camera";
            if((action=="weapon_select"||action=="weapon_group")&&payload!="1")return "Only group 1 is installed";
        }
        if(action=="weapon_selected")return arena_.fire_group(1,group_)?"Pulse requested":"No available group";
        if(action=="weapon_reload_selected")return arena_.reload_group(1,group_)?"Reload requested":"No charges needed or remaining";
        json::Value value;int n=0;
        if(!json::Parser(payload).parse(value)||!domain::integer(&value,1,100000000,n))return "Match: select a pulse group in TOOLS";
        if((action=="weapon_select"||action=="weapon_group")&&n>4)return "Match: select a pulse group in TOOLS";
        if(action=="weapon_select"){
            if(group_!=static_cast<unsigned>(n)){lock_.clear();scope_.close();}
            group_=static_cast<unsigned>(n);return "Pulse group "+std::to_string(n);
        }
        if(action=="weapon_group")return arena_.fire_group(1,static_cast<unsigned>(n))?"Pulse requested":"No available group";
        for(const auto& w:vehicle().weapon_states())if(w.part==static_cast<PartId>(n)&&w.available){
            if(action=="weapon_fire")return arena_.fire_group(1,w.group)?"Pulse requested":"Unavailable group";
            if(action=="weapon_reload")return arena_.reload_group(1,w.group)?"Reload requested":"No charges needed or remaining";
            const double step=std::acos(-1.0)/12;
            const double angle=action=="weapon_left"?w.aim+step:action=="weapon_right"?w.aim-step:0;
            if(action=="weapon_left"||action=="weapon_right"||action=="weapon_center"){
                if(w.turret&&w.group==group_){lock_.clear();scope_.close();camera_aim_=false;}
                return arena_.aim_weapon(1,w.part,std::clamp(angle,-std::acos(-1.0),std::acos(-1.0)))?"Aim updated":"Fixed module";
            }
        }
        return "Unavailable in this match prototype";
    }
    std::optional<Frame> advance(std::chrono::nanoseconds elapsed,DriverInput input,bool record_scene=false,render::Batches* reuse=nullptr){
        const auto before=clock_.dropped_ticks();
        const auto n=stats_.result==MatchResult::running?clock_.advance(elapsed):0u;
        unsigned ran=0;
        AudioFrame audio;
        diagnostics::WorldTickMetrics world_metrics;
        for(unsigned i=0;i<n&&stats_.result==MatchResult::running;++i){
            const auto prior=objective_done();
            if(!tick(input,&world_metrics))return std::nullopt;
            ++ran;
            if(objectives_)audio.objective(static_cast<unsigned>(prior),static_cast<unsigned>(objective_done()),false,false);
            if(report_)audio.observe(report_->motor_force,report_->speed,report_->pulse_activations>0,report_->damage_events>0);
            if(stats_.result!=MatchResult::running)audio.objective(0,0,true,stats_.result==MatchResult::win);
        }
        const double alpha=stats_.result==MatchResult::running?clock_.alpha():1.0;
        camera.target=render::interpolated(vehicle().body(),alpha).center+Vec3{0,0.6,0};
        auto& scene=scene_storage_;
        render::capture_into(scene,arena_,alpha,&capture_storage_);
        for(auto& inst:scene.instances)if(inst.key.player&&inst.key.player!=1){
            Vec3 tint=team(inst.key.player)==1?Vec3{0.12,0.32,0.45}:Vec3{0.45,0.13,0.1};
            if(free_for_all()){
                if(inst.key.player==3)tint={0.45,0.32,0.08};
                if(inst.key.player==4)tint={0.30,0.12,0.45};
            }
            inst.color=inst.color*0.55+tint;
        }
        if(resource_enabled())for(auto& inst:scene.instances)
            if(inst.key.kind==render::Kind::obstacle&&inst.key.id>=1300&&inst.key.id<1304){
                const unsigned slot=inst.key.id-1300;
                inst.color=!supply_.available(slot)?Vec3{0.3,0.3,0.3}:MatchSupply::owner(slot)==1?Vec3{0.25,0.75,1}:Vec3{1,0.45,0.2};
            }
        // Optional caller-owned storage is transferred into this owned frame.
        // Existing callers without a reuse buffer retain value semantics.
        auto batches=reuse?std::move(*reuse):render::Batches{};
        const auto hidden=scope_.prepare(camera,vehicle(),group_,ground(),1,lock_point());
        render::scene_batches_into(batches,scene,spring_style,detailed_models,hidden);
        if(objectives_)if(const auto* goal=objectives_->active_goal())render::append_cargo_marker(batches,ground(),{goal->center.x,goal->center.z,goal->radius});
        if(tanks_&&!scoped()&&stats_.result==MatchResult::running){
            if(const auto destination=tanks_->destination()){
                render::append_cover_marker(batches,ground(),*destination,maps::TankScenario::cover_radius,
                    tanks_->secured+1,tanks_->exposed,double(tanks_->holding)/TankTraining::hold_ticks);
            }
        }
        if(circuit())render::append_circuit_markers(batches,ground(),racers_[0].checkpoints);
        else if(racing())render::append_race_markers(batches,ground(),race_competition(mode_),racers_[0].checkpoints);
        if(service_enabled())render::append_offline_service_markers(batches,resource_enabled());
        if(capture_enabled())render::append_capture_markers(batches,ground(),capture_,highland_);
        render::PulseEffectBudget pulse_budget;
        for(const auto& [id,v]:arena_.vehicles()){
            render::append_pulse_effects(batches,v,alpha,pulse_budget,scoped()&&id==1);
        }
        if(tanks_)tanks_->render(batches,arena_,alpha,scoped());
        if((guide_||scoped())&&!racing()){
            const auto enemy=[&](BodyId body){
                const auto id=arena_.owner(body);
                return id&&*id!=1&&!arena_.allies(1,*id)&&arena_.vehicle(*id)->cab_operational();
            };
            if(scoped())scope_.draw(batches,enemy);
            else render::append_weapon_guides(batches,vehicle(),group_,ground(),camera,enemy);
            if(locked_target()){
                const auto& target=*arena_.vehicle(locked_target());
                auto top=render::interpolated(target.body(),alpha).center;
                for(const auto& part:scene.instances)if(part.key.player==locked_target()&&part.owner==target.root_id())
                    top.y=std::max(top.y,bounds(part.shape).high.y);
                render::append_target_lock(batches,view_camera(),top,arena_.cab_health(locked_target()),tanks_?TankTraining::lives:1u);
            }
        }
        return Frame{ran,static_cast<unsigned>(std::min<std::uint64_t>(clock_.dropped_ticks()-before,UINT32_MAX)),alpha,std::move(batches),audio,record_scene?std::optional<render::Scene>(std::move(scene)):std::nullopt,world_metrics};
    }
};
}
