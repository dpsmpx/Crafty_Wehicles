#include "workbench.h"
#include <iostream>
#include <cstdlib>
using namespace cv::physics;
using namespace cv::play;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
// Independent pre-OPT-45 ray implementation for exact pass/fail parity.
static bool reference_terrain_clear(const Ground& ground,Vec3 a,Vec3 b){
    if(!finite(a)||!finite(b)||!finite(b-a))return false;
    if(!ground.field)return true;
    const auto& f=*ground.field;
    const auto delta=b-a;
    const auto within=[&](Vec3 p){
        return p.x>=f.x_origin()&&p.z>=f.z_origin()&&
            p.x<=f.x_origin()+double(f.width()-1)*f.spacing()&&
            p.z<=f.z_origin()+double(f.depth()-1)*f.spacing();
    };
    if(!within(a)||!within(b)||ground.water.size()>max_water_regions)return false;
    const auto acceptable=[&](Vec3 p){
        const auto water=ground.water_at(p);
        return ground.sample(p).normal.y>=nav_min_normal_y&&(!water||water->depth<=nav_max_water_depth);
    };
    if(!acceptable(a)||!acceptable(b))return false;
    std::array<double,2*Heightfield::max_dimension+4*max_water_regions+2> cuts;
    std::size_t count=0;cuts[count++]=0;cuts[count++]=1;
    const auto cut=[&](double start,double d,double value){
        if(d==0)return;
        const double t=(value-start)/d;
        if(t>0&&t<1)cuts[count++]=t;
    };
    const auto grid=[&](double start,double d,double origin,std::size_t n){
        if(d==0)return;
        const double spacing=f.spacing();
        const auto first=static_cast<std::size_t>(std::ceil(std::clamp((std::min(start,start+d)-origin)/spacing,0.0,double(n-1))));
        const auto last=static_cast<std::size_t>(std::floor(std::clamp((std::max(start,start+d)-origin)/spacing,0.0,double(n-1))));
        for(auto i=first;i<=last;++i)cut(start,d,origin+double(i)*spacing);
    };
    grid(a.x,delta.x,f.x_origin(),f.width());
    grid(a.z,delta.z,f.z_origin(),f.depth());
    for(const auto& w:ground.water){
        cut(a.x,delta.x,w.x_min);cut(a.x,delta.x,w.x_max);
        cut(a.z,delta.z,w.z_min);cut(a.z,delta.z,w.z_max);
    }
    std::sort(cuts.begin(),cuts.begin()+static_cast<std::ptrdiff_t>(count));
    const auto point=[&](double t){return a+delta*t;};
    const auto u=[&](Vec3 p){return (p.x-f.x_origin())/f.spacing();};
    const auto v=[&](Vec3 p){return (p.z-f.z_origin())/f.spacing();};
    const auto interval=[&](double lo,double hi){
        if(hi<=lo)return true;
        const auto mid=point((lo+hi)*0.5);
        if(ground.sample(mid).normal.y<nav_min_normal_y)return false;
        // Bed height is linear on this triangle, so its minimum over
        // the water-clipped segment is at an endpoint.
        for(const auto& w:ground.water){
            if(mid.x<w.x_min||mid.x>w.x_max||mid.z<w.z_min||mid.z>w.z_max)continue;
            const double bed=std::min(ground.sample(point(lo)).height,ground.sample(point(hi)).height);
            if(w.level-bed>nav_max_water_depth)return false;
        }
        return true;
    };
    for(std::size_t i=1;i<count;++i){
        const double lo=cuts[i-1],hi=cuts[i];
        if(hi<=lo)continue;
        const auto mid=point((lo+hi)*0.5);
        const auto ix=std::min(std::floor(std::max(0.0,u(mid))),double(f.width()-2));
        const auto iz=std::min(std::floor(std::max(0.0,v(mid))),double(f.depth()-2));
        const auto diagonal=[&](double t){const auto p=point(t);return u(p)+v(p)-ix-iz-1;};
        const double da=diagonal(lo),db=diagonal(hi);
        if((da<0&&db>0)||(da>0&&db<0)){
            const double split=lo+(hi-lo)*(-da/(db-da));
            if(!interval(lo,split)||!interval(split,hi))return false;
        }else if(!interval(lo,hi))return false;
    }
    return true;
}
#include "tank_training_tests.h"
#include "tank_scenario_tests.h"
#include "bot_profile_tests.h"
#include "bot_memory_tests.h"
#include "gunner_scope_tests.h"
int main(){
    tank_training_tests();
    tank_scenario_tests();
    gunner_scope_tests();
    bot_profile_tests();
    bot_memory_tests();
    check(match_result(1,0,false)==MatchResult::win&&match_result(0,1,false)==MatchResult::loss&&
          match_result(0,0,false)==MatchResult::draw&&match_result(1,1,true)==MatchResult::draw&&
          match_result(2,1,true)==MatchResult::win&&match_result(1,2,false)==MatchResult::running,"match rules");
    for(bool alive:{false,true})for(unsigned rivals=0;rivals<=3;++rivals)for(bool timeout:{false,true}){
        const auto expected=!alive?(rivals?MatchResult::loss:MatchResult::draw):
            !rivals?MatchResult::win:timeout?MatchResult::draw:MatchResult::running;
        check(free_match_result(alive,rivals,timeout)==expected,"free match outcome matrix");
    }
    for(unsigned mask=0;mask<=cv::net::capture_mask_limit;++mask){
        cv::net::CaptureState score;score.step(mask);
        unsigned first=0,second=0;
        for(unsigned zone=0;zone<3;++zone){
            const auto occupied=(mask>>(2*zone))&3u;
            check(score.zone(zone)==occupied,"capture occupancy bits");
            if(occupied==1)++first;else if(occupied==2)++second;
        }
        check(score.first==first&&score.second==second,"exclusive zone scoring");
    }
    cv::net::CaptureState zone_score;zone_score.first=120;zone_score.second=60;
    check(offline_capture_result(zone_score,2,2,119,120)==MatchResult::running&&offline_capture_result(zone_score,2,2,120,120)==MatchResult::win,"local deadline and score");
    check(offline_capture_result(zone_score,0,2,1,120)==MatchResult::loss&&offline_capture_result(zone_score,2,0,1,120)==MatchResult::win&&offline_capture_result(zone_score,0,0,1,120)==MatchResult::draw,"elimination precedence");
    zone_score.second=cv::net::capture_target;
    check(offline_capture_result(zone_score,2,2,1,120)==MatchResult::loss,"target score victory");
    zone_score.first=cv::net::capture_target;
    check(offline_capture_result(zone_score,2,2,1,120)==MatchResult::draw,"simultaneous target draw");
    check(cv::net::inside_capture({0,1,6})&&!cv::net::inside_capture({0,1,6.01})&&!cv::net::inside_capture({0,5,0}),"capture footprint and height");
    check(capture_bot_goal(2).x==0&&capture_bot_goal(3).x==-20&&capture_bot_goal(4).x==20,"distinct bot zone assignments");
    MatchSupply ledger;
    check(ledger.balance(1)==25&&ledger.balance(2)==25&&ledger.remaining(1)==2&&ledger.remaining(2)==2,"equal supply budget");
    for(unsigned slot=0;slot<MatchSupply::positions.size();++slot){
        const auto owner=MatchSupply::owner(slot);
        const auto pos=MatchSupply::positions[slot];
        check(!ledger.collect(3-owner,slot,pos,0)&&!ledger.collect(owner,slot,pos,1.01)&&!ledger.collect(owner,slot,pos+Vec3{4,0,0},0),"wrong owner speed or distance refused");
        check(ledger.collect(owner,slot,pos,0)&&!ledger.collect(owner,slot,pos,0),"one time supply");
    }
    check(ledger.balance(1)==75&&ledger.balance(2)==75&&ledger.remaining(1)==0&&ledger.remaining(2)==0,"finite independent supplies");
    check(!ledger.debit(1,76)&&ledger.debit(1,25)&&ledger.balance(1)==50&&ledger.balance(2)==75&&!ledger.collect(1,0,MatchSupply::positions[0],0),"no duplicate or overdraft");
    check(!ledger.collect(1,99,{0,0,0},0)&&!ledger.debit(0,1)&&!ledger.debit(2,0),"invalid ledger operations");
    for(auto mode:{MatchMode::race_sprint,MatchMode::race_slalom,MatchMode::race_mixed}){
        const auto competition=race_competition(mode);
        cv::net::MatchMember racer{},rival{};racer.alive=rival.alive=true;
        const auto gate=cv::net::race_gate(competition,0);
        cv::net::race_observe(racer,{gate.x,1,gate.z+1},{gate.x,1,gate.z-1},1,competition);
        cv::net::race_observe(racer,{gate.x+gate.half_width+1,1,gate.z-1},{gate.x+gate.half_width+1,1,gate.z+1},2,competition);
        check(racer.checkpoints==0,"backward and missed gate refused");
        for(unsigned k=0;k<cv::net::gate_count(competition);++k){
            const auto next=cv::net::race_gate(competition,k);
            check(race_bot_goal(competition,k,{next.x,1,next.z-1}).z>next.z&&race_bot_goal(competition,k,{next.x,1,next.z+1}).z<next.z,"race goal beyond gate or retry");
            cv::net::race_observe(racer,{next.x,1,next.z-1},{next.x,1,next.z+1},10+k,competition);
            check(racer.checkpoints==k+1,"ordered forward gates");
        }
        check(racer.finish_tick==9+cv::net::gate_count(competition)&&offline_race_result(racer,rival,20,120)==MatchResult::win,"finish tick victory");
        rival=racer;check(offline_race_result(racer,rival,20,120)==MatchResult::draw,"equal finish draw");
        racer={};rival={};racer.alive=rival.alive=true;racer.checkpoints=1;
        check(offline_race_result(racer,rival,119,120)==MatchResult::running&&offline_race_result(racer,rival,120,120)==MatchResult::win,"deadline ranks by checkpoints");
        racer.alive=false;check(offline_race_result(racer,rival,1,120)==MatchResult::loss,"disabled racer loses");
    }
    const auto mixed_map=mixed_race_yard();
    check(cv::maps::valid(mixed_map),"mixed race map valid");
    const auto mixed_ground=cv::maps::ground(mixed_map);
    check(mixed_ground&&mixed_ground->sample({0,0,-24}).surface==Surface::asphalt&&mixed_ground->sample({0,0,-6}).surface==Surface::gravel&&
        mixed_ground->sample({0,0,6}).surface==Surface::mud&&mixed_ground->sample({0,0,14}).surface==Surface::ice&&mixed_ground->sample({0,0,26}).surface==Surface::grass,"all five course surfaces");
    check(mixed_ground->sample({0,0,6}).height>1&&mixed_ground->sample({0,0,-24}).height==0,"low rise and level start");
    RaceBotRoute retry_route;
    const auto gate0=cv::net::race_gate(cv::net::Competition::slalom,0);
    check(retry_route.goal(cv::net::Competition::slalom,0,{gate0.x,1,gate0.z+1}).z<gate0.z&&retry_route.retry,"missed gate retreat");
    check(retry_route.goal(cv::net::Competition::slalom,0,{gate0.x,1,gate0.z-1}).z<gate0.z&&retry_route.retry,"retry stays latched behind plane");
    check(retry_route.goal(cv::net::Competition::slalom,0,{gate0.x,1,gate0.z-4}).z>gate0.z&&!retry_route.retry,"full approach rearms gate");
    check(race_speed_limit(Surface::ice,0)<race_speed_limit(Surface::mud,0)&&race_speed_limit(Surface::gravel,0)<race_speed_limit(Surface::asphalt,0)&&race_speed_limit(Surface::asphalt,1)<race_speed_limit(Surface::asphalt,0),"surface and turn speed caps");
    check(cv::maps::valid(circuit_race_yard()),"circuit map valid");
    cv::net::MatchMember circuit_member{};circuit_member.alive=true;
    const auto first_gate=circuit_gates[0];
    const Vec3 lateral{first_gate.forward.z,0,-first_gate.forward.x};
    circuit_observe(circuit_member,first_gate.center+first_gate.forward,first_gate.center-first_gate.forward,1);
    circuit_observe(circuit_member,first_gate.center-first_gate.forward+lateral*7,first_gate.center+first_gate.forward+lateral*7,2);
    circuit_observe(circuit_member,circuit_gates[1].center-circuit_gates[1].forward,circuit_gates[1].center+circuit_gates[1].forward,3);
    check(circuit_member.checkpoints==0,"reverse missed and out of order gate rejected");
    CircuitBotRoute circuit_retry;
    check(dot(circuit_retry.goal(0,first_gate.center+first_gate.forward)-first_gate.center,first_gate.forward)<0&&circuit_retry.retry,"circuit retry starts");
    check(dot(circuit_retry.goal(0,first_gate.center-first_gate.forward)-first_gate.center,first_gate.forward)<0&&circuit_retry.retry,"circuit retry latched");
    check(dot(circuit_retry.goal(0,first_gate.center-first_gate.forward*4)-first_gate.center,first_gate.forward)>0&&!circuit_retry.retry,"circuit retry rearms");
    for(unsigned k=0;k<circuit_total;++k){
        const auto gate=circuit_gates[k%circuit_gates.size()];
        circuit_observe(circuit_member,gate.center-gate.forward*2,gate.center+gate.forward*2,10+k);
        check(circuit_member.checkpoints==k+1&&circuit_completed_laps(circuit_member.checkpoints)==(k+1)/4,"ordered three laps");
        check((circuit_member.finish_tick>0)==(k+1==circuit_total),"finish only after third lap");
    }
    check(circuit_member.finish_tick==21&&circuit_completed_laps(100)==3,"finish tick and bounded laps");
    circuit_observe(circuit_member,first_gate.center-first_gate.forward,first_gate.center+first_gate.forward,22);
    check(circuit_member.checkpoints==12&&circuit_member.finish_tick==21,"finished circuit immutable");
    const std::vector<NavRect> wall{{-3,-1,3,1}};
    check(nav_clear({-10,0,-10},{-10,0,10},wall),"clear segment");
    check(!nav_clear({0,0,-10},{0,0,10},wall),"blocked segment");
    check(nav_intersects({-3,0,-4},{-3,0,4},wall[0]),"inclusive obstacle boundary");
    check(!nav_intersects({-3.001,0,-4},{-3.001,0,4},wall[0]),"disjoint obstacle bounds");
    check(!nav_intersects({-4,0,0.5},{0,0,4.5},wall[0]),"bounding box overlap is not segment intersection");
    const auto detour=navigation_waypoint({0,0,-10},{0,0,10},wall);
    check(detour&&nav_clear({0,0,-10},*detour,wall)&&std::abs(detour->x)>3,"wall detour");
    check(!navigation_waypoint({0,0,-10},{0,0,10},{{-30,-1,30,1}}),"no route through sealed barrier");
    check(!navigation_waypoint({0,0,0},{31,0,0},{}),"bounded arena");
    // Large, shifted, rectangular grid; retain the legacy default above.
    const NavArea large{-126,-126,126,126};
    const Vec3 origin{0,0,-100},destination{0,0,100};
    const std::vector<NavRect> wide_wall{{-40,-5,40,5}};
    NavSearchStats wide_stats;
    auto wide=navigation_waypoint(origin,destination,wide_wall,large,nullptr,&wide_stats);
    check(wide&&large.contains(*wide)&&nav_clear(origin,*wide,wide_wall)&&std::abs(wide->x)>40,"large arena detour");
    auto repeat=navigation_waypoint(origin,destination,wide_wall,large);
    check(repeat&&wide&&repeat->x==wide->x&&repeat->z==wide->z,"large navigation deterministic");
    check(wide_stats.start_candidates<=81&&wide_stats.visited_nodes<=4225&&wide_stats.queued_nodes<=4225&&wide_stats.terrain_checks==0,"bounded large search work");
    NavSearchStats sealed_stats;
    check(!navigation_waypoint(origin,destination,{{-126,-5,126,5}},large,nullptr,&sealed_stats)&&sealed_stats.visited_nodes>0&&sealed_stats.visited_nodes==sealed_stats.queued_nodes&&sealed_stats.queued_nodes<=4225,"sealed search terminates within grid budget");
    check(navigation_waypoint(origin,destination,{},large,nullptr,&sealed_stats)&&sealed_stats.segment_checks==1&&sealed_stats.visited_nodes==0&&sealed_stats.queued_nodes==0,"direct path avoids search and resets counters");
    check(!navigation_waypoint(origin,destination,{{-126,-5,126,5}},large),"large sealed barrier");
    check(!navigation_waypoint(origin,{0,0,127},{},large),"large bounds enforced");
    check(!navigation_waypoint(origin,destination,{},NavArea{0,0,300,300}),"oversize area refused");
    check(!navigation_waypoint(origin,destination,{},NavArea{0,0,0,1}),"degenerate area refused");
    Ground shifted;
    auto field=Heightfield::create(33,17,100,-80,8,std::vector<double>(33*17));
    check(bool(field),"shifted navigation fixture");
    shifted.field=std::make_shared<Heightfield>(*field);
    const auto area=navigation_area(shifted);
    check(area.valid()&&area.x0==102&&area.x1==354&&area.z0==-78&&area.z1==46,"rectangular map bounds");
    const auto offset=navigation_waypoint({110,0,-60},{340,0,30},{},area);
    check(offset&&offset->x==340&&offset->z==30,"offset direct route");
    const auto around=navigation_waypoint({120,0,-20},{340,0,-20},{{200,-35,220,-5}},area);
    check(around&&area.contains(*around)&&nav_clear({120,0,-20},*around,{{200,-35,220,-5}}),"rectangular detour");
    NavSearchStats terrain_stats;
    const auto offset_terrain=navigation_waypoint({120,0,-20},{340,0,-20},{{200,-35,220,-5}},area,&shifted,&terrain_stats);
    check(terrain_stats.terrain_checks>0&&terrain_stats.terrain_checks<=terrain_stats.segment_checks&&terrain_stats.visited_nodes<=4225,"terrain route work bounded");
    check(offset_terrain&&area.contains(*offset_terrain)&&nav_clear({120,0,-20},*offset_terrain,{{200,-35,220,-5}})&&nav_terrain_clear(shifted,{120,0,-20},*offset_terrain),"terrain-aware rectangular detour");
    const auto offset_repeat=navigation_waypoint({120,0,-20},{340,0,-20},{{200,-35,220,-5}},area,&shifted);
    check(offset_repeat&&offset_repeat->x==offset_terrain->x&&offset_repeat->z==offset_terrain->z,"terrain-aware local start deterministic");
    NavTerrainCache offset_cache;
    NavSearchStats cold_cache,warm_cache;
    const std::vector<NavRect> offset_wall{{200,-35,220,-5}};
    const auto cold_route=navigation_waypoint({120,0,-20},{340,0,-20},offset_wall,area,&shifted,&cold_cache,&offset_cache);
    const auto warm_route=navigation_waypoint({120,0,-20},{340,0,-20},offset_wall,area,&shifted,&warm_cache,&offset_cache);
    check(cold_route&&warm_route&&cold_route->x==offset_terrain->x&&cold_route->z==offset_terrain->z&&warm_route->x==cold_route->x&&warm_route->z==cold_route->z,"cache preserves rectangular path");
    check(cold_cache.terrain_cache_hits==0&&warm_cache.terrain_cache_hits>0&&warm_cache.terrain_checks<warm_cache.segment_checks&&
          cold_cache.terrain_checks==warm_cache.terrain_checks+warm_cache.terrain_cache_hits&&cold_cache.visited_nodes==warm_cache.visited_nodes,"cache work parity");
    const std::vector<NavRect> changed_wall{{102,-35,354,-5}};
    check(!navigation_waypoint({120,0,-60},{340,0,20},changed_wall,area,&shifted,nullptr,&offset_cache),"warm terrain cache cannot bypass new obstacles");
    NavArea alternate=area;alternate.x1-=4;
    NavSearchStats alternate_stats;
    navigation_waypoint({120,0,-20},{340,0,-20},offset_wall,alternate,&shifted,&alternate_stats,&offset_cache);
    check(alternate_stats.terrain_cache_hits==0,"changed grid invalidates cache");
    // Terrain segment checks cover narrow water and exact triangle crossings.
    Ground lake;
    auto lake_field=Heightfield::create(33,33,-128,-128,8,std::vector<double>(33*33));
    check(bool(lake_field),"lake navigation fixture");
    lake.field=std::make_shared<Heightfield>(*lake_field);
    check(navigation_uses_terrain(lake)&&!navigation_uses_terrain(Ground{}),"large terrain policy");
    lake.water={{-8,-0.1,8,0.15,1}};
    check(lake.valid()&&!nav_terrain_clear(lake,{0,0,-12},{0,0,12}),"narrow deep water blocks segment");
    check(nav_terrain_clear(lake,{12,0,-12},{12,0,12}),"dry path beside water");
    const auto lake_route=navigation_waypoint({0,0,-12},{0,0,12},{},navigation_area(lake),&lake);
    check(lake_route&&nav_terrain_clear(lake,{0,0,-12},*lake_route)&&std::abs(lake_route->x)>8,"water detour");
    NavTerrainCache lake_cache;NavSearchStats lake_cold,lake_warm;
    const auto cached_lake=navigation_waypoint({0,0,-12},{0,0,12},{},navigation_area(lake),&lake,&lake_cold,&lake_cache);
    const auto warm_lake=navigation_waypoint({0,0,-12},{0,0,12},{},navigation_area(lake),&lake,&lake_warm,&lake_cache);
    check(cached_lake&&warm_lake&&cached_lake->x==lake_route->x&&cached_lake->z==lake_route->z&&warm_lake->x==cached_lake->x&&warm_lake->z==cached_lake->z&&lake_warm.terrain_cache_hits>0,"water detour cache parity");
    lake.water={{-128,-1,128,1,1}};
    NavSearchStats changed_water;
    check(!navigation_waypoint({0,0,-12},{0,0,12},{},navigation_area(lake),&lake,&changed_water,&lake_cache)&&changed_water.terrain_cache_hits==0,"water change invalidates passability");
    lake.height=2;
    const auto dry_after_height=navigation_waypoint({0,0,-12},{0,0,12},{},navigation_area(lake),&lake,nullptr,&lake_cache);
    check(dry_after_height&&dry_after_height->z==12,"off-grid direct ray checks changed height");
    lake.height=0;lake.water={{-8,-0.1,8,0.15,1}};
    lake.water.front().level=0.2;
    check(nav_terrain_clear(lake,{0,0,-12},{0,0,12}),"shallow ford allowed");
    lake.water.front().level=-1;
    check(nav_terrain_clear(lake,{0,0,-12},{0,0,12}),"dry rectangle allowed");
    lake.water={{-128,-1,128,1,1}};
    check(!navigation_waypoint({0,0,-12},{0,0,12},{},navigation_area(lake),&lake),"sealed water barrier");
    check(!nav_terrain_clear(lake,{0,0,-12},{0,0,129}),"terrain edge rejected");
    Ground ridge;
    std::vector<double> ridge_heights(33*33);
    for(unsigned z=0;z<33;++z)ridge_heights[z*33+16]=16;
    auto ridge_field=Heightfield::create(33,33,-128,-128,8,ridge_heights);
    check(bool(ridge_field),"ridge navigation fixture");
    ridge.field=std::make_shared<Heightfield>(*ridge_field);
    check(!nav_terrain_clear(ridge,{-12,0,0},{12,0,0}),"steep slopes block crossing");
    check(nav_terrain_clear(ridge,{-20,0,-10},{-20,0,10}),"level route allowed");
    check(!navigation_waypoint({-12,0,0},{12,0,0},{},navigation_area(ridge),&ridge),"sealed ridge barrier");
    {
        const std::array<Vec3,12> points{{{-128,0,-128},{128,0,128},{-12,0,0},{12,0,0},
            {0,0,-12},{0,0,12},{-8,0,-0.1},{8,0,0.15},{0,0,0},{0,0,129},
            {-4,2,4},{4,-2,-4}}};
        Ground shared_edge=lake;
        shared_edge.water={{-8,-8,0,8,0.35},{0,-8,8,8,0.36}};
        Ground raised=shared_edge;raised.height=0.01;
        Ground dry=lake;dry.water.clear();
        Ground shallow=lake;shallow.water.front().level=0.2;
        Ground narrow=lake;narrow.water={{-8,-0.1,8,0.15,1}};
        Ground sloped=ridge;sloped.water={{-8,-8,8,8,1}};
        check(shared_edge.valid()&&raised.valid()&&sloped.valid(),"terrain parity fixtures valid");
        const std::array<const Ground*,8> grounds{{&lake,&ridge,&shared_edge,&raised,&dry,&shallow,&narrow,&sloped}};
        for(const auto* ground:grounds)for(auto from:points)for(auto to:points)
            check(nav_terrain_clear(*ground,from,to)==reference_terrain_clear(*ground,from,to),"terrain ray legacy parity");
        const auto nan=std::numeric_limits<double>::quiet_NaN();
        check(!nav_terrain_clear(lake,{nan,0,0},{0,0,0}),"nonfinite terrain endpoint rejected");
        const auto huge=std::numeric_limits<double>::max();
        check(!nav_terrain_clear(Ground{}, {huge,0,0},{-huge,0,0}),"nonfinite delta rejected on flat ground");
        check(nav_terrain_clear(Ground{},{0,0,0},{1,0,1}),"flat ground unchanged");
    }
    auto direct=navigation_waypoint({0,0,0},{4,0,4},{});
    check(direct&&direct->x==4&&direct->z==4,"direct route");
    check(nav_escape_clear({2,0,0},{6,0,0},wall),"escape expanded obstacle");
    check(!nav_escape_clear({2,0,0},{-6,0,0},wall),"no reverse through obstacle");
    BotRecovery recovery;
    check(!recovery.update(0,{0,0,0},true,true),"initial sample");
    check(!recovery.update(119,{0,0,0},true,true),"no premature recovery");
    check(recovery.update(120,{0,0,0},true,true)&&recovery.attempts==1,"stuck reverse");
    check(recovery.update(140,{0,0,-0.2},true,true),"bounded reverse");
    check(!recovery.update(150,{0,0,-0.4},true,false),"obstruction cancels reverse");
    check(!recovery.update(151,{0,0,-0.4},true,true)&&!recovery.update(271,{0,0,-0.4},true,true),"retry cooldown");
    check(!recovery.update(272,{0,0,-0.4},false,true),"arrived resets recovery");
    auto d=cv::engineering::preset("pulse_rover");check(bool(d),"design");
    auto selection=Arena::create();
    check(selection&&selection->spawn(1,*d,{0,1,0})&&selection->spawn(2,*d,{0,1,12})&&selection->spawn(3,*d,{12,1,0})&&selection->spawn(4,*d,{-8,1,0}),"opponent fixture");
    check(selection->set_team(1,1)&&selection->set_team(4,1)&&selection->set_team(2,2)&&selection->set_team(3,2),"opponent teams");
    check(bot_opponent(*selection,1)==2&&bot_opponent(*selection,1,3)==3,"stable ties and target retention");
    check(bot_opponent(*selection,1,4)==2&&bot_opponent(*selection,99)==0,"allies and invalid self excluded");
    check(selection->disable_recovery_cab(2)&&bot_opponent(*selection,1,2)==3,"disabled opponent replaced");
    check(selection->remove(3)&&bot_opponent(*selection,1,3)==0,"no hostile target");
    BotNavigation changed;changed.opponent=2;changed.waypoint=Vec3{1,0,1};changed.next_plan=40;changed.reversing=true;
    changed.set_opponent(2);check(changed.waypoint&&changed.next_plan==40,"same target keeps navigation");
    changed.set_opponent(3);check(!changed.waypoint&&changed.next_plan==0&&!changed.reversing,"new target invalidates navigation");
    auto duel=MatchSession::create(*d,MatchMode::duel,1);
    check(duel&&duel->arena().vehicles().size()==2&&duel->stats().friendly_alive==1&&duel->stats().enemy_alive==1,"duel setup");
    check(duel->command("weapon_select","5")=="Match: select a pulse group in TOOLS","group bounds");
    const auto near=duel->vehicle().body().pose().center+Vec3{0,0,2};
    check(bot_drive(duel->vehicle(),near).brake&&!bot_drive(duel->vehicle(),near,0.8).brake,"detour uses smaller stop radius");
    const auto& enemy=*duel->arena().vehicle(2);
    const auto occupied=navigation_obstacles(duel->arena(),duel->vehicle());
    const auto ignored=navigation_obstacles(duel->arena(),duel->vehicle(),2);
    check(occupied.size()>ignored.size(),"other physical car is a navigation obstacle");
    check(!nav_clear(duel->vehicle().body().pose().center,enemy.body().pose().center,occupied),"dynamic destination occupied");
    check(nav_clear(duel->vehicle().body().pose().center,enemy.body().pose().center,ignored),"pursuit target exclusion");
    {
        const auto& arena=duel->arena();const auto& own=duel->vehicle();
        const auto ids=own.owned_bodies();std::vector<BodyId> visited;
        own.visit_owned_bodies([&](BodyId id){visited.push_back(id);});
        check(visited==std::vector<BodyId>(ids.begin(),ids.end()),"owned visit stable order");
        for(const auto& [id,body]:arena.world().bodies()){
            (void)body;check(own.owns_body(id)==ids.contains(id),"owned membership parity");
        }
        // Independent legacy obstacle builder: exact original traversal and arithmetic.
        const auto reference=[&](PlayerId excluded){
            const auto center=own.body().pose().center;double clearance=2.2;
            for(auto id:ids)if(const auto* body=arena.world().body(id))
                for(const auto& box:collider(*body).boxes){
                    const auto b=bounds(box);
                    clearance=std::max(clearance,std::hypot(std::max(std::abs(b.low.x-center.x),std::abs(b.high.x-center.x)),
                        std::max(std::abs(b.low.z-center.z),std::abs(b.high.z-center.z)))+0.3);
                }
            std::vector<NavRect> out;const bool terrain=navigation_uses_terrain(arena.ground());
            for(const auto& [id,box]:arena.world().obstacles()){
                (void)id;const auto b=bounds(box);
                if(!terrain&&(b.high.y<0.25||b.low.y>center.y+2.5))continue;
                out.push_back({b.low.x-clearance,b.low.z-clearance,b.high.x+clearance,b.high.z+clearance});
            }
            const auto* target=excluded?arena.vehicle(excluded):nullptr;
            const auto skip=target?target->owned_bodies():std::set<BodyId>{};
            for(const auto& [id,body]:arena.world().bodies()){
                if(ids.contains(id)||skip.contains(id))continue;
                const auto shape=collider(body);if(shape.boxes.empty())continue;
                auto b=bounds(shape.boxes.front());for(const auto& box:shape.boxes)b=unite(b,bounds(box));
                if(!terrain&&(b.high.y<0.25||b.low.y>center.y+2.5))continue;
                const auto motion=body.velocity()*0.25;
                out.push_back({b.low.x-clearance+std::min(0.0,motion.x),b.low.z-clearance+std::min(0.0,motion.z),
                    b.high.x+clearance+std::max(0.0,motion.x),b.high.z+clearance+std::max(0.0,motion.z)});
            }
            return out;
        };
        const auto equal_rects=[](const std::vector<NavRect>& a,const std::vector<NavRect>& b){
            return a.size()==b.size()&&std::equal(a.begin(),a.end(),b.begin(),[](const NavRect& x,const NavRect& y){
                return x.x0==y.x0&&x.z0==y.z0&&x.x1==y.x1&&x.z1==y.z1;
            });
        };
        std::vector<NavRect> reused(1,NavRect{999,999,999,999});
        navigation_obstacles_into(reused,arena,own);
        check(equal_rects(reused,reference(0))&&equal_rects(reused,occupied),"reused obstacles match legacy");
        const auto capacity=reused.capacity();
        navigation_obstacles_into(reused,arena,own,2);
        check(equal_rects(reused,reference(2))&&equal_rects(reused,ignored),"reused target exclusion");
        check(reused.capacity()==capacity,"obstacle buffer retained");
        navigation_obstacles_into(reused,arena,own,99);
        check(equal_rects(reused,reference(99))&&equal_rects(reused,occupied),"unknown target does not exclude");
        navigation_obstacles_into(reused,arena,own,1);
        check(equal_rects(reused,occupied),"self target does not change obstacles");
        check(reused.capacity()==capacity,"obstacle capacity after refill");
        const NavRect unit{0,0,1,1};
        check(NavSegment({0.5,0,-1},{0.5,0,2}).intersects(unit),"vertical slab");
        check(!NavSegment({-0.1,0,-1},{-0.1,0,2}).intersects(unit),"parallel outside slab");
        check(NavSegment({0,0,0},{0,0,0}).intersects(unit),"zero ray on corner");
        check(!NavSegment({2,0,2},{2,0,2}).intersects(unit),"zero ray outside");
        check(NavSegment({2,0,0.5},{-1,0,0.5}).intersects(unit),"reverse slab");
        check(NavSegment({-1,0,1},{0,0,1}).intersects(unit),"inclusive endpoint");
    }
    auto drive=bot_drive(duel->vehicle(),{0,1,0});check(drive.throttle>0&&std::abs(drive.steer)<0.1,"forward waypoint");
    check(duel->command("weapon_selected")=="Pulse requested","player activation");
    for(int i=0;i<120;++i)check(duel->tick({0,0,true}),"match tick");
    check(duel->stats().ticks==120&&duel->stats().result!=MatchResult::running&&duel->remaining()==0&&duel->stats().activations==1,"timeout and statistics");
    check(duel->tick({1,1,false})&&duel->stats().ticks==120,"terminal frozen");
    auto teams=MatchSession::create(*d,MatchMode::teams);check(teams&&teams->arena().vehicles().size()==4&&teams->arena().allies(1,3)&&!teams->arena().allies(1,2),"team setup");
    for(const auto& [id,v]:teams->arena().vehicles()){
        (void)id;check(rotate(v.body().pose().rotation,{0,0,1}).z>0.999,"legacy team spawn unchanged");
    }
    auto f=teams->advance(std::chrono::nanoseconds(8333334),{});check(f&&f->ticks==1&&!f->batches.boxes.empty(),"arena rendering");
    for(const auto& [id,nav]:teams->navigation())check(nav.opponent&&nav.opponent!=id&&!teams->arena().allies(id,nav.opponent),"team bots pursue opposing cars");
    const NavRect touching{1,1,2,2};
    check(nav_intersects({0,0,0},{1,0,1},touching)&&!nav_intersects({0,0,0},{0.99,0,1},touching),"inclusive obstacle clipping");
    check(nav_escape_clear({1.75,0,1.5},{3,0,1.5},{touching})&&!nav_escape_clear({0,0,0},{3,0,3},{touching}),"escape versus new obstacle");
    const auto highland_map=highland_battlefield();
    check(cv::maps::valid(highland_map)&&highland_map.terrain.nx==65&&highland_map.terrain.nz==65&&
        highland_map.terrain.spacing==4&&highland_map.objects.size()==24,"highland map and cover");
    const auto highland_ground=cv::maps::ground(highland_map);
    check(highland_ground&&highland_ground->water.size()==2&&highland_ground->water_at({84,0,0})&&
        !highland_ground->water_at({0,0,0}),"highland water and central corridor");
    for(unsigned z=0;z<65;++z)for(unsigned x=0;x<65;++x)
        check(highland_map.terrain.heights[z*65+x]==highland_map.terrain.heights[(64-z)*65+64-x],"rotational height parity");
    for(unsigned z=0;z<64;++z)for(unsigned x=0;x<64;++x)
        check(highland_map.terrain.materials[z*64+x]==highland_map.terrain.materials[(63-z)*64+63-x],"rotational material parity");
    for(auto p:highland_starts)check(highland_spawn_clear(*highland_ground,p),"dry level spawn pad");
    check(nav_terrain_clear(*highland_ground,{0,0,-64},{0,0,64})&&
        nav_terrain_clear(*highland_ground,{28,0,-64},{28,0,64})&&
        nav_terrain_clear(*highland_ground,{-28,0,-64},{-28,0,64}),"three dry routes");
    check(!MatchSession::create(*d,MatchMode::resource_duel,180,true),"unsupported large service objectives refused");
    check(inside_offline_zone(*highland_ground,{28,1,9},2,true)&&
        !inside_offline_zone(*highland_ground,{28,1,9.01},2,true)&&
        !inside_offline_zone(*highland_ground,{28,5,0},2,true),"large capture boundary and height");
    check(capture_bot_goal(2,true).x==0&&capture_bot_goal(3,true).x==28&&capture_bot_goal(4,true).x==-28,"distinct large objectives");
    auto large_zone_fixture=Arena::create(highland_map);
    check(large_zone_fixture&&large_zone_fixture->spawn(1,*d,{0,1,-4})&&large_zone_fixture->spawn(2,*d,{0,1,4})&&
        large_zone_fixture->spawn(3,*d,{28,1,0})&&large_zone_fixture->spawn(4,*d,{-28,1,0}),"large capture occupancy fixture");
    check(large_zone_fixture->set_team(1,1)&&large_zone_fixture->set_team(2,2)&&large_zone_fixture->set_team(3,1)&&large_zone_fixture->set_team(4,2),"large capture teams");
    cv::net::CaptureState large_score;
    large_score.step(offline_capture_mask(*large_zone_fixture,true));
    check(large_score.zone(0)==3&&large_score.zone(1)==2&&large_score.zone(2)==1&&large_score.first==1&&large_score.second==1,"large contested and exclusive scoring");
    check(large_zone_fixture->disable_recovery_cab(2),"large disabled occupant");
    large_score.step(offline_capture_mask(*large_zone_fixture,true));
    check(large_score.zone(0)==1&&large_score.first==3&&large_score.second==2,"large disabled car excluded");
    check(highland_capture_goal(*large_zone_fixture,4).x==-28,"surviving bot retains held zone");
    cv::render::Batches large_markers;
    cv::render::append_capture_markers(large_markers,*highland_ground,large_score,true);
    check(large_markers.boxes.size()==96,"three large terrain-following zone rings");
    auto large_capture=MatchSession::create(*d,MatchMode::capture,1,true);
    check(large_capture&&large_capture->highland()&&large_capture->capture_enabled(),"large capture session");
    for(const auto& [id,v]:large_capture->arena().vehicles())
        check(rotate(v.body().pose().rotation,{0,0,1}).z*(id%2?1.0:-1.0)>0.999,"capture facing parity");
    const auto* north=large_capture->arena().vehicle(2);
    const auto* south=large_capture->arena().vehicle(1);
    check(north&&south&&norm(north->body().pose().center-Vec3{-south->body().pose().center.x,south->body().pose().center.y,-south->body().pose().center.z})<1e-8,"mirrored starter centers");
    auto large_capture_frame=large_capture->advance(std::chrono::nanoseconds(8333334),{0,0,true},true);
    check(large_capture_frame&&large_capture_frame->ticks==1&&large_capture_frame->batches.boxes.size()>=96,"large capture render");
    for(unsigned i=1;i<120;++i)check(large_capture->tick({0,0,true}),"large capture physics");
    check(large_capture->stats().ticks==120&&large_capture->stats().result!=MatchResult::running,"large capture deadline");
    for(auto mode:{MatchMode::duel,MatchMode::teams}){
        auto large_match=MatchSession::create(*d,mode,1,true);
        check(large_match&&large_match->highland()&&large_match->arena().vehicles().size()==(mode==MatchMode::teams?4u:2u),"large match setup");
        check(large_match->stats().friendly_alive==(mode==MatchMode::teams?2u:1u)&&
            large_match->stats().enemy_alive==large_match->stats().friendly_alive,"large match roster");
        for(const auto& [id,v]:large_match->arena().vehicles()){
            const auto p=v.body().pose().center;
            const auto expected=highland_starts[id-1];
            check(std::hypot(p.x-expected.x,p.z-expected.z)<2,"large spawn position");
            const auto forward=rotate(v.body().pose().rotation,{0,0,1});
            check(std::abs(forward.z-(id%2?1.0:-1.0))<1e-9&&std::abs(forward.x)<1e-9,"large spawn faces opposing side");
            check(norm(v.body().previous_pose().center-p)<1e-9&&rotation_distance(v.body().previous_pose().rotation,v.body().pose().rotation)<1e-9,"spawn interpolation parity");
        }
        auto frame=large_match->advance(std::chrono::nanoseconds(8333334),{0,0,true},true);
        check(frame&&frame->ticks==1&&frame->replay_scene.has_value(),"large match scene");
        for(const auto& [id,nav]:large_match->navigation())
            check(nav.plans>0&&nav.waypoint&&nav.opponent&&!large_match->arena().allies(id,nav.opponent),"large bot route");
        for(unsigned i=1;i<120;++i)check(large_match->tick({0,0,true}),"large match physics");
        check(large_match->stats().ticks==120&&large_match->stats().result!=MatchResult::running,"large match deadline");
    }
    auto zone_fixture=Arena::create();
    check(zone_fixture&&zone_fixture->spawn(1,*d,{0,1,-4})&&zone_fixture->spawn(2,*d,{0,1,4})&&zone_fixture->spawn(3,*d,{-20,1,0})&&zone_fixture->spawn(4,*d,{20,1,0}),"physical zone occupancy fixture");
    check(zone_fixture->set_team(1,1)&&zone_fixture->set_team(2,2)&&zone_fixture->set_team(3,1)&&zone_fixture->set_team(4,2),"capture teams");
    cv::net::CaptureState zone_occupancy_score;zone_occupancy_score.step(offline_capture_mask(*zone_fixture));
    check(zone_occupancy_score.zone(0)==3&&zone_occupancy_score.zone(1)==1&&zone_occupancy_score.zone(2)==2&&zone_occupancy_score.first==1&&zone_occupancy_score.second==1,"contested zone scores neither team");
    check(zone_fixture->disable_recovery_cab(2),"disable zone participant");
    zone_occupancy_score.step(offline_capture_mask(*zone_fixture));
    check(zone_occupancy_score.zone(0)==1&&zone_occupancy_score.first==3&&zone_occupancy_score.second==2,"disabled participant does not occupy zone");
    auto zone_match=MatchSession::create(*d,MatchMode::capture,1);
    check(zone_match&&zone_match->capture_enabled()&&zone_match->arena().vehicles().size()==4&&zone_match->stats().friendly_alive==2&&zone_match->stats().enemy_alive==2,"offline capture setup");
    const auto zone_frame=zone_match->advance(std::chrono::nanoseconds(8333334),{0,0,true});
    check(zone_frame&&zone_frame->ticks==1&&zone_frame->batches.boxes.size()>=96,"capture ring presentation");
    for(unsigned i=1;i<120;++i)check(zone_match->tick({0,0,true}),"capture match tick");
    check(zone_match->stats().ticks==120&&zone_match->remaining()==0&&zone_match->stats().result!=MatchResult::running,"capture deadline");
    const auto frozen=zone_match->capture_state();
    check(zone_match->tick({1,1,false})&&zone_match->capture_state()==frozen&&zone_match->command("match_result").starts_with("MATCH RESULT\n"),"terminal capture freeze and result");
    auto free_match=MatchSession::create(*d,MatchMode::free_for_all,1);
    check(free_match&&free_match->free_for_all()&&free_match->arena().vehicles().size()==4&&free_match->stats().friendly_alive==1&&free_match->stats().enemy_alive==3,"free match setup");
    check(!free_match->service_enabled()&&!free_match->objectives()&&free_match->remaining()==1,"independent free match rules");
    for(PlayerId a=1;a<=4;++a)for(PlayerId b=1;b<=4;++b)if(a!=b)check(!free_match->arena().allies(a,b),"every car independent");
    check(!MatchSession::create(*d,MatchMode::free_for_all,0)&&!MatchSession::create(*d,MatchMode::free_for_all,601),"duration bounds");
    auto first_frame=free_match->advance(std::chrono::nanoseconds(8333334),{0,0,true});
    check(first_frame&&first_frame->ticks==1&&!first_frame->batches.boxes.empty(),"free match rendering");
    for(const auto& [id,nav]:free_match->navigation())check(nav.opponent&&nav.opponent!=id,"independent bot opponent");
    for(unsigned i=1;i<120;++i)check(free_match->tick({0,0,true}),"free match tick");
    check(free_match->stats().ticks==120&&free_match->remaining()==0&&free_match->stats().result==MatchResult::draw,"multiple survivors draw at deadline");
    check(free_match->tick({1,1,false})&&free_match->stats().ticks==120&&free_match->command("match_result").starts_with("MATCH RESULT\nDRAW\t120\t"),"free match terminal record");
    auto friendly=Arena::create();check(friendly&&friendly->spawn(1,*d,{0,1,0})&&friendly->spawn(2,*d,{0,1,12}),"friendly fixture");
    check(friendly->set_team(1,1)&&friendly->set_team(2,1)&&!friendly->set_team(99,1)&&friendly->fire_group(1,1),"team request");
    auto report=friendly->step();check(report&&report->vehicles.at(1).pulse_hits==0&&report->vehicles.at(2).damage_events==0,"friendly pulse blocked");
    auto wb=cv::editor::Workbench::create();check(wb&&wb->command("edit")=="OK EDIT"&&wb->command("preset","pulse_rover")=="OK"&&
          wb->command("match_duel")=="OK PLAY"&&wb->match().has_value(),"workbench match");
    check(wb->command("edit")=="OK EDIT"&&!wb->match(),"return from duel");
    for(const auto invalid:{"0","601","1.5","null","[]","bad"})
        check(wb->command("match_free",invalid)=="Invalid match duration"&&wb->editing()&&!wb->match(),"invalid duration preserves editor");
    check(wb->command("match_free","60")=="OK PLAY"&&wb->match()->free_for_all()&&wb->match()->remaining()==60,"configured free match command");
    check(wb->command("edit")=="OK EDIT"&&!wb->match()&&wb->command("match_free")=="OK PLAY"&&wb->match()->remaining()==180,"default free match duration");
    check(wb->command("edit")=="OK EDIT"&&!wb->match()&&wb->command("match_highland_duel")=="OK PLAY"&&wb->match()->highland(),"large duel menu command");
    check(wb->command("edit")=="OK EDIT"&&!wb->match()&&wb->command("match_highland_teams")=="OK PLAY"&&wb->match()->highland()&&wb->match()->arena().vehicles().size()==4,"large teams menu command");
    check(wb->command("edit")=="OK EDIT"&&!wb->match()&&wb->command("match_highland_capture")=="OK PLAY"&&wb->match()->highland()&&wb->match()->capture_enabled(),"large capture menu command");
    check(wb->command("edit")=="OK EDIT"&&!wb->match()&&wb->command("match_capture")=="OK PLAY"&&wb->match()->capture_enabled()&&wb->match()->remaining()==180,"capture menu command");
    check(wb->command("edit")=="OK EDIT"&&!wb->match()&&wb->command("match_resource")=="OK PLAY"&&wb->match()->resource_enabled(),"resource menu command");
    check(wb->command("edit")=="OK EDIT"&&!wb->match()&&wb->command("match_race_sprint")=="OK PLAY"&&wb->match()->racing()&&wb->match()->race_gates()==3,"sprint menu command");
    check(wb->command("edit")=="OK EDIT"&&!wb->match()&&wb->command("match_race_slalom")=="OK PLAY"&&wb->match()->race_gates()==5,"slalom menu command");
    check(wb->command("edit")=="OK EDIT"&&!wb->match()&&wb->command("match_race_mixed")=="OK PLAY"&&wb->match()->race_gates()==5&&wb->match()->ground().sample({0,0,14}).surface==Surface::ice,"mixed race menu command");
    check(wb->command("edit")=="OK EDIT"&&!wb->match()&&wb->command("match_race_circuit")=="OK PLAY"&&wb->match()->circuit()&&wb->match()->race_gates()==12,"circuit race menu command");
    check(wb->command("edit")=="OK EDIT"&&!wb->match()&&wb->command("play")=="OK PLAY","normal mode restored");
    check(duel->command("match_result").starts_with("MATCH RESULT\n"),"terminal result");
    for(auto mode:{MatchMode::race_sprint,MatchMode::race_slalom,MatchMode::race_mixed,MatchMode::race_circuit}){
        auto race=MatchSession::create(*d,mode,1);
        check(race&&race->racing()&&race->arena().vehicles().size()==2&&race->countdown()==360&&race->remaining()==1,"race setup");
        check(race->command("weapon_selected")=="Equipment disabled in racing"&&race->command("weapon_group","1")=="Equipment disabled in racing"&&race->command("equipment_list")=="EQUIPMENT\n","race equipment disabled");
        const auto start=race->vehicle().body().pose().center;
        auto frame=race->advance(std::chrono::nanoseconds(8333334),{1,1,false});
        check(frame&&frame->ticks==1&&!frame->batches.boxes.empty(),"countdown frame");
        for(unsigned i=1;i<360;++i)check(race->tick({1,1,false}),"countdown tick");
        check(race->countdown()==0&&race->stats().ticks==0&&norm(race->vehicle().body().pose().center-start)<1e-8,"countdown freezes physics and timer");
        for(unsigned i=0;i<120;++i)check(race->tick({0,0,true}),"race physical tick");
        check(race->stats().ticks==120&&race->remaining()==0&&race->stats().result!=MatchResult::running&&race->stats().activations==0,"race deadline and no activation");
        const auto row=race->command("match_result");
        const auto expected=std::string("MATCH RESULT\nRACE1\t")+race_id(mode)+"\t"+race->status()+"\t120\t"+
            std::to_string(race->racers()[0].checkpoints)+"\t"+std::to_string(race->racers()[1].checkpoints)+"\t0\t0";
        check(row==expected&&race->tick({1,1,false})&&race->stats().ticks==120&&race->command("match_result")==row,"race terminal record frozen");
    }
    check(!MatchSession::create(*d,MatchMode::race_sprint,181),"race duration upper limit");
    auto resource_match=MatchSession::create(*d,MatchMode::resource_duel,1);
    check(resource_match&&resource_match->resource_enabled()&&resource_match->service_enabled()&&resource_match->stats().credits==25,"resource match setup");
    for(unsigned slot=0;slot<4;++slot)check(resource_match->arena().world().obstacles().contains(1300+slot),"physical supply crate");
    check(resource_match->command("match_service")=="No repair or reserve refill needed"&&resource_match->stats().credits==25,"full stock service free");
    check(resource_match->advance(std::chrono::nanoseconds(8333334),{0,0,true}).has_value(),"resource scene");
    for(unsigned i=1;i<120;++i)check(resource_match->tick({0,0,true}),"resource match ticks");
    check(resource_match->stats().result!=MatchResult::running&&resource_match->command("match_service")=="Match finished; return to EDIT to restart","terminal supply service refused");
    auto reserve_fixture=Vehicle::create_hybrid(*d);
    check(reserve_fixture&&reserve_fixture->restock_reserve(8)==0,"initial reserve cap");
    const auto initial_stock=reserve_fixture->weapon_states().front().reserve;
    check(reserve_fixture->fire_group(1)&&reserve_fixture->step(1.0/120)&&reserve_fixture->reload_group(1),"reserve fixture activation");
    for(unsigned i=0;i<240;++i)check(bool(reserve_fixture->step(1.0/120)),"reserve reload tick");
    check(reserve_fixture->weapon_states().front().reserve+1==initial_stock&&reserve_fixture->restock_reserve(8)==1&&reserve_fixture->weapon_states().front().reserve==initial_stock&&reserve_fixture->restock_reserve(8)==0,"reserve refill cap and no duplication");
    auto unsafe_service=Arena::create();
    check(unsafe_service&&unsafe_service->spawn(1,*d,resource_station(1))&&resource_service_safe(*unsafe_service,1),"safe pad");
    check(unsafe_service->spawn(2,*d,{0,1,-6})&&!resource_service_safe(*unsafe_service,1),"nearby rival blocks service");
    auto service=MatchSession::create(*d,MatchMode::service_duel);
    check(service&&service->service_enabled()&&service->stats().credits==100&&service->command("match_result")=="Finish the match first","service match");
    check(service->command("match_service").starts_with("Stop on")&&service->stats().credits==100,"no charge at full health");
    auto repaired=Vehicle::create_hybrid(*d);
    check(bool(repaired),"repair vehicle");
    const auto part=d->blocks.parts.front().id;
    check(repaired->hit_part(part,10),"damage");
    const double damaged=repaired->damage().health(part);
    check(std::abs(repaired->repairable_damage()-10)<1e-6,"repair quote");
    check(repaired->repair_attached(5)>4.99&&repaired->damage().health(part)>damaged,"bounded repair");
    check(repaired->repair_attached(100)>4.99&&repaired->damage().health(part)==1&&repaired->repair_attached(5)==0,"repair cap");
    Damage destroyed=*Damage::create(d->blocks);
    check(destroyed.hit(part,10000)&&destroyed.repair(part,100)==0&&destroyed.health(part)==0,"no resurrection");
    auto shop=Arena::create();check(shop&&shop->spawn(1,*d,{0,1,0}),"service arena");
    check(shop->service(1,{100,1,0},25)==0&&shop->service(99,{0,1,0},25)==0,"station and player checks");
    check(shop->prepare_service_damage(1)&&shop->vehicle(1)->repairable_damage()>0,"actual damage for service");
    const auto quote=shop->vehicle(1)->repairable_damage();
    check(shop->service(1,{100,1,0},25)==0&&std::abs(shop->vehicle(1)->repairable_damage()-quote)<1e-6,"remote repair refused");
    const auto pad=shop->vehicle(1)->body().pose().center;
    check(shop->service(1,pad,25)>0&&shop->vehicle(1)->repairable_damage()<quote,"physical service at pad");
    check(combined_match_result(true,0,cv::maps::Result::running,false,true)==MatchResult::running,"elimination alone insufficient");
    check(combined_match_result(true,1,cv::maps::Result::success,false,true)==MatchResult::running,"route alone insufficient");
    check(combined_match_result(true,0,cv::maps::Result::success,false,true)==MatchResult::win,"combined victory");
    check(combined_match_result(true,0,cv::maps::Result::success,true,true)==MatchResult::loss,"deadline");
    check(combined_match_result(true,0,cv::maps::Result::success,false,false)==MatchResult::loss,"integrity");
    auto patrol=MatchSession::create(*d,MatchMode::patrol,1);
    check(patrol&&patrol->objectives()&&patrol->objective_total()==5&&patrol->stats().enemy_alive==2&&!patrol->career_record(),"patrol setup");
    for(unsigned i=0;i<120;++i)check(patrol->tick({0,0,true}),"patrol NPC physics");
    check(patrol->navigation().size()==2&&patrol->navigation().at(2).plans>0,"NPC route planning");
    check(patrol->stats().result==MatchResult::loss&&patrol->career_record()->starts_with("COMBINED\tTIMEOUT\t"),"combined timeout record");
    check(patrol->command("match_result")=="Record combined result in mission results","no duplicate combat record");
    auto armed=cv::engineering::preset("armed_tow");check(bool(armed),"armed tow draft");
    auto freight=MatchSession::create(*armed,MatchMode::freight);
    check(freight&&freight->objective_total()==6&&freight->arena().world().body(1200),"contested freight setup");
    check(freight->command("equipment_list").find("winch")!=std::string::npos,"freight equipment");
    auto winch=*freight->vehicle().first_winch();
    check(freight->command("winch_attach",std::to_string(winch))=="Cargo attached"&&freight->vehicle().cargo_attached(1200),"physical freight pickup");
    for(unsigned i=0;i<15;++i)check(freight->tick({0,0,true}),"freight NPC physics");
    check(freight->objectives()->completed()==1&&!freight->career_record(),"pickup only");
    check(freight->advance(std::chrono::nanoseconds(8333334),{}).has_value(),"combined rendering");
    std::cout<<"match rules, repair, NPC controls and session checks passed\n";
}
