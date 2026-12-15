#include "workbench.h"
#include <iostream>
#include <cstdlib>
using namespace cv::physics;
using namespace std::chrono_literals;
namespace en=cv::engineering;
namespace maps=cv::maps;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
    {
        const double half_pi=std::acos(-1.0)*0.5;
        const double q=std::sqrt(0.5);
        en::ArticulationGeometry g{2,0,{{0,1,1,2,{},{0,1,0},half_pi}},
            {{0,10,{{q,0,-q},{0.035,0.035,0.035}}},{1,11,{{1,0,0},{0.035,0.035,0.035}}}},{}};
        const auto samples=en::scan_articulation_travel(g.groups,g.root,g.joints,g.solids,g.wheels);
        check(samples&&samples->blocked_groups.empty(),"three poses miss intermediate overlap");
        auto proof=en::scan_articulation_clearance(g);
        check(proof&&proof->blocked_pairs==1&&proof->blocked_parts.contains({10,11}),"interval finds intermediate overlap");
        g.solids.front().shape.center={4,0,0};
        proof=en::scan_articulation_clearance(g);
        check(proof&&proof->clear_pairs==1&&proof->unresolved_pairs==0,"distant shape continuously clear");
        g.solids.front().shape.center={q,0,-q};
        proof=en::scan_articulation_clearance(g,50000,0);
        check(proof&&proof->unresolved_pairs==1&&proof->depth_limited&&proof->unresolved_parts.contains({10,11}),"limited refinement identifies unresolved parts");
        proof=en::scan_articulation_clearance(g,0);
        check(proof&&proof->unresolved_pairs==1&&proof->budget_limited&&proof->evaluations==0,"limited budget never claims clear");
        g.solids.front().part=1;g.solids.back().part=2;
        proof=en::scan_articulation_clearance(g);
        check(proof&&proof->evaluations==0&&proof->clear_pairs==0,"intentional mating pair excluded");
        g.solids.resize(1);g.solids[0]={0,10,{{2*q,-0.1,-2*q},{0.04,0.04,0.04}}};
        WheelState w;w.id=99;w.mount={2,0,0};w.rest=0.1;w.travel=0.025;
        g.wheels={{1,w}};
        proof=en::scan_articulation_clearance(g);
        check(proof&&proof->blocked_wheels.contains(99)&&proof->blocked_wheel_parts.contains({99,10}),"intermediate wheel stroke overlap with part identity");
        // Common ancestor motion cannot change a pair's separation.
        g.groups=3;g.joints.push_back({1,2,3,4,{1,0,0},{1,0,0},half_pi});
        g.wheels.clear();g.solids={{1,10,{{1,0,0},{0.1,0.1,0.1}}},
            {2,11,{{1,3,0},{0.1,0.1,0.1}}}};
        proof=en::scan_articulation_clearance(g);
        check(proof&&proof->clear_pairs==1&&proof->blocked_pairs==0,"shared ancestor cancels");
        const auto pose=en::travel_pose_fraction(3,0,g.joints,{0.5,-0.5});
        check(pose&&norm((*pose)[1].point({1,0,0})-(*pose)[2].point({1,0,0}))<1e-8,"fractional nested pivot");
        check(!en::travel_pose_fraction(3,0,g.joints,{0.5,2}),"fraction beyond stop rejected");
        g.solids.front().shape.half.x=-1;
        check(!en::scan_articulation_clearance(g),"invalid envelope rejected");
        // Wide rotations around parallel X axes leave the X projection
        // fixed, even with long arms. Certify the lateral gap at depth zero.
        en::ArticulationGeometry parallel{3,0,
            {{0,1,1,2,{-1,0,0},{1,0,0},half_pi},{0,2,3,4,{1,0,0},{-1,0,0},half_pi}},
            {{1,10,{{-1,0,10},{0.5,0.5,0.5}}},{2,11,{{1,0,10},{0.5,0.5,0.5}}}},{}};
        proof=en::scan_articulation_clearance(parallel,50000,0);
        check(proof&&proof->clear_pairs==1&&proof->evaluations==1,"parallel axes preserve lateral gap");
        parallel.joints[1].axis={0,1,0};
        proof=en::scan_articulation_clearance(parallel,50000,0);
        check(proof&&proof->unresolved_pairs==1,"nonparallel motion cannot claim fixed lateral gap");
        std::vector<bool> invariant(2);
        en::travel_invariant_axes(g.joints,{0,1},0,invariant);
        check(invariant[0]&&!invariant[1],"nonparallel ancestor rotates descendant axis");
        invariant.assign(2,false);
        en::travel_invariant_axes(g.joints,{0,1},1,invariant);
        check(!invariant[0]&&invariant[1],"fixed common ancestor removed from bound");
    }
    {
        const double half_pi=std::acos(-1.0)*0.5;
        const std::vector<en::TravelJoint> chain{
            {0,1,1,2,{0,0,0},{0,1,0},half_pi},
            {1,2,3,4,{1,0,0},{1,0,0},half_pi}};
        check(en::travel_samples(1).size()==3&&en::travel_samples(2).size()==9&&
              en::travel_samples(4).size()==81&&en::travel_samples(5).size()==11,"bounded joint pose coverage");
        const auto pose=en::travel_pose(3,0,chain,{1,1});
        check(pose&&norm((*pose)[1].point({1,0,0})-Vec3{0,0,-1})<1e-8,"parent hinge transforms pivot");
        check(norm((*pose)[2].point({1,0,0})-(*pose)[1].point({1,0,0}))<1e-8,"child pivot remains attached");
        check(norm((*pose)[2].point({1,1,0})-Vec3{1,0,-1})<1e-8,"nested rotations compose");
        check(!en::travel_pose(3,0,{chain[1],chain[0]},{1,1}),"reject invalid parent order");
        const std::vector<en::TravelJoint> joint{chain.front()};
        WheelState w;w.id=99;w.mount={2,0,0};w.rest=0.1;w.travel=0.025;
        const std::vector<en::TravelWheel> tires{{1,w}};
        const std::vector<en::TravelSolid> fixture{
            {0,10,{{0,0,-1},{0.1,0.1,0.1}}},
            {1,11,{{1,0,0},{0.1,0.1,0.1}}},
            {0,12,{{0,-0.1,-2},{0.1,0.1,0.1}}}};
        auto scan=en::scan_articulation_travel(2,0,joint,fixture,tires);
        check(scan&&scan->poses==3&&scan->blocked_groups.contains({0,1})&&scan->blocked_wheels.contains(99),"lock pose detects group and tire conflicts");
        auto clear=fixture;clear[0].shape.center={5,0,0};clear[2].shape.center={6,0,0};
        scan=en::scan_articulation_travel(2,0,joint,clear,tires);
        check(scan&&scan->poses==3&&scan->blocked_groups.empty()&&scan->blocked_wheels.empty(),"sampled clear fixture");
        auto mating=fixture;mating[0].part=1;mating[1].part=2;
        scan=en::scan_articulation_travel(2,0,joint,mating,tires);
        check(scan&&scan->blocked_groups.empty()&&scan->blocked_wheels.contains(99),"exclude only mating solids");
        scan=en::scan_articulation_travel(2,0,joint,fixture,tires,6);
        check(scan&&scan->poses==1&&scan->budget_limited&&scan->candidate_checks==6,"budget stops between complete poses");
        scan=en::scan_articulation_travel(2,0,joint,fixture,tires,0);
        check(scan&&scan->poses==0&&scan->budget_limited,"no false coverage on exhausted budget");
    }
    {
        std::vector<WheelState> wheels;
        for(double z:{-1.,0.,1.})for(double x:{-2.,2.}){
            WheelState w;w.owner=1;w.mount={x,0,z};w.spring=100;wheels.push_back(w);
        }
        auto rows=en::static_axles(wheels,{},600);
        check(rows&&rows->size()==3,"three axle estimates");
        for(const auto& row:*rows)check(row.wheels==2&&std::abs(row.kg-200)<1e-8,"balanced axle");
        rows=en::static_axles(wheels,{0,0,0.2},600);
        double total=0,moment=0;check(bool(rows),"offset estimate");
        for(const auto& row:*rows){total+=row.kg;moment+=row.kg*row.z;}
        check(std::abs(total-600)<1e-8&&std::abs(moment-120)<1e-8&&rows->back().kg>rows->front().kg,"force and moment balance");
        check(!en::static_axles(wheels,{0,0,2},600),"negative reactions rejected");
        wheels.front().rest+=0.1;check(!en::static_axles(wheels,{},600),"unequal contact height rejected");
        wheels.front().rest-=0.1;wheels.front().owner=2;check(!en::static_axles(wheels,{},600),"multiple bodies rejected");
    }
    {
        std::vector<WheelState> wheels;
        for(double z:{-1.,1.})for(double x:{-2.,2.}){
            WheelState w;w.owner=1;w.mount={x,0,z};w.rest=0.6;w.travel=0.24;wheels.push_back(w);
        }
        const std::vector<Aabb> solids{{{-1.5,-0.5,-1.5},{1.5,1.5,1.5}}};
        const auto c=en::clearance_envelope(wheels,solids);
        check(c&&std::abs(c->rest-0.59)<1e-9&&std::abs(c->compressed-0.35)<1e-9&&std::abs(c->extended-0.83)<1e-9,"clearance physical tire radius and stroke");
        check(c->approach>49&&c->approach<51&&std::abs(c->approach-c->departure)<1e-9,"symmetric approach/departure");
        check(c->breakover>60&&c->breakover<62,"two axle symmetric crest");
        auto middle=wheels;auto middle_wheel=wheels.front();middle_wheel.mount.z=0;middle.push_back(middle_wheel);
        auto shorter=en::clearance_envelope(middle,solids);
        check(shorter&&shorter->breakover>c->breakover,"intermediate axle reduces crest span");
        auto raised=wheels;for(auto& w:raised)w.rest+=0.2;
        const auto high=en::clearance_envelope(raised,solids);
        check(high&&std::abs(high->rest-c->rest-0.2)<1e-9&&high->approach>c->approach&&high->breakover>c->breakover,"lift increases envelope");
        raised.front().rest+=0.1;check(!en::clearance_envelope(raised,solids),"unequal nominal planes rejected");
        raised=wheels;raised.front().owner=2;check(!en::clearance_envelope(raised,solids),"articulated envelope rejected");
        check(!en::clearance_envelope(wheels,{}),"empty solid envelope rejected");
        auto rover=en::preset("rover");check(bool(rover),"clearance report fixture");
        auto s=en::inspect(*rover);
        check(s&&s->clearance&&std::abs(s->clearance->rest-0.59)<1e-9,"rover nominal clearance");
        check(cv::editor::design_report(*rover).find("Nominal clearance (m):")!=std::string::npos,"clearance report exposed");
        check(s->blocked_wheel_strokes&&s->blocked_wheel_strokes->empty(),"rover clear neutral wheel strokes");
        check(cv::editor::design_report(*rover).find("Blocked wheel strokes: 0")!=std::string::npos,"stroke report exposed");
        auto wheel=wheels.front();
        const std::vector<Box> clear{{{0,0,0},{0.5,0.5,0.5}}};
        const std::vector<Box> blocked{{wheel.mount-Vec3{0,0.6,0},{0.12,0.1,0.1}}};
        const auto free=en::wheel_stroke_blocked(wheel,clear),hit=en::wheel_stroke_blocked(wheel,blocked);
        check(free&&!*free&&hit&&*hit,"full stroke geometry detects interference");
        const std::vector<Box> turning{{wheel.mount+Vec3{0.30,-0.6,0.25},{0.035,0.08,0.035}}};
        const auto neutral=en::wheel_stroke_blocked(wheel,turning);
        const auto left_right=en::sampled_steering_stroke_blocked(wheel,turning,0.72);
        check(neutral&&!*neutral&&left_right&&*left_right,"steering lock reveals obstruction absent at neutral");
        const auto clear_turn=en::sampled_steering_stroke_blocked(wheel,clear,0.72);
        check(clear_turn&&!*clear_turn,"clear sampled steering");
        const auto certified=en::steering_envelope_clear(wheel,clear,0.72);
        const auto obstructed=en::steering_envelope_clear(wheel,turning,0.72);
        check(certified&&*certified&&obstructed&&!*obstructed,"conservative steering envelope");
        check(!en::steering_envelope_clear(wheel,clear,NAN),"invalid envelope angle");
        check(s->uncertified_steering_strokes.has_value(),"uncertified report available");
        check(cv::editor::design_report(*rover).find("Uncertified steering strokes:")!=std::string::npos,"uncertified report exposed");
        check(!en::sampled_steering_stroke_blocked(wheel,clear,-0.1),"invalid steering range rejected");
        check(s->blocked_steering_strokes.has_value(),"steering report available");
        check(cv::editor::design_report(*rover).find("Blocked steering strokes:")!=std::string::npos,"steering report exposed");
        auto differential=*rover;
        for(auto& p:differential.blocks.parts)if(p.kind=="cab")p.settings["transmission"]["steering_mode"]=std::string("differential");
        auto diff=Vehicle::create_hybrid(differential);check(bool(diff),"differential steering fixture");
        for(const auto& w:diff->wheels())check(diff->wheel_steering_limit(w)==0,"differential no hub steering");
        wheel.travel=-1;check(!en::wheel_stroke_blocked(wheel,blocked),"invalid stroke rejected");
    }
    {
        std::vector<WheelState> wheels;
        for(double z:{-1.,1.})for(double x:{-2.,2.}){
            WheelState w;w.owner=1;w.mount={x,0,z};w.mass_share=100;w.spring=12000;w.travel=0.24;w.rest=0.6;w.max_force=8000;wheels.push_back(w);
        }
        auto loads=en::static_wheels(wheels,{-0.4,0,0},400);
        check(loads&&loads->size()==4,"per-wheel load solution");
        double total=0,moment=0;for(std::size_t i=0;i<wheels.size();++i){total+=(*loads)[i].kg;moment+=(*loads)[i].kg*wheels[i].mount.x;}
        check(std::abs(total-400)<1e-8&&std::abs(moment+160)<1e-8&&(*loads)[0].kg>(*loads)[1].kg,"per-wheel mass and moment conservation");
        const auto advice=en::suspension_advice(wheels[0],100);
        check(advice&&std::abs(advice->sag-0.08175)<1e-9&&advice->spring_percent==114&&advice->damping_percent==100&&!advice->limited,"balanced spring advice");
        const auto heavy=en::suspension_advice(wheels[0],1000);
        check(heavy&&heavy->spring_percent==150&&heavy->damping_percent==150&&heavy->limited&&heavy->bottomed&&heavy->force_limited,"overload warnings and bounded advice");
        check(!en::suspension_advice(wheels[0],0)&&!en::suspension_advice(wheels[0],NAN),"invalid advisory load");
        auto rover=en::preset("rover");check(bool(rover),"advice report fixture");
        const auto before=*rover;const auto s=en::inspect(*rover);
        check(s&&s->suspension.size()==6&&*rover==before,"read-only advisory coverage");
        check(cv::editor::design_report(*rover).find("Spring / damping suggestion (%)")!=std::string::npos,"advice report exposed");
    }
    {
        auto d=en::preset("sprung_bogie");check(bool(d),"sprung bogie recipe");
        const auto s=en::inspect(*d);
        check(s&&s->playable&&s->groups==2&&s->wheels==6&&s->links==10,"sprung bogie diagnostics");
        check(!s->clearance&&!s->axle_estimate&&s->suspension.empty()&&!s->articulation_travel,"no invented kinematics for flex-only bogie");
        check(s->flex_geometry_rows.size()==10,"all flexible links reported");
        check(s->narrow_flex_groups&&*s->narrow_flex_groups==0,"both axle groups have non-collinear anchors");
        check(!en::spread_flex_anchors({{0,0,0},{1,0,0},{2,0,0},{1,0,0}}),"collinear repeated anchors");
        check(en::spread_flex_anchors({{0,0,0},{1,0,0},{0,1,0}}),"spread anchors");
        auto narrow=*d;narrow.flex.resize(6);narrow.nodes.resize(4);
        const auto old=en::inspect(narrow);
        check(old&&old->narrow_flex_groups&&*old->narrow_flex_groups==2,"original collinear geometry identified");
        for(const auto& f:s->flex_geometry_rows){
            if(f.kind==cv::frame::FlexKind::spring)check(std::abs(f.spring_force)<1e-8&&!f.rupture_risk,"unloaded spring geometry");
            else check(std::abs(f.extension+0.25)<1e-8&&!f.rope_taut,"droop restraint slack");
        }
        auto f=d->flex.front();f.rest=1;f.stiffness=1000;f.max_force=200;f.break_force=300;
        const auto stretched=en::flex_geometry(f,{0,0,0},{2,0,0}),compressed=en::flex_geometry(f,{0,0,0},{0.5,0,0});
        check(stretched&&stretched->spring_force==1000&&stretched->force_limited&&stretched->rupture_risk,"tension warning");
        check(compressed&&compressed->spring_force==-500&&compressed->rupture_risk,"compression warning");
        check(!en::flex_geometry(f,{0,0,0},{0,0,0}),"invalid link distance");
        check(cv::editor::design_report(*d).find("Nominal spring force (N):")!=std::string::npos,"flex geometry report");
        check(cv::editor::design_report(*d).find("Wheel groups with collinear link anchors: 0")!=std::string::npos,"anchor geometry report");
        auto bytes=cv::frame::encode_json(*d);cv::frame::Design copy;
        check(bytes&&cv::frame::decode_json(*bytes,copy)&&copy==*d,"bogie canonical roundtrip");
    }
    {
        auto d=en::preset("independent_rear");check(bool(d),"independent rear recipe");
        auto bytes=cv::frame::encode_json(*d);cv::frame::Design copy;
        check(bytes&&cv::frame::decode_json(*bytes,copy)&&copy==*d,"independent rear roundtrip");
        auto v=Vehicle::create_hybrid(copy,{0,5,0});
        check(v&&v->owned_bodies().size()==3&&v->wheels().size()==6,"two independent arm bodies");
        check(v->world().actuators().size()==2&&v->world().springs().size()==4,"two pivots and four flexible links");
        std::set<BodyId> hubs;
        unsigned legacy=0;
        for(const auto& w:v->wheels()){
            if(w.explicit_hub){
                hubs.insert(w.owner);
                check(w.attached&&!w.driven&&w.rest==cv::domain::hub_compliance.rest&&w.travel==cv::domain::hub_compliance.travel,"hub fixed contact range");
                check(std::abs(w.spring-w.mass_share*400)<1e-8,"hub contact stiffness");
            }else ++legacy;
        }
        check(hubs.size()==2&&legacy==4&&!hubs.contains(v->root_id()),"independent wheel ownership");
        for(const auto& j:v->world().actuators())check(j.force==0&&j.a==v->root_id()&&hubs.contains(j.b),"unpowered hinge topology");
        for(int k=0;k<4;++k){
            const auto& link=v->world().springs()[k];
            check(link.a==v->root_id()&&hubs.contains(link.b),"spring damper topology");
            check(k%2==0?link.stiffness==2600&&link.damping==0:link.stiffness==0&&link.damping==240,"independent settings");
        }
        for(int tick=0;tick<30;++tick)check(bool(v->step(1.0/120)),"independent suspension tick");
        for(const auto& j:v->world().actuators())check(!j.broken&&j.motor_work==0,"passive hinges intact");
        for(const auto& s:v->world().springs())check(!s.broken&&std::isfinite(s.force),"flex links finite");
        auto diag=en::inspect(copy);check(diag&&diag->playable&&diag->groups==3,"independent design diagnostics");
        check(diag->articulation_travel&&diag->articulation_travel->joints==2&&diag->articulation_travel->poses==9,"independent arm travel diagnostics");
        check(diag->articulation_clearance&&diag->articulation_clearance->clear_pairs>0,"independent continuous diagnostics");
    }
    {
        auto d=en::preset("guided_steering");check(bool(d),"guided steering recipe");
        auto bytes=cv::frame::encode_json(*d);cv::frame::Design copy;
        check(bytes&&cv::frame::decode_json(*bytes,copy)&&copy==*d,"guided steering roundtrip");
        auto v=Vehicle::create_hybrid(copy,{0,8,0});
        check(v&&v->owned_bodies().size()==5&&v->wheels().size()==6,"guided steering five bodies");
        check(v->world().actuators().size()==4&&v->world().springs().size()==4,"two suspension and two steering joints");
        std::set<BodyId> arms,knuckles;
        for(const auto& joint:v->world().actuators()){
            if(joint.force==0){check(joint.a==v->root_id(),"root passive pivot");arms.insert(joint.b);}
            else knuckles.insert(joint.b);
        }
        check(arms.size()==2&&knuckles.size()==2,"independent arms and knuckles");
        for(const auto& joint:v->world().actuators())if(joint.force>0)
            check(arms.contains(joint.a)&&knuckles.contains(joint.b),"knuckle follows arm");
        unsigned guided=0;
        for(const auto& wheel:v->wheels())if(wheel.physical_steering){
            ++guided;check(wheel.driven&&wheel.explicit_hub&&wheel.steer_factor==-1&&knuckles.contains(wheel.owner),"local driven rear steering wheel");
        }
        check(guided==2,"two guided wheels");
        unsigned batteries=0;
        for(const auto& part:copy.blocks.parts)if(part.kind=="battery_light"){
            ++batteries;
            check(part.anchor.y==0&&part.anchor.z==-4,"in-line battery clears passive pivot");
            auto pivot=std::find_if(copy.blocks.parts.begin(),copy.blocks.parts.end(),[&](const auto& p){
                return p.kind=="steering_pivot"&&p.anchor==cv::domain::Cell{part.anchor.x,0,-5};
            });
            check(pivot!=copy.blocks.parts.end()&&v->part_owner(part.id)==v->part_owner(pivot->id),"battery directly powers pivot on arm");
        }
        check(batteries==2,"two local steering batteries");
        double steering_energy=0,steering_work=0;
        for(int tick=0;tick<30;++tick){
            auto report=v->step(1.0/120,{0.25,0.5,false});
            check(report&&report->motor_force>0,"guided steering runtime");
            for(const auto& wheel:v->wheels())if(wheel.physical_steering)
                check(wheel.angle==0&&wheel.drive_request>0,"real wheel group propulsion without proxy yaw");
            for(const auto& m:v->mechanism_states()){steering_energy+=m.energy;steering_work+=m.work;}
        }
        check(steering_energy>0&&steering_work>0,"both energy and mechanical work required for steering");
        for(const auto& m:v->mechanism_states())check(m.automatic&&m.target<0&&m.work<=m.energy*actuator_joules_per_energy+1e-7,"rear opposite funded steering");
        check(v->mechanism_states().size()==2,"both steering joints survive");
        for(const auto& joint:v->world().actuators())check(!joint.broken,"guided joint intact");
        auto diag=en::inspect(copy);check(diag&&diag->playable&&diag->groups==5&&diag->steering==4,"guided diagnostics");
        check(diag->articulation_travel&&diag->articulation_travel->joints==4&&diag->articulation_travel->poses==81&&
            !diag->articulation_travel->budget_limited&&!diag->articulation_travel->single_axis_only,"guided combined physical poses");
        check(diag->articulation_clearance&&diag->articulation_clearance->clear_pairs>0&&
            diag->articulation_clearance->evaluations<=50000,"guided bounded continuous diagnostics");
        const auto report=cv::editor::design_report(copy);
        check(report.find("Continuous unresolved pairs: ")!=std::string::npos,"continuous report exposes uncertainty");
        check(report.find("Authored joint poses checked: 81 / 81")!=std::string::npos&&
              report.find("no continuous clearance guarantee")!=std::string::npos,"honest travel report");
        check(cv::editor::compare_designs(copy,copy).find("Articulated group overlaps")!=std::string::npos,"travel comparison");
        check(copy==*d,"travel inspection leaves draft unchanged");
    }
    // Measured exploratory acceptance, not a declaration of road readiness.
    // Preserve actual failures in the output instead of tuning limits blindly.
    for(auto key:{"independent_rear","guided_steering"}){
        auto d=en::preset(key);check(bool(d),"suspension road fixture");
        const auto diag=en::inspect(*d);check(diag&&diag->articulation_clearance,"suspension conflict inventory");
        const auto& proof=*diag->articulation_clearance;
        const auto name=[&](auto id){
            for(const auto& p:d->blocks.parts)if(p.id==id)return p.kind;
            return std::string("unknown");
        };
        std::cout<<"SUS-CLEARANCE "<<key<<" clear="<<proof.clear_pairs<<" blocked="<<proof.blocked_pairs
                 <<" unresolved="<<proof.unresolved_pairs<<" evaluations="<<proof.evaluations<<'\n';
        for(auto [a,b]:proof.blocked_parts)std::cout<<"SUS-PART "<<key<<" #"<<a<<" "<<name(a)<<" / #"<<b<<" "<<name(b)<<'\n';
        for(auto [a,b]:proof.blocked_wheel_parts)std::cout<<"SUS-WHEEL "<<key<<" #"<<a<<" "<<name(a)<<" / #"<<b<<" "<<name(b)<<'\n';
        for(auto [a,b]:proof.unresolved_parts)std::cout<<"SUS-UNCERTAIN-PART "<<key<<" #"<<a<<" "<<name(a)<<" / #"<<b<<" "<<name(b)<<'\n';
        for(auto [a,b]:proof.unresolved_wheel_parts)std::cout<<"SUS-UNCERTAIN-WHEEL "<<key<<" #"<<a<<" "<<name(a)<<" / #"<<b<<" "<<name(b)<<'\n';
        // Do not admit a known interfering stock recipe. Unresolved pairs
        // stay visible separately; they are not counted as proven clear.
        check(proof.blocked_pairs==0,"stock suspension must have no detected interference");
        auto v=Vehicle::create_hybrid(*d);check(bool(v),"road runtime");
        Ground gravel;gravel.base=Surface::gravel;
        unsigned loaded_ticks=0,all_contact_ticks=0,broken_ticks=0;
        double max_speed=0,min_up=1,max_rear_angle=0;
        for(int i=0;i<720;++i){
            const DriverInput input=i<240?DriverInput{}:(i<600?DriverInput{0.35,i<420?0.35:-0.35,false}:DriverInput{0,0,true});
            const auto report=v->step(1.0/120,input,gravel);
            check(bool(report)&&std::isfinite(report->speed),"finite loaded suspension tick");
            const double up=rotate(v->body().pose().rotation,{0,1,0}).y;
            check(std::isfinite(up)&&finite(v->body().pose().center),"finite loaded chassis pose");
            min_up=std::min(min_up,up);max_speed=std::max(max_speed,std::abs(report->speed));
            unsigned contacts=0,explicit_contacts=0;
            for(const auto& w:v->wheels())if(w.contact){++contacts;if(w.explicit_hub)++explicit_contacts;}
            if(explicit_contacts)++loaded_ticks;
            if(contacts==6)++all_contact_ticks;
            bool broken=false;
            for(const auto& joint:v->world().actuators())broken=broken||joint.broken;
            for(const auto& link:v->world().springs())broken=broken||link.broken;
            if(broken)++broken_ticks;
            for(const auto& m:v->mechanism_states()){
                check(std::isfinite(m.position),"finite loaded steering position");
                max_rear_angle=std::max(max_rear_angle,std::abs(m.position));
            }
        }
        std::cout<<"SUS-ROAD "<<key<<" ticks=720 explicit_contact_ticks="<<loaded_ticks
                 <<" all_contact_ticks="<<all_contact_ticks<<" broken_ticks="<<broken_ticks
                 <<" max_speed_mps="<<max_speed<<" min_up="<<min_up<<" rear_angle_rad="<<max_rear_angle
                 <<" final_speed_mps="<<norm(v->body().velocity())<<'\n';
        check(broken_ticks==0&&all_contact_ticks>=600&&min_up>0.9&&max_speed>0.3,"stock flat gravel load baseline");
        if(std::string_view(key)=="guided_steering")check(max_rear_angle>0.04,"loaded steering actually moves");
        // Terrain under the entire chassis: a shallow staggered pair of
        // ridges, not a teleported vehicle or a synthetic wheel force.
        std::vector<double> heights;
        for(int z=0;z<33;++z)for(int x=0;x<17;++x){
            const double px=double(x)-8,pz=double(z)-16;
            const double ridge=std::max(0.0,1.0-std::abs(pz-2.0)/2.0);
            const double rear=std::max(0.0,1.0-std::abs(pz+4.0)/2.0);
            heights.push_back(0.18*(px>=0?ridge:rear));
        }
        auto field=Heightfield::create(17,33,-8,-16,1,std::move(heights));
        check(bool(field),"staggered ridge heightfield");
        Ground uneven;uneven.base=Surface::gravel;uneven.field=std::make_shared<Heightfield>(std::move(*field));
        auto obstacle=Vehicle::create_hybrid(*d);check(bool(obstacle),"uneven ground runtime");
        unsigned support_ticks=0,damaged_ticks=0;
        double minimum_up=1,peak_articulation=0,peak_speed=0;
        const auto start=obstacle->body().pose().center;
        for(int i=0;i<960;++i){
            const DriverInput input=i<240?DriverInput{}:(i<840?DriverInput{0.65,0,false}:DriverInput{0,0,true});
            const auto report=obstacle->step(1.0/120,input,uneven);
            check(bool(report)&&std::isfinite(report->speed)&&finite(obstacle->body().pose().center),"finite uneven terrain tick");
            minimum_up=std::min(minimum_up,rotate(obstacle->body().pose().rotation,{0,1,0}).y);
            peak_speed=std::max(peak_speed,std::abs(report->speed));
            if(std::any_of(obstacle->wheels().begin(),obstacle->wheels().end(),[](const auto& w){return w.explicit_hub&&w.contact;}))++support_ticks;
            bool broken=false;
            for(std::size_t k=0;k<obstacle->world().actuators().size();++k){
                const auto& joint=obstacle->world().actuators()[k];
                broken=broken||joint.broken;
                if(!joint.broken&&joint.force==0)peak_articulation=std::max(peak_articulation,std::abs(obstacle->world().actuator_position(k)));
            }
            for(const auto& link:obstacle->world().springs())broken=broken||link.broken;
            if(broken)++damaged_ticks;
        }
        std::cout<<"SUS-UNEVEN "<<key<<" ticks=960 support_ticks="<<support_ticks<<" broken_ticks="<<damaged_ticks
                 <<" max_speed_mps="<<peak_speed<<" min_up="<<minimum_up<<" passive_angle_rad="<<peak_articulation
                 <<" displacement_m="<<norm(obstacle->body().pose().center-start)<<'\n';
        // Exploratory obstacle results are recorded before setting strict
        // acceptance thresholds; no claim that the full course is crossed.
    }
    for(auto key:{"rover","tow","carrier","crane"}){
        auto d=en::preset(key);check(bool(d),key);
        auto s=en::inspect(*d);check(s&&s->playable&&s->mass>0&&s->wheels==6&&s->driven==4&&s->steering==2,"diagnostics");
        auto v=Vehicle::create_hybrid(*d);check(bool(v),"preset runtime");
        for(const auto& w:v->wheels())check(w.radius==cv::domain::wheel_radius&&w.rest>=0.45-1e-9&&w.attached,"preset raised and mechanically attached");
        double mass=0;for(auto id:v->owned_bodies())mass+=1/v->world().body(id)->inverse_mass();
        check(std::abs(s->mass-mass)<1e-6,"mass parity");
        auto bytes=cv::frame::encode_json(*d);cv::frame::Design copy;
        check(bytes&&cv::frame::decode_json(*bytes,copy)&&copy==*d,"preset roundtrip");
        check(s->heat_modules>0&&s->radiators==0&&s->heat_without_radiator==s->heat_modules,"uncooled module diagnostic");
        if(std::string_view(key)=="rover")check(s->axle_estimate&&s->axle_estimate->size()==3,"rover static axles");
        if(std::string_view(key)=="crane"){
            check(!s->axle_estimate&&!s->articulation_travel,"legacy articulated static estimate unavailable");
            check(s->groups==2&&s->mechanisms==3,"crane equipment");
            auto m=v->mechanism_states();check(m.size()==1&&v->mechanism_fraction(m[0].part,0.6),"lift");
            for(int i=0;i<240;++i)check(bool(v->step(1.0/120)),"lift tick");
            check(v->actuator_position(m[0].part).value_or(0)>0.3,"lift travel");
        }
    }
    {
        auto cooled=en::preset("rover");check(bool(cooled),"cooled fixture");
        check(cv::domain::add_part(cooled->blocks,"radiator",{1,1,0})==cv::domain::Fault::none,"radiator placement");
        auto stats=en::inspect(*cooled);
        check(stats&&stats->playable&&stats->radiators==1&&stats->radiator_draw==2&&stats->heat_without_radiator==0,"same-body radiator diagnostic");
    }
    for(auto key:{"compact","offroad","electric","heavy_hauler"}){
        auto draft=en::preset(key);check(bool(draft),key);
        auto stats=en::inspect(*draft);auto runtime=Vehicle::create_hybrid(*draft);
        check(stats&&stats->playable&&runtime&&stats->groups==1,"new preset admission");
        const std::string_view kind=key;
        check(stats->wheels==(kind=="compact"?4u:kind=="heavy_hauler"?8u:6u)&&stats->steering==2,"new preset wheel counts");
        if(kind=="offroad"||kind=="heavy_hauler")for(const auto& wheel:runtime->wheels())check(wheel.offroad,"offroad tires");
        if(kind=="electric"||kind=="heavy_hauler"){
            check(stats->radiators==1&&stats->heat_without_radiator==0&&runtime->energy().circuit_count()==1,"connected cooling and power");
            check(stats->storage==300&&stats->generation==32,"preset energy capacity");
        }
        if(kind=="heavy_hauler")check(runtime->first_winch().has_value(),"hauler winch");
        const auto bytes=cv::frame::encode_json(*draft);cv::frame::Design copy;
        check(bytes&&cv::frame::decode_json(*bytes,copy)&&copy==*draft,"new preset roundtrip");
        for(int i=0;i<120;++i)check(bool(runtime->step(1.0/120,{0.4,0,false})),"new preset drive tick");
    }
    // A conservative offroad factory setting must still provide real lift,
    // while leaving higher custom settings available to player-built vehicles.
    {
        auto stock=en::preset("offroad");check(bool(stock),"offroad lift fixture");
        // Compare with the previous layout, not a different mass or tire set.
        auto old_layout=*stock;
        for(auto& p:old_layout.blocks.parts){
            if(p.kind=="motor_heavy")p.kind="block";
            else if(p.kind=="block"&&p.anchor.x==0&&p.anchor.y==1&&p.anchor.z==1)p.kind="motor_heavy";
        }
        const auto current=en::inspect(*stock),prior=en::inspect(old_layout);
        check(current&&prior&&current->playable&&prior->playable,"both offroad layouts valid");
        check(current->mass==prior->mass&&current->motor_power==prior->motor_power&&current->parts==prior->parts,"preserve mass power and part count");
        check(current->wheelbase==prior->wheelbase&&current->track==prior->track,"preserve wheel geometry");
        check(current->center.y<prior->center.y-0.1&&std::abs(current->center.z)<std::abs(prior->center.z),"lower and central motor mass");
        check(current->support_valid&&prior->support_valid&&current->support_margin>prior->support_margin,"improved static support margin");
        auto low=*stock,high=*stock;
        for(auto& p:low.blocks.parts)if(cv::domain::is_wheel(p))p.settings["wheel_config"]["ride_height"]=0.0;
        for(auto& p:high.blocks.parts)if(cv::domain::is_wheel(p))p.settings["wheel_config"]["ride_height"]=40.0;
        auto a=Vehicle::create_hybrid(low),b=Vehicle::create_hybrid(*stock),c=Vehicle::create_hybrid(high);
        check(a&&b&&c&&a->wheels().size()==6&&b->wheels().size()==6&&c->wheels().size()==6,"offroad height variants admitted");
        for(std::size_t i=0;i<b->wheels().size();++i){
            const auto& base=a->wheels()[i];const auto& tuned=b->wheels()[i];const auto& custom=c->wheels()[i];
            check(std::abs(tuned.rest-base.rest-0.20)<1e-9&&std::abs(custom.rest-base.rest-0.40)<1e-9,"factory and custom physical drop");
            check(base.radius==tuned.radius&&tuned.radius==custom.radius&&base.travel==tuned.travel&&tuned.travel==custom.travel,"unchanged tire radius and suspension stroke");
            check(base.spring==tuned.spring&&tuned.spring==custom.spring&&base.damping==tuned.damping&&tuned.damping==custom.damping,"height independent of spring and damping");
            check(base.attached&&tuned.attached&&custom.attached,"all variants retain support attachment");
        }
        for(int i=0;i<480;++i){
            check(bool(a->step(1.0/120))&&bool(b->step(1.0/120)),"offroad height settle tick");
        }
        const auto lift=b->body().world_point({0,0,0}).y-a->body().world_point({0,0,0}).y;
        check(lift>0.15&&lift<0.25,"factory offroad measured flat-ground clearance");
        for(const auto& w:b->wheels())check(w.contact,"factory offroad settled wheel support");
        // Accelerate and brake through real tire forces on gravel; no pose
        // resets, artificial stabilization or disabling collision.
        Ground gravel;gravel.base=Surface::gravel;
        unsigned ticks=0;
        while(norm(b->body().velocity())<5.0&&ticks<1800){
            check(bool(b->step(1.0/120,{1,0,false},gravel)),"offroad acceleration tick");
            ++ticks;
        }
        check(norm(b->body().velocity())>=5.0,"reach route cruising speed before braking");
        for(int i=0;i<240;++i){
            check(bool(b->step(1.0/120,{0,0,true},gravel)),"offroad emergency brake tick");
            check(rotate(b->body().pose().rotation,{0,1,0}).y>0.5,"no nose-over under emergency braking");
        }
        check(norm(b->body().velocity())<0.5,"emergency braking stops");
        for(const auto& w:b->wheels())check(w.contact,"wheel support after braking");
    }
    check(!en::preset("unknown"),"unknown preset");
    check(en::inspect(cv::frame::Design{}).has_value()&&!en::inspect(cv::frame::Design{})->playable,"incomplete diagnostics");
    for(bool lift:{false,true}){
        auto map=en::yard(lift);auto bytes=maps::encode(map);maps::Definition decoded;
        check(bytes&&bytes->find("\"version\":5")!=std::string::npos&&maps::decode(*bytes,decoded)&&maps::encode(decoded)==bytes,"regulated yard v5 roundtrip");
        auto legacy=map;legacy.rules={};auto old=maps::encode(legacy);maps::Definition old_decoded;
        check(old&&old->find("\"version\":2")!=std::string::npos&&maps::decode(*old,old_decoded)&&maps::encode(old_decoded)==old,"legacy yard v2 roundtrip");
        auto invalid=map;invalid.goals[0].body=0;check(!maps::valid(invalid),"cargo required");
        auto d=en::preset(lift?"crane":"tow");check(d&&cv::play::Session::from_map(map,*d),"yard playable");
    }
    auto d=en::preset("tow");auto v=Vehicle::create_hybrid(*d);check(bool(v),"tow");
    check(v->add_prop({1000,PropKind::crate,{0,1.8,-5},{0.5,0.5,0.5},20,{}}),"cargo");
    maps::Definition map;
    map.goals={{1000,{0,1.8,-5},2,2,100,0,maps::CargoCondition::attached},
               {1000,{0,1.8,-5},2,2,100,0,maps::CargoCondition::released}};
    maps::Mission mission(map);
    check(mission.tick(*v,1.0/120)==maps::Result::running&&mission.completed()==0,"no pickup without cable");
    auto id=v->first_winch();check(id&&v->winch_attach(*id,1000),"attach");
    check(mission.tick(*v,1.0/120)==maps::Result::running&&mission.completed()==1,"pickup");
    check(mission.tick(*v,1.0/120)==maps::Result::running&&mission.completed()==1,"no completion while bound");
    check(v->winch_release(*id)&&mission.tick(*v,1.0/120)==maps::Result::success,"unload");
    auto w=cv::editor::Workbench::create();check(w&&w->command("edit")=="OK EDIT","edit");
    const auto initial=w->design();
    check(w->command("preset","crane")=="OK"&&w->command("design_stats").starts_with("DESIGN STATS\n"),"library");
    check(w->command("undo")=="OK"&&w->design()==initial,"undo preset");
    check(w->command("preset","tow")=="OK"&&w->command("map_delivery")=="Engineering mission selected"&&w->command("play")=="OK PLAY","delivery session");
    auto f=w->advance(8333334ns,{});check(f&&w->mission()&&w->mission()->active_goal(),"active goal render");
    std::cout<<"engineering presets and cargo goals passed\n";
}
