#include "workbench.h"
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <iomanip>
#include <vector>

using namespace cv::physics;
using namespace cv::play;

namespace {
void require(bool ok,const char* message){
    if(!ok){std::cerr<<message<<'\n';std::exit(1);}
}
using Clock=std::chrono::steady_clock;
double elapsed_ms(Clock::time_point begin){
    return std::chrono::duration<double,std::milli>(Clock::now()-begin).count();
}
double percentile(std::vector<double> sorted,double fraction){
    if(sorted.empty())return 0;
    std::sort(sorted.begin(),sorted.end());
    const auto index=static_cast<std::size_t>(std::ceil(fraction*double(sorted.size())))-1;
    return sorted[index];
}
void cache_lifecycle(){
    auto ground=cv::maps::ground(highland_battlefield());
    require(bool(ground),"cache lifecycle ground");
    NavTerrainCache cache;NavSearchStats stats;
    require(cache.edge_slots()==0,"idle cache allocates no grid");
    const auto area=navigation_area(*ground);
    const Vec3 from{0,0,-64},goal{0,0,64};
    require(bool(navigation_waypoint(from,goal,{},area,&*ground,&stats,&cache))&&cache.edge_slots()==0,"direct path leaves cache unallocated");
    const NavArea small{-4,-4,4,4};const Vec3 a{-4,0,-4},b{4,0,-4};
    cache.prepare(*ground,small,2,2);
    require(cache.edge_slots()==16,"cache allocates only actual grid");
    const bool expected=nav_terrain_clear(*ground,a,b);
    stats={};require(cache.clear(*ground,0,0,a,b,&stats)==expected&&stats.terrain_checks==1,"cold edge exact");
    stats={};require(cache.clear(*ground,0,0,a,b,&stats)==expected&&stats.terrain_cache_hits==1,"warm edge exact");
    ground->height+=1;cache.prepare(*ground,small,2,2);stats={};
    require(cache.clear(*ground,0,0,a,b,&stats)==nav_terrain_clear(*ground,a,b)&&stats.terrain_cache_hits==0&&stats.terrain_checks==1,"ground height invalidates edge");
    ground->field=std::make_shared<Heightfield>(*ground->field);cache.prepare(*ground,small,2,2);stats={};
    require(cache.clear(*ground,0,0,a,b,&stats)==nav_terrain_clear(*ground,a,b)&&stats.terrain_checks==1,"new field identity invalidates edge");
    NavTerrainCache moved=std::move(cache);
    stats={};require(moved.clear(*ground,0,0,a,b,&stats)==nav_terrain_clear(*ground,a,b)&&stats.terrain_cache_hits==1,"move preserves valid edge");
    cache.prepare(*ground,small,2,2);require(cache.edge_slots()==16,"moved-from cache can prepare again");
    cache.prepare(*ground,area,65,65);require(cache.edge_slots()==16900,"maximum cache grid allocation");
    cache.prepare(*ground,area,66,65);require(cache.edge_slots()==0,"oversized grid rejected");
    stats={};require(cache.clear(*ground,0,0,a,b,&stats)==nav_terrain_clear(*ground,a,b)&&stats.terrain_checks==1,"unprepared cache falls back to exact test");
    cache.prepare(*ground,small,2,2);stats={};
    require(cache.clear(*ground,-1,0,a,b,&stats)==nav_terrain_clear(*ground,a,b)&&stats.terrain_checks==1,"invalid edge index falls back to exact test");
    std::cout<<"HIGHLAND_LOAD cache_object_bytes="<<sizeof(NavTerrainCache)<<" max_edge_slots=16900\\n";
}
void route_baseline(){
    auto ground=cv::maps::ground(highland_battlefield());
    require(bool(ground),"Highland load ground");
    const auto area=navigation_area(*ground);
    const Vec3 from{0,0,-64},goal{0,0,64};
    const std::vector<NavRect> wall{{-16,-4,16,4}};
    NavSearchStats initial;
    const auto first=navigation_waypoint(from,goal,wall,area,&*ground,&initial);
    require(first&&nav_clear(from,*first,wall)&&nav_terrain_clear(*ground,from,*first),"Highland detour fixture");
    require(initial.terrain_checks>0&&initial.visited_nodes>0&&initial.visited_nodes<=4225,"Highland route budget");
    std::vector<double> times;
    NavTerrainCache route_cache;std::vector<double> cached_times;
    std::uint64_t exact_checks=0,cache_hits=0;
    for(unsigned iteration=0;iteration<24;++iteration){
        NavSearchStats stats;
        const auto begin=Clock::now();
        const auto next=navigation_waypoint(from,goal,wall,area,&*ground,&stats);
        times.push_back(elapsed_ms(begin));
        require(next&&next->x==first->x&&next->z==first->z,"repeatable Highland route");
        require(stats.segment_checks==initial.segment_checks&&stats.terrain_checks==initial.terrain_checks&&
                stats.start_candidates==initial.start_candidates&&stats.visited_nodes==initial.visited_nodes&&
                stats.queued_nodes==initial.queued_nodes,"repeatable Highland work");
        NavSearchStats cached_stats;const auto cached_begin=Clock::now();
        const auto cached=navigation_waypoint(from,goal,wall,area,&*ground,&cached_stats,&route_cache);
        cached_times.push_back(elapsed_ms(cached_begin));
        require(cached&&cached->x==first->x&&cached->z==first->z&&cached_stats.visited_nodes==initial.visited_nodes&&
                cached_stats.queued_nodes==initial.queued_nodes&&cached_stats.segment_checks==initial.segment_checks&&
                cached_stats.terrain_checks+cached_stats.terrain_cache_hits==initial.terrain_checks,"cached Highland parity");
        exact_checks+=cached_stats.terrain_checks;cache_hits+=cached_stats.terrain_cache_hits;
    }
    require(cache_hits>exact_checks,"warm Highland cache avoids most exact checks");
    std::cout<<"HIGHLAND_LOAD cached_route p50_ms="<<percentile(cached_times,0.5)<<" p95_ms="<<percentile(cached_times,0.95)
             <<" exact_checks="<<exact_checks<<" cache_hits="<<cache_hits<<'\n';
    NavSearchStats sealed;
    require(!navigation_waypoint(from,goal,{{-126,-4,126,4}},area,&*ground,&sealed)&&
            sealed.visited_nodes==sealed.queued_nodes&&sealed.queued_nodes<=4225,"sealed terrain search terminates");
    std::cout<<"HIGHLAND_LOAD route repeats="<<times.size()<<" p50_ms="<<percentile(times,0.5)
             <<" p95_ms="<<percentile(times,0.95)<<" segments="<<initial.segment_checks
             <<" terrain_checks="<<initial.terrain_checks<<" start_candidates="<<initial.start_candidates
             <<" visited="<<initial.visited_nodes<<" sealed_visited="<<sealed.visited_nodes<<'\n';
}
void match_baseline(const cv::frame::Design& design,MatchMode mode,const char* name){
    auto session=MatchSession::create(design,mode,5,true);
    require(session&&session->highland(),"Highland load session");
    cv::diagnostics::WorldTickMetrics physics;
    std::vector<double> times;times.reserve(600);
    unsigned over_budget=0;
    for(unsigned tick=0;tick<600&&session->stats().result==MatchResult::running;++tick){
        const auto begin=Clock::now();
        require(session->tick({0,0,true},&physics),"Highland simulation tick");
        const auto ms=elapsed_ms(begin);times.push_back(ms);
        if(ms>1000.0/120.0)++over_budget;
        require(session->stats().ticks==std::uint64_t(tick)+1,"Highland tick progression");
        for(const auto& [id,vehicle]:session->arena().vehicles()){
            (void)id;
            require(finite(vehicle.body().pose().center)&&finite(vehicle.body().velocity()),"Highland finite state");
        }
    }
    require(!times.empty()&&physics.count==times.size()&&session->stats().result!=MatchResult::running,"Highland load completed");
    std::uint64_t plans=0,blocked=0,segments=0,terrain=0,visited=0,hits=0;
    unsigned peak_nodes=0;
    for(const auto& [id,nav]:session->navigation()){
        (void)id;
        require(nav.work.searches==nav.plans&&nav.blocked<=nav.plans,"actual bot search accounting");
        require(nav.work.max_visited<=4225&&nav.work.max_queued<=4225&&nav.work.max_segments<=6*4225+100,"per-search work bound");
        plans+=nav.plans;blocked+=nav.blocked;segments+=nav.work.segments;
        terrain+=nav.work.terrain;visited+=nav.work.visited;hits+=nav.work.terrain_cache_hits;
        peak_nodes=std::max(peak_nodes,nav.work.max_visited);
    }
    require(plans>0&&segments>=plans&&terrain>0&&hits>0&&terrain+hits<=segments,"Highland actual bot navigation observed");
    std::cout<<"HIGHLAND_LOAD match="<<name<<" ticks="<<times.size()<<" p50_ms="<<percentile(times,0.5)
             <<" p95_ms="<<percentile(times,0.95)<<" p99_ms="<<percentile(times,0.99)
             <<" max_ms="<<*std::max_element(times.begin(),times.end())<<" over_8_33ms="<<over_budget
             <<" plans="<<plans<<" blocked="<<blocked<<" segments="<<segments<<" terrain_checks="<<terrain
             <<" visited="<<visited<<" peak_nodes="<<peak_nodes<<" terrain_cache_hits="<<hits;
    physics.write(std::cout);std::cout<<'\n';
}
}
int main(){
    std::cout<<std::fixed<<std::setprecision(3);
    cache_lifecycle();
    route_baseline();
    const auto design=cv::engineering::preset("pulse_rover");
    require(bool(design),"Highland load design");
    match_baseline(*design,MatchMode::duel,"duel");
    match_baseline(*design,MatchMode::teams,"teams");
    match_baseline(*design,MatchMode::capture,"capture");
}
