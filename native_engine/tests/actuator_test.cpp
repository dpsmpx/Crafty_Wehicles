#include "render_links.h"
#include "frame_json.h"
#include <cstdlib>
#include <iostream>
using namespace cv::physics;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
Body cube(Vec3 position){
    cv::domain::Cluster c;c.properties.mass=12;c.properties.inertia={2,2,2,0,0,0};c.shapes.push_back({1,{0,0,0},12});
    auto b=Body::create(c,position);check(bool(b),"cube");return std::move(*b);
}
constexpr double dt=1.0/120;
static void physical_steering(){
    cv::frame::Design draft;auto& b=draft.blocks;
    const auto add=[&](const char* kind,cv::vehicle::Cell c,unsigned yaw=0){
        const auto id=b.next_id;
        check(cv::domain::add_part(b,kind,c,yaw)==cv::domain::Fault::none,"steering fixture part");
        return id;
    };
    add("cab",{0,1,0});b.parts.back().settings["transmission"]["tire_model"]=std::string("rotational");
    add("motor",{0,1,1});add("block",{0,1,-1});
    for(int x:{-1,1})for(int z:{-1,1})add("wheel_drive",{x,1,z});
    const auto pivot=add("steering_pivot",{0,1,2});
    b.parts.back().settings["suspension_joint"]={{"angle_deg",25.0},{"joint_strength",150.0}};
    const auto knuckle=add("steering_knuckle",{0,1,3},2);
    const auto wheel=add("wheel_drive",{1,1,3});
    const auto local_motor=add("motor",{0,1,4});
    const auto battery=add("battery_large",{0,2,2});
    auto bytes=cv::frame::encode_json(draft);cv::frame::Design loaded;
    check(bytes&&cv::frame::decode_json(*bytes,loaded)&&loaded==draft,"steering roundtrip");
    for(bool reverse:{false,true}){
        auto v=Vehicle::create_hybrid(loaded,{0,12,0},reverse);
        check(v&&v->world().body_count()==2&&v->world().actuators().size()==1,"physical knuckle runtime");
        v->collision_damage(false);
        check(v->part_owner(knuckle)==v->part_owner(wheel)&&v->part_owner(wheel)==v->part_owner(local_motor)&&
              v->part_owner(pivot)!=v->part_owner(wheel),"local motor ownership");
        const auto find_wheel=[&]()->const WheelState&{
            return *std::find_if(v->wheels().begin(),v->wheels().end(),[&](const auto& w){return w.id==wheel;});
        };
        check(find_wheel().explicit_hub&&find_wheel().physical_steering&&find_wheel().steering&&
              v->wheel_steering_limit(find_wheel())==0,"no double steering");
        check(v->mechanism_states().size()==1&&v->mechanism_states()[0].automatic&&!v->set_actuator_target(pivot,0.1),"driver only steering");
        const double initial=v->energy().charge(battery);
        double work=0;
        for(int tick=0;tick<60;++tick){
            const auto report=v->step(dt,{0.25,1,false});check(bool(report),"powered steering tick");
            const auto states=v->mechanism_states();
            check(states.size()==1,"steering intact");
            const auto& state=states.front();
            check(state.work<=state.energy*actuator_joules_per_energy+1e-7,"steering work funded");
            check(find_wheel().angle==0&&find_wheel().drive_request>0&&report->motor_force>650,"local drive no proxy yaw");
            work+=state.work;
        }
        check(work>0&&v->energy().charge(battery)<initial&&v->world().actuator_position(0)>0.05,"real powered steering motion");
        check(v->world().actuator_position(0)<=25*std::acos(-1.0)/180+0.03,"physical steering stop");
        for(int tick=0;tick<70;++tick)check(bool(v->step(dt,{0,-1,false})),"steering reversal");
        check(!v->world().actuators()[0].broken&&v->world().actuator_position(0)<-0.05,"physical steering reverses");
        // The second parallel implementation covered loss of the fixed
        // half and detached propulsion. Exercise both endpoints.
        auto detached=Vehicle::create_hybrid(loaded,{0,12,0},reverse);
        check(detached&&detached->hit_part(pivot,10000)&&detached->world().actuators()[0].broken,"pivot destruction releases joint");
        auto detached_report=detached->step(dt,{1,1,false});
        check(detached_report&&detached_report->motor_force<=650,"detached local motor disabled");
        check(v->hit_part(knuckle,10000)&&v->world().actuators()[0].broken,"knuckle destruction releases pivot");
    }
    auto unpowered=loaded;
    check(cv::domain::erase_part(unpowered.blocks,battery),"remove battery");
    auto v=Vehicle::create_hybrid(unpowered,{0,12,0});
    check(bool(v),"unpowered mechanical steering fixture");
    for(int tick=0;tick<20;++tick){
        check(bool(v->step(dt,{0,1,false})),"starved steering tick");
        const auto& j=v->world().actuators()[0];
        check(j.power==0&&j.motor_work==0,"starved steering cannot do work");
    }
    check(std::abs(v->world().actuator_position(0))<1e-6&&v->mechanism_states().front().energy==0,"starved steering stays neutral");
    auto inverted=loaded;
    inverted.blocks.parts[wheel-1].settings["wheel_config"]["steering"]=-100.0;
    auto inverse=Vehicle::create_hybrid(inverted,{0,12,0});
    check(bool(inverse),"inverted physical steering fixture");
    for(int tick=0;tick<60;++tick)check(bool(inverse->step(dt,{0,1,false})),"inverted steering tick");
    check(inverse->world().actuator_position(0)<-0.05,"physical wheel steering factor reverses hinge");
    auto neutral=loaded;
    neutral.blocks.parts.front().settings["transmission"]["steering_mode"]=std::string("differential");
    auto diff=Vehicle::create_hybrid(neutral,{0,12,0});
    check(bool(diff),"differential steering fixture");
    check(bool(diff->step(dt,{0,1,false}))&&diff->mechanism_states().front().target==0,"differential mode centers physical steering");
    auto hybrid=loaded;
    hybrid.nodes.push_back({1,{0,6,16},cv::frame::Port{local_motor,{0,1,4},{0,1,0}}});
    check(Vehicle::create_hybrid(hybrid).has_value(),"hybrid physical steering");
    auto invalid=loaded;
    check(cv::domain::erase_part(invalid.blocks,local_motor)&&!Vehicle::create_hybrid(invalid),"no implicit root drive through knuckle");
}
int main(){
    physical_steering();
    check(std::abs(actuator_demand(0,0,1,0)-0.1)<1e-12,"idle draw");
    check(std::abs(actuator_demand(0,0,1,0.5)-0.55)<1e-12,"holding load");
    check(actuator_demand(0,0,1,1)==1&&actuator_demand(0,0.1,1,0)==1,"full demand");
    // Analytic positive work cap, negative work and zero-energy reversal.
    for(double k:{0.01,0.2,1.0,3.0})for(double v:{-10.0,-1.0,0.0,1.0,10.0})
        for(double impulse:{-100.0,-1.0,1.0,100.0})for(double budget:{0.0,0.001,1.0,100.0}){
            const double limited=actuator_energy_limited_impulse(impulse,v,k,budget);
            check(std::abs(limited)<=std::abs(impulse)+1e-10&&limited*impulse>=0,"work limited impulse direction");
            check(actuator_impulse_work(limited,v,k)<=budget+1e-8,"work cap");
            if(actuator_impulse_work(impulse,v,k)<=budget)check(limited==impulse,"uncapped or braking impulse preserved");
            else check(std::abs(actuator_impulse_work(limited,v,k)-budget)<1e-8,"analytic energy boundary");
        }
    for(auto kind:{JointKind::hinge,JointKind::slider})for(double budget:{0.0,0.01,1.0}){
        auto a=cube({0,2,0}),b=cube({0,2,0});
        Actuator j;j.kind=kind;j.axis_a={0,0,1};j.side_a={1,0,0};
        j.low=-1;j.high=1;j.target=0.5;j.power=1;j.force=10000;j.work_budget=budget;
        for(int pass=0;pass<12;++pass)solve_actuator(a,b,j,dt);
        check(!j.broken&&j.motor_work<=budget+1e-9&&j.brake_work<1e-9,"solver work cap");
        if(budget==0)check(j.motor_impulse==0,"no energy no acceleration");
        else check(j.motor_work>0,"positive work measured");
        // Apply an external impulse in the direction of motion, then
        // command hold at the current position. Braking does not regenerate.
        j.motor_impulse=0;j.motor_work=0;j.brake_work=0;j.work_budget=0;j.target=0;
        if(kind==JointKind::hinge)check(b.add_angular_impulse({0,0,10}),"external angular load");
        else check(b.add_impulse({0,0,10},b.pose().center),"external linear load");
        solve_actuator(a,b,j,dt);
        check(j.brake_work>0&&j.motor_work<1e-9,"dissipative holding at zero work budget");
    }
    // Independent motor budgets on a common moving link. At coincident
    // anchors and fixed aligned poses, passive rows do no work: the exact
    // total kinetic energy is the sum of signed motor-row work.
    for(auto kind:{JointKind::hinge,JointKind::slider})
        for(double h:{1.0/30,1.0/60,1.0/120})
            for(double direction:{-1.0,1.0})
                for(bool reverse_order:{false,true})
                    for(double budget:{0.0,0.01,1.0}){
                        auto first=cube({0,2,0}),middle=cube({0,2,0}),last=cube({0,2,0});
                        const Vec3 axis{0,0,1};
                        Actuator left,right;
                        left.kind=right.kind=kind;left.axis_a=right.axis_a=axis;left.side_a=right.side_a={1,0,0};
                        left.low=right.low=-1;left.high=right.high=1;
                        left.target=direction*0.5;right.target=-direction*0.5;
                        left.power=right.power=1;left.force=right.force=10000;
                        left.work_budget=budget;right.work_budget=0.25;
                        const auto solve_left=[&](){solve_actuator(first,middle,left,h);};
                        const auto solve_right=[&](){solve_actuator(middle,last,right,h);};
                        for(int pass=0;pass<12;++pass){
                            if(reverse_order){solve_right();solve_left();}
                            else{solve_left();solve_right();}
                        }
                        check(!left.broken&&!right.broken,"coupled joints survive");
                        check(left.motor_work<=budget+1e-8&&right.motor_work<=0.25+1e-8,"independent coupled work caps");
                        check(std::abs(left.motor_impulse)<=left.force*h+1e-8&&std::abs(right.motor_impulse)<=right.force*h+1e-8,"independent coupled force caps");
                        const auto speed=[&](const Body& body){return dot(kind==JointKind::hinge?body.angular_velocity():body.velocity(),axis);};
                        const double inv=kind==JointKind::hinge?first.angular_inverse_mass(axis):first.inverse_mass();
                        const double a_speed=speed(first),b_speed=speed(middle),c_speed=speed(last);
                        const double kinetic=(a_speed*a_speed+b_speed*b_speed+c_speed*c_speed)/(2*inv);
                        check(std::abs(a_speed+b_speed+c_speed)<1e-8,"coupled momentum conserved");
                        check(std::abs(kinetic-(left.motor_work+right.motor_work-left.brake_work-right.brake_work))<1e-8,"coupled signed work balance");
                    }
    // A force-capped but mechanically weak actuator can fail due to its
    // own motor, while insufficient electrical work cannot break it at rest.
    for(auto kind:{JointKind::hinge,JointKind::slider})for(double direction:{-1.0,1.0}){
        auto first=cube({0,2,0}),second=cube({0,2,0});
        Actuator joint;joint.kind=kind;joint.axis_a={0,0,1};joint.side_a={1,0,0};
        joint.low=-1;joint.high=1;joint.target=direction*0.5;joint.power=1;joint.force=10000;joint.break_impulse=0.01;
        joint.work_budget=0;solve_actuator(first,second,joint,dt);
        check(!joint.broken&&joint.motor_work==0,"energy starvation does not break unloaded actuator");
        joint.work_budget=100;solve_actuator(first,second,joint,dt);
        check(joint.broken&&joint.motor_impulse==0&&joint.motor_work==0,"motor overload rejects increment");
        solve_actuator(first,second,joint,dt);
        check(joint.motor_work==0&&norm(first.velocity())==0&&norm(second.velocity())==0&&norm(first.angular_velocity())==0&&norm(second.angular_velocity())==0,"broken joint cannot apply work");
        const Vec3 axis{0,0,1};joint.break_impulse=1;
        joint.linear_impulse=joint.angular_impulse={0.8,0,0};
        const bool angular=kind==JointKind::hinge;
        check(!actuator_axis_overload(joint,axis,angular,0.3,0.2),"combined reaction inside threshold");
        check(actuator_axis_overload(joint,axis,angular,0.5,0.3),"combined reaction overload");
        check(actuator_axis_overload(joint,axis,angular,1.1,-1.1),"internal motor overload despite opposing stop");
        check(actuator_axis_overload(joint,axis,angular,-0.5,0.8),"passive stop overload despite opposing motor");
        World failed;
        check(failed.add_body(1,cube({0,2,0}))&&failed.add_body(2,cube({0,2,1})),"weak joint bodies");
        auto weak=failed.actuator(1,2,kind,{0,2,0.5},{0,0,1},-1,1,1,10000,0.01);
        check(weak&&failed.command_actuator(*weak,direction*0.5,1,100),"weak joint command");
        auto failure=failed.step(dt,{});
        check(failure&&failure->broken_actuators==1&&failed.actuators()[*weak].broken,"world reports motor failure");
        check(!failed.command_actuator(*weak,0,1),"broken joint rejects command");
    }
    for(auto kind:{JointKind::hinge,JointKind::slider}){
        World w;check(w.add_body(1,cube({0,2,0}))&&w.add_body(2,cube({0,2,1})),"bodies");
        auto j=w.actuator(1,2,kind,{0,2,0.5},kind==JointKind::hinge?Vec3{0,1,0}:Vec3{0,0,1},0,1,1,1500);
        check(bool(j)&&w.command_actuator(*j,0.7,1),"command");
        for(int i=0;i<360;++i)check(bool(w.step(dt,{})),"step");
        check(std::abs(w.actuator_position(*j)-0.7)<0.08,"target reached");
        check(!w.actuators()[*j].broken,"joint alive");
        check(w.command_actuator(*j,5,1)&&w.actuators()[*j].target==1,"clamped target");
        for(int i=0;i<360;++i)check(bool(w.step(dt,{})),"limit step");
        check(w.actuator_position(*j)<1.06&&w.actuator_position(*j)>0.9,"travel limit");
        check(!w.command_actuator(*j,0,2),"invalid power");
    }
    // The limit allows free travel within the interval, stops outward
    // motion in time for the next tick, and releases on reversal.
    for(double h:{1.0/30,1.0/60,1.0/120})
        for(double position:{-1.2,-1.0,-0.9,0.0,0.9,1.0,1.2}){
            const auto [low,high]=actuator_limit_velocity(position,-1,1,h);
            check(low<=high,"valid limit velocity interval");
            if(position>=-1&&position<=1){
                check(low<=0&&high>=0,"interior allows rest");
                check(std::abs(position+h*low+1)<1e-10&&std::abs(position+h*high-1)<1e-10,"exact remaining travel");
            }else if(position>1)check(high<0&&high>=-3,"upper stop recovery");
            else check(low>0&&low<=3,"lower stop recovery");
        }
    for(auto kind:{JointKind::hinge,JointKind::slider})for(double sign:{-1.0,1.0}){
        World guard;
        check(guard.add_body(1,cube({0,2,0}))&&guard.add_body(2,cube({0,2,0})),"limit bodies");
        const auto axis=kind==JointKind::hinge?Vec3{0,1,0}:Vec3{0,0,1};
        auto id=guard.actuator(1,2,kind,{0,2,0},axis,-1,1,1,1000);
        check(id&&guard.command_actuator(*id,0,0),"unpowered limit");
        auto* body=guard.body(2);
        if(kind==JointKind::hinge){
            check(body->reset({body->pose().center,rotation_delta(axis,0.9*sign)}),"hinge near stop");
            check(body->add_angular_impulse(axis*(sign*9/body->angular_inverse_mass(axis))),"hinge outward impulse");
        }else{
            check(body->translate(axis*(0.9*sign)),"slider near stop");
            check(body->add_impulse(axis*(sign*9/body->inverse_mass()),body->pose().center),"slider outward impulse");
        }
        check(bool(guard.step(dt,{})),"predictive limit tick");
        const auto position=guard.actuator_position(*id);
        check(std::abs(position-0.975*sign)<1e-6,"pre-limit position");
        const auto& joint=guard.actuators()[*id];
        check(joint.limit_impulse*sign<0&&joint.motor_impulse==0&&!joint.broken,"passive unilateral stop");
        const auto* base=guard.body(1);
        const auto relative=kind==JointKind::hinge?body->angular_velocity()-base->angular_velocity():body->velocity()-base->velocity();
        check(sign*dot(relative,axis)<=3+1e-6,"outward travel bounded");
        check(bool(guard.step(dt,{})),"second limit tick");
        check(std::abs(guard.actuator_position(*id))<=1+1e-6,"next tick inside limit");
        // Reset to the interior and test an inward velocity with no motor.
        // Set both poses and velocities explicitly to isolate the row.
        check(guard.body(1)->reset({{0,2,0},{}}),"reset limit base");
        if(kind==JointKind::hinge){
            check(body->reset({{0,2,0},rotation_delta(axis,0.9*sign)}),"reset hinge");
            check(body->add_angular_impulse(axis*(-sign/body->angular_inverse_mass(axis))),"hinge inward impulse");
        }else check(body->reset({Vec3{0,2,0}+axis*(0.9*sign),{}},axis*(-sign)),"reset slider");
        check(bool(guard.step(dt,{}))&&std::abs(guard.actuators()[*id].limit_impulse)<1e-8,"inward movement releases stop");
    }
    // Direct row tests isolate projected impulse accounting from pose
    // integration and other world contacts. External impulses model a
    // change in load between two iterations of the same solver tick.
    for(double h:{1.0/30,1.0/60,1.0/120})
        for(auto kind:{JointKind::hinge,JointKind::slider})
            for(double sign:{-1.0,1.0}){
                const bool hinge=kind==JointKind::hinge;
                const Vec3 axis{0,0,1};
                auto base=cube({0,2,0}),moving=cube({0,2,0});
                Actuator joint;
                joint.kind=kind;joint.axis_a=axis;joint.side_a={1,0,0};
                joint.low=-1;joint.high=1;joint.target=sign;
                const auto place=[&](){
                    check(base.reset({{0,2,0},{}}),"direct limit base reset");
                    check(moving.reset({Vec3{0,2,0}+(hinge?Vec3{}:axis*(0.99*sign)),hinge?rotation_delta(axis,0.99*sign):Quat{}}),"direct limit moving reset");
                    joint.motor_impulse=joint.limit_impulse=0;
                    joint.linear_impulse=joint.angular_impulse={};joint.broken=false;
                };
                const auto add_speed=[&](double v){
                    if(hinge)check(moving.add_angular_impulse(axis*(v/moving.angular_inverse_mass(axis))),"direct angular impulse");
                    else check(moving.add_impulse(axis*(v/moving.inverse_mass()),moving.pose().center),"direct linear impulse");
                };
                const auto speed=[&](){return dot(hinge?moving.angular_velocity()-base.angular_velocity():moving.velocity()-base.velocity(),axis);};
                place();add_speed(10*sign);
                solve_actuator(base,moving,joint,h);
                check(!joint.broken&&joint.limit_impulse*sign<0&&std::abs(speed()-sign*0.01/h)<1e-8,"isolated passive stop");
                add_speed(-10*sign);
                solve_actuator(base,moving,joint,h);
                check(std::abs(joint.limit_impulse)<1e-8&&std::abs(speed())<1e-8,"projected stop releases within tick");
                place();joint.break_impulse=0.001;add_speed(10*sign);
                solve_actuator(base,moving,joint,h);
                check(joint.broken&&joint.motor_impulse==0,"mechanical stop overload breaks joint");
                place();joint.break_impulse=1e6;joint.power=0.5;joint.force=1;add_speed(10*sign);
                for(int pass=0;pass<12;++pass)solve_actuator(base,moving,joint,h);
                check(!joint.broken&&std::abs(joint.motor_impulse)<=joint.force*joint.power*h+1e-10,"motor retains independent impulse budget");
                check(sign*speed()<=0.01/h+1e-8,"powered stop bounds outward speed");
            }
    {
        World passive;
        check(passive.add_body(1,cube({0,4,0}))&&passive.add_body(2,cube({0,4,1})),"passive bodies");
        auto id=passive.passive_hinge(1,2,{0,4,0.5},{1,0,0},0.4,1e6);
        check(id&&!passive.command_actuator(*id,0.3,1),"passive joint refuses motor");
        check(!passive.passive_hinge(1,2,{0,4,0.5},{1,0,0},2,1e6),"passive joint bound");
        const auto& joint=passive.actuators().at(*id);
        check(joint.force==0&&joint.power==0&&joint.low==-0.4&&joint.high==0.4,"passive joint limits");
        check(passive.body(2)->add_angular_impulse({4,0,0}),"passive external angular load");
        double moved=0;
        for(int tick=0;tick<120;++tick){
            check(bool(passive.step(dt,{})),"passive solver step");
            const auto position=passive.actuator_position(*id);
            moved=std::max(moved,std::abs(position));
            check(std::abs(position)<0.48&&!joint.broken&&joint.motor_work==0&&joint.brake_work==0,"passive travel and zero motor work");
        }
        check(moved>0.02,"passive hinge really moves");
    }
    {
        cv::frame::Design draft;
        auto& b=draft.blocks;
        const auto add=[&](const char* kind,cv::vehicle::Cell c,unsigned yaw=0){
            check(cv::domain::add_part(b,kind,c,yaw)==cv::domain::Fault::none,"suspension part");
        };
        add("cab",{0,1,0});add("motor",{0,1,1});add("block",{0,1,-1});
        for(int x:{-1,1})for(int z:{-1,1})add("wheel_drive",{x,1,z});
        const auto hinge=b.next_id;add("suspension_hinge",{0,1,2});
        b.parts.back().settings["suspension_joint"]={{"angle_deg",20.0},{"joint_strength",150.0}};
        const auto carrier=b.next_id;add("suspension_carrier",{0,1,3},2);
        add("wheel_free",{-1,1,3});add("wheel_free",{1,1,3});
        auto encoded=cv::frame::encode_json(draft);cv::frame::Design loaded;
        check(encoded&&cv::frame::decode_json(*encoded,loaded),"passive suspension persistence");
        for(bool reverse:{false,true}){
            auto v=Vehicle::create_hybrid(loaded,{0,2,0},reverse);
            check(v&&v->world().body_count()==2&&v->world().actuators().size()==1&&v->wheels().size()==6,"authored passive axle runtime");
            check(v->part_owner(hinge)!=v->part_owner(carrier)&&v->mechanism_states().empty()&&!v->set_actuator_target(hinge,0.2),"passive not powered equipment");
            const auto& j=v->world().actuators().front();
            check(j.force==0&&std::abs(j.high-std::acos(-1.0)/9)<1e-9&&j.break_impulse==2250,"authored tuning in solver");
            check(bool(v->step(dt))&&!j.broken,"authored axle initial tick");
            auto scene=cv::render::capture(*v);
            check(cv::render::scene_batches(scene,cv::render::SpringStyle::simple,true).cylinders.size()>0,"authored axle visible");
        }
    }
    World off;check(off.add_body(1,cube({0,2,0}))&&off.add_body(2,cube({0,2,1})),"unpowered bodies");
    auto j=off.actuator(1,2,JointKind::slider,{0,2,0.5},{0,0,1},0,1,1,1000);
    check(j&&off.command_actuator(*j,1,0),"unpowered");
    for(int i=0;i<120;++i)check(bool(off.step(dt,{})),"off step");
    check(std::abs(off.actuator_position(*j))<1e-6,"no power no movement");
    cv::domain::Blueprint b;
    auto add=[&](const char* kind,cv::vehicle::Cell p,unsigned yaw=0){
        auto id=b.next_id;check(cv::domain::add_part(b,kind,p,yaw)==cv::domain::Fault::none,"part");return id;
    };
    for(int x=-1;x<=1;++x)for(int z=-1;z<=1;++z)add("block",{x,0,z});
    add("cab",{0,1,0});add("motor",{0,1,1});
    for(int x:{-2,2})for(int z=-1;z<=1;++z)add("wheel_drive",{x,0,z});
    auto forward=std::find_if(cv::domain::bases.begin(),cv::domain::bases.end(),[](auto r){return r.z==cv::vehicle::Cell{0,1,0};});
    auto backward=std::find_if(cv::domain::bases.begin(),cv::domain::bases.end(),[](auto r){return r.z==cv::vehicle::Cell{0,-1,0};});
    auto piston=add("piston",{-1,1,0},static_cast<unsigned>(forward-cv::domain::bases.begin()));
    add("actuator_head",{-1,2,0},static_cast<unsigned>(backward-cv::domain::bases.begin()));
    auto battery=add("battery",{-1,1,-1});
    auto sensor=add("sensor_position",{-1,1,1});
    for(auto& p:b.parts){
        if(p.id==piston)p.settings["logic"]={{"a",1.0}};
        if(p.id==sensor)p.settings["logic"]={{"a",1.0},{"out",2.0}};
    }
    auto v=Vehicle::create(b);check(v&&v->world().actuators().size()==1,"vehicle piston");
    auto mirrored=Vehicle::create(b,{0,1,0},true);
    check(mirrored&&mirrored->world().actuators().size()==1,"mirrored vehicle piston");
    const auto& original_joint=v->world().actuators().front();
    const auto& mirrored_joint=mirrored->world().actuators().front();
    check(norm(original_joint.local_a-mirrored_joint.local_a)<1e-9&&norm(original_joint.local_b-mirrored_joint.local_b)<1e-9,"mirrored actuator local anchors");
    check(norm(original_joint.axis_a-mirrored_joint.axis_a)<1e-9&&rotation_distance(original_joint.rest,mirrored_joint.rest)<1e-9,"mirrored actuator local axis and rest");
    check(bool(mirrored->step(dt))&&!mirrored->world().actuators().front().broken,"mirrored actuator tick");
    v->logic().set_enabled(false);check(v->set_actuator_target(piston,0.65),"manual target");
    for(int i=0;i<360;++i)check(bool(v->step(dt)),"vehicle step");
    auto pos=v->actuator_position(piston);
    check(pos&&*pos>0.45&&*pos<0.85,"powered piston travel");
    check(v->energy().charge(battery)<120,"piston consumes energy");
    const auto states=v->mechanism_states();
    check(states.size()==1&&states.front().load>=0&&states.front().load<=1,"mechanism load telemetry");
    check(states.front().work<=states.front().energy*actuator_joules_per_energy+1e-7&&states.front().braking>=0,"vehicle work is funded");
    check(!v->world().actuators().front().broken,"funded piston survives");
    // Actual attachment positions, not command target, determine the
    // render-only piston extension. Verify interpolated endpoints.
    for(double alpha:{0.0,0.5,1.0}){
        const auto scene=cv::render::capture(*v,alpha);
        const auto& joint=v->world().actuators().front();
        const auto a=cv::render::at_local(cv::render::interpolated(*v->world().body(joint.a),alpha),joint.local_a);
        const auto b=cv::render::at_local(cv::render::interpolated(*v->world().body(joint.b),alpha),joint.local_b);
        check(scene.actuator_rods.size()==1&&norm(scene.actuator_rods.front().a-a)<1e-8&&norm(scene.actuator_rods.front().b-b)<1e-8,"actual interpolated slider rod");
        cv::render::Scene rods;rods.actuator_rods=scene.actuator_rods;
        check(cv::render::scene_batches(rods).cylinders.empty(),"legacy rod absent");
        const auto detailed=cv::render::scene_batches(rods,cv::render::SpringStyle::simple,true);
        check(detailed.cylinders.size()==1,"one detailed slider rod");
        const auto& p=detailed.cylinders.front().model;
        const Vec3 center{p[12],p[13],p[14]},half{p[4],p[5],p[6]};
        check(norm(center-half-a)<1e-6&&norm(center+half-b)<1e-6,"rod mesh endpoints");
    }
    v->logic().set_enabled(true);
    for(int i=0;i<2;++i)check(bool(v->step(dt)),"sensor tick");
    check(v->logic().read(2)>0.3,"position sensor");
    std::cout<<"actuator checks passed\n";
}
