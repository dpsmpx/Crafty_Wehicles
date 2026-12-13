#include "vehicle_physics.h"
#include <cstdlib>
#include <iostream>
using namespace cv::physics;
using cv::domain::Blueprint;
using cv::domain::Fault;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
Blueprint car(bool electric=false,bool battery=true){
    Blueprint b;
    auto add=[&](const char* kind,cv::vehicle::Cell p){check(cv::domain::add_part(b,kind,p)==Fault::none,kind);};
    for(int x=-1;x<=1;++x)for(int z=-1;z<=1;++z)add("block",{x,0,z});
    add("cab",{0,1,0});add(electric?"electric_motor":"motor",{0,1,1});
    if(electric&&battery)add("battery",{1,1,1});
    for(int x:{-2,2}){
        add("wheel_drive",{x,0,-1});add("wheel_drive",{x,0,0});add("wheel_steer",{x,0,1});
    }
    return b;
}
constexpr double dt=1.0/120;
VehicleReport run(Vehicle& v,int ticks,DriverInput input={},Ground ground={}){
    VehicleReport r;
    for(int i=0;i<ticks;++i){auto next=v.step(dt,input,ground);check(bool(next),"vehicle tick");r=*next;}
    return r;
}
int main(){
    check(tire_free_spin(0,100,0.5,2,0,0.1)==2.5,"motor torque accelerates wheel");
    check(tire_free_spin(2,0,0.5,2,100,0.1)==0,"brake stops without reversal");
    check(tire_free_spin(-2,0,0.5,2,100,0.1)==0,"reverse brake stops without reversal");
    check(tire_contact_request(0,5,0.5,2,1.0/50,dt)<0,"rolling contact spins up passive wheel");
    check(tire_contact_request(20,0,0.5,2,1.0/50,dt)>0,"positive slip transmits forward force");
    check(tire_contact_request(-20,0,0.5,2,1.0/50,dt)<0,"negative slip transmits reverse force");
    // Single point mass response includes the lever arm and the support.
    auto chassis=Body::box({0,0,0},{1,1,1},200);
    auto light=Body::box({0,0,0},{1,1,1},5);
    auto heavy=Body::box({0,0,0},{1,1,1},1000);
    check(chassis&&light&&heavy,"effective mass fixtures");
    const Vec3 forward{0,0,1},offset{2,0,0};
    const double centre=tire_point_inverse_mass(*chassis,nullptr,{},forward,50,4);
    const double lever=tire_point_inverse_mass(*chassis,nullptr,offset,forward,50,4);
    const double light_response=tire_point_inverse_mass(*chassis,&*light,offset,forward,50,4);
    const double heavy_response=tire_point_inverse_mass(*chassis,&*heavy,offset,forward,50,4);
    check(std::abs(centre-1.0/50)<1e-12&&lever>centre,"chassis rotational response");
    check(light_response>heavy_response&&heavy_response>lever,"dynamic support response");
    const auto request=[&](double inv){return tire_contact_request(20,0,0.5,2,inv,dt);};
    check(request(light_response)<request(heavy_response)&&request(heavy_response)<request(lever),"lighter deck limits slip correction");
    const double single=tire_point_inverse_mass(*chassis,&*light,offset,forward,200,1);
    check(std::abs(single-chassis->point_inverse_mass(offset,forward)-light->point_inverse_mass(offset,forward))<1e-10,
        "single tire exact point response");
    const double force=request(single),impulse=force*dt;
    const double remaining=10-impulse*(0.25/2+single);
    check(std::abs(remaining)<1e-10,"single contact cancels relative slip without reversing");
    // Cross-axis response of a diagonal lever arm, including a dynamic deck.
    const Vec3 lateral{1,0,0},diagonal_point{2,0,3};
    const auto il=tire_point_inverse_mass(*chassis,&*light,diagonal_point,forward,200,1);
    const auto it=tire_point_inverse_mass(*chassis,&*light,diagonal_point,lateral,200,1);
    const auto cross_mass=tire_cross_inverse_mass(*chassis,&*light,diagonal_point,forward,lateral,200,1,il,it);
    check(cross_mass<0&&std::abs(cross_mass)<std::sqrt(il*it),"nonzero symmetric cross-axis response");
    const auto independent=tire_tangent_request(10,2,0.25/2+single,centre,0,dt);
    check(std::abs(independent.longitudinal-force)<1e-8&&std::abs(independent.lateral+2*0.22/(dt*centre))<1e-8,"zero coupling preserves old correction");
    const auto coupled=tire_tangent_request(10,0,il+0.25/2,it,cross_mass,dt);
    check(coupled.lateral>0&&std::abs(coupled.longitudinal*dt*(il+0.25/2)+coupled.lateral*dt*cross_mass-10)<1e-10,"coupled longitudinal residual");
    // Impulse energy change in the local quadratic model; radial clipping
    // must not turn a dissipative request into an energy source.
    for(double a:{0.01,0.5,2.0})for(double b:{0.02,0.7,3.0})
        for(double rho:{-0.98,-0.5,0.0,0.5,0.98})
            for(double sx:{-10.0,0.0,10.0})for(double sy:{-6.0,0.0,6.0}){
                const double c=rho*std::sqrt(a*b);
                const auto f=tire_tangent_request(sx,sy,a,b,c,dt);
                for(double scale:{0.0,0.1,0.5,1.0}){
                    const double x=f.longitudinal*dt*scale,y=f.lateral*dt*scale;
                    const double delta=-sx*x+sy*y+0.5*(a*x*x+2*c*x*y+b*y*y);
                    check(std::isfinite(delta)&&delta<1e-8,"coupled contact dissipates local slip energy");
                }
            }
    // One brake budget across both signs of angular motion.
    for(double sign:{-1.0,1.0}){
        double budget=5;
        check(tire_apply_brake(sign*2,2,budget)==0&&budget==1,"brake stops and retains unused impulse");
        check(std::abs(tire_apply_brake(-sign*1,2,budget)+sign*0.5)<1e-12&&budget==0,"contact reaction uses remaining brake impulse only");
        check(tire_apply_brake(sign*2,2,budget)==sign*2,"no second brake budget");
        const auto locked=tire_locked_tangent_request(sign,0,0.1,0.2,0,0.5,2,10,dt);
        check(std::abs(locked.longitudinal*dt-sign*10)<1e-10,"locked wheel uses body response");
        const auto slipping=tire_locked_tangent_request(sign,0,0.1,0.2,0,0.5,2,0.5,dt);
        check(std::abs(slipping.longitudinal*dt-sign*5)<1e-10,"finite brake capacity allows slip");
        double holding=10;
        check(tire_apply_brake(tire_reaction(0,locked.longitudinal,0.5,2,dt),2,holding)==0,"static brake holds after actual contact");
        double weak=0.5;
        check(tire_apply_brake(tire_reaction(0,slipping.longitudinal,0.5,2,dt),2,weak)*sign<0&&weak==0,"limited brake cannot hold excessive contact torque");
        const auto unbraked=tire_tangent_request(sign,2,0.225,0.2,0.03,dt);
        const auto zero=tire_locked_tangent_request(sign,2,0.1,0.2,0.03,0.5,2,0,dt);
        check(std::abs(unbraked.longitudinal-zero.longitudinal)<1e-9&&std::abs(unbraked.lateral-zero.lateral)<1e-9,"zero brake reduces to rotating tire");
    }
    // Local kinetic energy after the combined friction projection and
    // actual residual brake impulse must never exceed its initial value.
    for(double a:{0.01,0.5,2.0})for(double b:{0.02,0.7,3.0})
        for(double rho:{-0.98,-0.5,0.0,0.5,0.98})
            for(double sx:{-10.0,0.0,10.0})for(double sy:{-6.0,0.0,6.0})
                for(double available:{0.0,0.1,2.0,100.0}){
                    const double c=rho*std::sqrt(a*b);
                    const auto f=tire_locked_tangent_request(sx,sy,a,b,c,0.5,2,available,dt);
                    for(double scale:{0.0,0.1,0.5,1.0}){
                        const double x=f.longitudinal*dt*scale,y=f.lateral*dt*scale;
                        double budget=available;
                        const double omega=tire_apply_brake(-x*0.5/2,2,budget);
                        const double delta=-sx*x+sy*y+0.5*(a*x*x+2*c*x*y+b*y*y)+omega*omega;
                        check(std::isfinite(delta)&&delta<1e-8,"bounded static brake dissipates local contact energy");
                        check(budget>=0&&budget<=available,"remaining brake budget bounded");
                    }
                }
    check(tire_reaction(10,100,0.5,2,dt)<10,"traction reaction reduces angular speed");
    check(tire_free_spin(300,100,0.5,2,0,dt)==300,"angular speed bounded");
    for(double omega:{-100.0,-10.0,0.0,10.0,100.0}){
        for(double drag:{0.0,0.04,0.69,100.0}){
            const auto after=tire_rolling_loss(omega,0.49,1.08,60,drag,dt);
            check(std::abs(after)<=std::abs(omega)&&after*omega>=0,"rolling resistance dissipates without reversal");
        }
    }
    check(tire_rolling_loss(10,0.49,1.08,60,0.69,dt)<tire_rolling_loss(10,0.49,1.08,60,0.04,dt),"mud increases rolling loss");
    // Match old static-weight calibration, but resolve the actual load
    // transfer on a lightly loaded or heavily compressed tire.
    for(double omega:{-100.0,-10.0,0.0,10.0,100.0}){
        for(auto surface:{Surface::asphalt,Surface::grass,Surface::gravel,Surface::mud,Surface::ice}){
            const auto drag=0.04+surface_profile(surface).drag;
            const double nominal=60*9.81;
            const auto light_spin=tire_loaded_rolling_loss(omega,0.49,1.08,nominal*0.25,drag,dt);
            const auto normal_spin=tire_loaded_rolling_loss(omega,0.49,1.08,nominal,drag,dt);
            const auto heavy_spin=tire_loaded_rolling_loss(omega,0.49,1.08,nominal*2,drag,dt);
            check(tire_loaded_rolling_loss(omega,0.49,1.08,0,drag,dt)==omega,"unloaded contact has no rolling loss");
            check(std::abs(normal_spin-tire_rolling_loss(omega,0.49,1.08,60,drag,dt))<1e-10,"nominal load preserves calibration");
            check(std::abs(heavy_spin)<=std::abs(normal_spin)&&std::abs(normal_spin)<=std::abs(light_spin)&&std::abs(light_spin)<=std::abs(omega),"rolling loss monotone with actual load");
            check(heavy_spin*omega>=0&&normal_spin*omega>=0&&light_spin*omega>=0,"load transfer cannot reverse spin");
        }
    }
    check(suspension_bump(0.20,0.30,0.24)==0,"no bump within travel");
    check(std::abs(suspension_load(0.20,0.30,0.24,1000,100,0,8000)-100)<1e-8,"linear spring within travel");
    check(suspension_load(-0.1,0.30,0.24,1000,100,0,8000)>400,"progressive bump stop below travel");
    check(suspension_load(-0.5,0.30,0.24,100000,1000,-10,8000)==8000,"bump load cap");
    check(suspension_load(0.5,0.30,0.24,1000,100,10,8000)==0,"no tensile support");
    // The local normal response is implicit in velocity, not position.
    // Test the unsaturated fixed-point equation and unilateral bounds.
    for(double h:{1.0/30,1.0/60,1.0/120})
        for(double inv:{0.0,0.01,0.1,1.0,10.0})
            for(double length:{-0.1,0.0,0.15,0.30,0.50})
                for(double speed:{-30.0,-1.0,0.0,1.0,30.0})
                    for(double damper:{0.0,100.0,1000.0,10000.0}){
                        constexpr double cap=8000,k=12000,rest=0.30,travel=0.24;
                        const double f=suspension_implicit_load(length,rest,travel,k,damper,speed,cap,inv,h);
                        check(std::isfinite(f)&&f>=0&&f<=cap,"implicit suspension unilateral bound");
                        const double predicted=speed+h*inv*f;
                        const double residual=suspension_load(length,rest,travel,k,damper,predicted,cap);
                        check(std::abs(f-residual)<1e-6,"implicit suspension fixed point");
                        if(inv==0||damper==0)check(std::abs(f-suspension_load(length,rest,travel,k,damper,speed,cap))<1e-9,"zero feedback preserves reference");
                    }
    // With no spring compression, damping cannot reverse the relative
    // normal closing speed or increase the isolated normal kinetic energy.
    for(double inv:{0.01,0.1,1.0,10.0})for(double speed:{-30.0,-1.0,-0.01,0.0,1.0})
        for(double h:{1.0/30,1.0/60,1.0/120}){
            const auto f=suspension_implicit_load(0.30,0.30,0.24,12000,10000,speed,8000,inv,h);
            const auto after=speed+h*inv*f;
            check(std::abs(after)<=std::abs(speed)+1e-10&&after*speed>=-1e-10,"implicit damping dissipates without reversal");
        }
    // Discrete sidewall normal response, including separating contacts.
    for(double h:{1.0/30,1.0/60,1.0/120})
        for(double inv:{0.0,0.01,0.1,1.0,10.0})
            for(double depth:{0.0,0.01,0.1,0.5})
                for(double speed:{-30.0,-1.0,0.0,1.0,30.0})
                    for(double damper:{0.0,100.0,1000.0,10000.0}){
                        constexpr double cap=8000,k=12000;
                        const double f=tire_side_implicit_load(depth,k,damper,speed,cap,inv,h);
                        check(std::isfinite(f)&&f>=0&&f<=cap,"implicit sidewall force bound");
                        const double predicted=speed+h*inv*f;
                        check(std::abs(f-std::clamp(2*k*depth-damper*predicted,0.0,cap))<1e-6,"implicit sidewall fixed point");
                        if(depth==0)check(std::abs(predicted)<=std::abs(speed)+1e-10&&predicted*speed>=-1e-10,"sidewall pure damping dissipates");
                    }
    // Speculative response preserves the permitted normal travel when
    // unsaturated, and never creates rebound in the isolated local model.
    for(double h:{1.0/30,1.0/60,1.0/120})
        for(double inv:{0.001,0.01,0.1,1.0,10.0})
            for(double speed:{-240.0,-30.0,-1.0,0.0,1.0,30.0})
                for(double fraction:{0.0,0.1,0.5,0.9,1.0})
                    for(double cap:{0.0,100.0,8000.0,1e9}){
                        const auto f=tire_predictive_side_load(speed,fraction,inv,h,cap);
                        const auto after=speed+h*inv*f;
                        check(std::isfinite(f)&&f>=0&&f<=cap,"predictive normal cap");
                        check(std::abs(after)<=std::abs(speed)+1e-8&&after*speed>=-1e-8,"predictive normal dissipates");
                        if(speed>=0)check(f==0,"separating contact has no speculative force");
                        else if(f<cap)check(std::abs(after-speed*fraction)<1e-8,"unsaturated predicted travel");
                    }
    // Same motor, three different driven-wheel counts. More tire contacts
    // improve traction, but must not multiply the engine force budget.
    for(unsigned count:{2u,4u,6u}){
        auto d=car();unsigned driven=0;
        for(auto& p:d.parts)if(cv::domain::is_wheel(p))p.kind=driven++<count?"wheel_drive":"wheel_free";
        auto t=Vehicle::create(d);check(bool(t),"variable drive layout");
        run(*t,360);
        auto report=run(*t,1,{0.8,0,false});
        check(report.grounded==6&&report.motor_force>0,"settled drive budget fixture");
        double requested=0;unsigned active=0;
        for(const auto& w:t->wheels()){
            requested+=w.drive_request;
            if(w.driven){++active;check(std::abs(w.drive_request-report.motor_force*0.8/count)<1e-8,"equal intact driven-wheel share");}
            else check(w.drive_request==0,"free wheel has no motor force");
        }
        check(active==count&&std::abs(requested-report.motor_force*0.8)<1e-8,"engine force conserved across driven-wheel counts");
        report=run(*t,1,{-0.5,0,false});requested=0;
        for(const auto& w:t->wheels())requested+=w.drive_request;
        check(std::abs(requested+report.motor_force*0.5)<1e-8,"reverse force budget");
        run(*t,1,{1,0,true});
        for(const auto& w:t->wheels())check(w.drive_request==0,"braking cancels drive request");
    }
    {
        auto d=car();unsigned disabled=0;
        for(auto& p:d.parts)if(p.kind=="wheel_drive"&&disabled++==0)p.settings["wheel_config"]={{"drive",0.0}};
        auto t=Vehicle::create(d);check(bool(t),"individual drive setting");
        run(*t,360);
        const auto report=run(*t,1,{1,0,false});
        double requested=0;unsigned zero=0;
        for(const auto& w:t->wheels())if(w.driven){requested+=w.drive_request;if(w.drive==0&&w.drive_request==0)++zero;}
        check(zero==1&&std::abs(requested-report.motor_force*0.75)<1e-8,"disabled wheel share is not redistributed");
    }
    // Differential mode is opt-in. Test steering sign, centreline and
    // preservation of the force budget, including reverse and braking.
    check(Transmission::differential_share(-2,-2,2,1)==1&&Transmission::differential_share(2,-2,2,1)==0,"right turn inner side");
    check(Transmission::differential_share(-2,-2,2,-1)==0&&Transmission::differential_share(2,-2,2,-1)==1,"left turn inner side");
    check(Transmission::differential_share(0,-2,2,1)==1&&Transmission::differential_share(0,0,0,1)==1,"centreline and narrow drive");
    {
        auto d=car();
        for(auto& p:d.parts)if(p.kind=="cab")p.settings["transmission"]={{"steering_mode",std::string("differential")}};
        auto t=Vehicle::create(d);check(bool(t),"differential layout");
        run(*t,360);
        run(*t,30,{0,1,true});
        const auto report=run(*t,1,{0.8,1,false});
        double left=0,right=0;
        for(const auto& w:t->wheels()){
            check(w.angle==0,"differential does not steer axles");
            check(w.friction_utilization>=0&&w.friction_utilization<=1,"bounded friction utilization");
            if(w.mount.x<0)left+=w.drive_request;else right+=w.drive_request;
        }
        check(left>0&&std::abs(right)<1e-8&&left+right<=report.motor_force*0.8+1e-8,"inner drive cut without force multiplication");
        run(*t,1,{-0.5,1,false});
        for(const auto& w:t->wheels())check(w.drive_request<=0,"differential reverse");
        run(*t,1,{1,1,true});
        for(const auto& w:t->wheels())check(w.drive_request==0,"differential brake");
    }
    {
        auto d=car();
        for(auto& p:d.parts)if(p.kind=="cab")p.settings["transmission"]={{"tire_model",std::string("rotational")}};
        auto t=Vehicle::create(d);check(bool(t),"rotational tire layout");
        Ground ice;ice.base=Surface::ice;
        run(*t,360,{},ice);
        bool slipped=false,unequal_load=false;
        for(int i=0;i<240;++i){
            const auto prior=t->wheels();
            auto report=run(*t,1,{1,0,false},ice);
            double request=0;
            for(std::size_t k=0;k<t->wheels().size();++k){
                const auto& w=t->wheels()[k];
                check(std::isfinite(w.angular_speed)&&std::abs(w.angular_speed)<=300&&std::isfinite(w.slip_ratio)&&std::abs(w.slip_ratio)<=2,"bounded rotational state");
                request+=w.drive_request;
                if(w.contact&&w.driven&&w.slip_speed>0.01)slipped=true;
                if(w.contact){
                    const double mu=surface_profile(w.surface).grip*0.6*w.grip*(w.offroad?surface_profile(w.surface).offroad:1);
                    check(std::hypot(w.longitudinal,w.lateral)<=mu*w.load+1e-8,"rotational friction circle");
                    if(w.load>0&&std::abs(w.angular_speed)>0.01&&std::abs(w.load-w.mass_share*9.81)>1)unequal_load=true;
                    const double spun=tire_free_spin(prior[k].angular_speed,w.drive_request,w.radius,w.inertia,0,dt);
                    const double rolled=tire_loaded_rolling_loss(spun,w.radius,w.inertia,w.load,0.04+surface_profile(w.surface).drag,dt);
                    const double expected=tire_reaction(rolled,w.longitudinal,w.radius,w.inertia,dt);
                    check(std::abs(expected-w.angular_speed)<1e-8,"production rolling loss follows actual load");
                }else{
                    const double spun=tire_free_spin(prior[k].angular_speed,w.drive_request,w.radius,w.inertia,0,dt);
                    check(std::abs(spun-w.angular_speed)<1e-8,"airborne spin has no rolling loss");
                }
            }
            check(request<=report.motor_force+1e-8,"rotational mode preserves motor budget");
        }
        check(slipped&&t->body().pose().center.z>0.1,"rotational traction and slip");
        check(unequal_load,"rolling loss fixture exercises non-nominal normal loads");
        for(int tick=0;tick<120;++tick){
            const auto prior=t->wheels();
            run(*t,1,{0,0,true},ice);
            const auto& now=t->wheels();
            check(prior.size()==now.size(),"braking fixture wheel count");
            for(std::size_t k=0;k<now.size();++k){
                const auto& w=now[k];
                check(w.drive_request==0,"rotational brake cancels motor");
                if(!w.contact||w.load<=0)continue;
                double budget=w.mass_share*9.81*w.radius*w.brake*dt;
                double expected=tire_apply_brake(prior[k].angular_speed,w.inertia,budget);
                expected=tire_loaded_rolling_loss(expected,w.radius,w.inertia,w.load,0.04+surface_profile(w.surface).drag,dt);
                expected=tire_reaction(expected,w.longitudinal,w.radius,w.inertia,dt);
                expected=tire_apply_brake(expected,w.inertia,budget);
                check(std::abs(expected-w.angular_speed)<1e-8,"production tire spends remaining brake impulse after traction");
            }
        }
    }
    {
        auto d=car();for(auto& p:d.parts)if(p.kind=="cab")p.settings["transmission"]={{"tire_model",std::string("rotational")}};
        auto airborne=Vehicle::create(d,{0,10,0});check(bool(airborne),"airborne tire fixture");
        auto report=run(*airborne,5,{1,0,false});
        check(report.grounded==0,"airborne no ground contacts");
        double requested=0;
        for(const auto& w:airborne->wheels()){
            check(!w.contact&&w.support_body==0&&w.load==0&&w.longitudinal==0&&w.slip_speed==0,"airborne contact telemetry cleared");
            if(w.driven)check(w.angular_speed>0&&w.drive_request>0,"airborne driven wheel spins");
            else check(w.angular_speed==0&&w.drive_request==0,"passive airborne wheel not driven");
            requested+=w.drive_request;
        }
        check(std::abs(requested-report.motor_force)<1e-8,"airborne motor request accounted");
    }
    {
        auto design=car();
        for(auto& part:design.parts)if(part.kind=="cab")part.settings["transmission"]={{"tire_model",std::string("rotational")}};
        auto fixed=Vehicle::create(design),moving=Vehicle::create(design);
        check(fixed&&moving,"dynamic tire support vehicles");
        const Vec3 center{2,0.45,0},half{0.35,0.20,0.45};
        check(fixed->add_obstacle(90,center,half)&&moving->add_prop({90,PropKind::platform,center,half,5,{}}),"matched fixed and light decks");
        run(*fixed,1,{1,0,false});run(*moving,1,{1,0,false});
        const auto wheel=[](const Vehicle& v)->const WheelState&{
            return *std::find_if(v.wheels().begin(),v.wheels().end(),[](const auto& w){return w.mount.x==2&&w.mount.z==0;});
        };
        const auto& a=wheel(*fixed);const auto& b=wheel(*moving);
        check(a.contact&&b.contact&&a.support_body==0&&b.support_body==90&&std::abs(a.suspension_length-b.suspension_length)<1e-8&&b.load>0&&b.load<a.load&&a.slip_speed>0&&b.slip_speed>0,"matched tread geometry with dynamic normal feedback");
        check(b.longitudinal>0&&b.longitudinal<a.longitudinal,"light dynamic deck reduces actual tire force");
        check(moving->world().body(90)->velocity().z<0,"opposite reaction on dynamic deck");
    }
    // Verify the actual force request against a pre-step geometric contact
    // snapshot for decks supporting one or two wheels of a six-wheel car.
    for(std::size_t count:{std::size_t(1),std::size_t(2)}){
        auto design=car();
        for(auto& part:design.parts)if(part.kind=="cab")part.settings["transmission"]={{"tire_model",std::string("rotational")}};
        auto v=Vehicle::create(design);check(bool(v),"support count fixture");
        const Vec3 center{2,0.45,count==1?0.0:-0.5},half{0.35,0.20,count==1?0.45:0.55};
        check(v->add_prop({90,PropKind::platform,center,half,5,{}}),"support count deck");
        Ground ground;
        struct Response {std::size_t index;double longitudinal,lateral,cross,normal_load;};
        std::vector<Response> response;
        const auto& chassis=v->body();
        for(std::size_t k=0;k<v->wheels().size();++k){
            const auto& w=v->wheels()[k];
            const auto orientation=chassis.pose().rotation;
            const auto up=rotate(orientation,{0,1,0}),forward=rotate(orientation,{0,0,1});
            const auto hit=finite_tire_contact(v->world(),ground,chassis.world_point(w.mount),up,forward,w.radius,w.rest+w.travel,{90});
            if(!hit||hit->dynamic_body!=90)continue;
            const auto normal=hit->hit.normal;
            auto heading=forward-normal*dot(forward,normal);heading=heading/norm(heading);
            const auto lateral=cross(normal,heading);
            const auto* deck=v->world().body(90);
            const auto a=tire_point_inverse_mass(chassis,deck,hit->hit.point,heading,w.mass_share,count);
            const auto b=tire_point_inverse_mass(chassis,deck,hit->hit.point,lateral,w.mass_share,count);
            const auto inverse=tire_point_inverse_mass(chassis,deck,hit->hit.point,normal,w.mass_share,count);
            const auto speed=dot(chassis.point_velocity(hit->hit.point)-deck->point_velocity(hit->hit.point),normal);
            const auto load=suspension_implicit_load(hit->hit.length,w.rest,w.travel,w.spring,w.damping,speed,w.max_force,inverse,dt);
            response.push_back({k,a,b,tire_cross_inverse_mass(chassis,deck,hit->hit.point,heading,lateral,w.mass_share,count,a,b),load});
        }
        check(response.size()==count,"deck supports exact wheel count");
        run(*v,1,{0.1,0,false},ground);
        std::size_t actual=0;
        for(const auto& w:v->wheels())actual+=w.contact&&w.support_body==90;
        check(actual==count,"cached geometry preserves contacts");
        for(const auto& r:response){
            const auto& w=v->wheels()[r.index];
            check(w.contact&&w.support_body==90&&w.slip_speed>0,"driven deck contact");
            check(std::abs(w.load-r.normal_load)<1e-8&&w.load>0,"dynamic suspension uses actual normal response and contact count");
            auto f=tire_tangent_request(w.slip_speed,w.lateral_speed,r.longitudinal+w.radius*w.radius/w.inertia,r.lateral,r.cross,dt);
            const auto profile=surface_profile(w.surface);
            const double limit=profile.grip*0.6*w.grip*(w.offroad?profile.offroad:1)*w.load;
            const double combined=std::hypot(f.longitudinal,f.lateral);
            if(combined>limit){f.longitudinal*=limit/combined;f.lateral*=limit/combined;}
            check(std::abs(w.longitudinal-f.longitudinal)<1e-8&&std::abs(w.lateral-f.lateral)<1e-8,"actual support contact count controls both tire axes");
        }
    }
    // Scratch rebuild retains storage but never stale IDs or geometry.
    {
        World world;
        auto body=Body::box({0,1,0},{0.5,0.5,0.5},20);
        check(body&&world.add_body(7,std::move(*body))&&world.add_obstacle(9,{3,1,0},{1,1,1}),"scratch geometry fixture");
        const auto& carrier=*world.body(7);
        const Vec3 local_mount{0.25,0.5,-0.75};
        for(double angle:{-0.48,0.0,0.48}){
            const auto frame=wheel_contact_frame(carrier,local_mount,angle);
            check(norm(frame.mount-carrier.world_point(local_mount))==0&&
                  norm(frame.up-rotate(carrier.pose().rotation,{0,1,0}))==0&&
                  norm(frame.forward-rotate(carrier.pose().rotation,{std::sin(angle),0,std::cos(angle)}))==0&&frame.angle==angle,
                  "wheel frame exact parity");
        }
        TireObstacleCache cache(world,{7,7,999});
        check(cache.dynamic.size()==2&&cache.obstacles.size()==1,"cache preserves valid duplicate prop order");
        const auto uncached=finite_tire_contact(world,Ground{}, {0,2.5,0},{0,1,0},{0,0,1},0.49,1,{7,7,999});
        const auto cached=finite_tire_contact(world,Ground{}, {0,2.5,0},{0,1,0},{0,0,1},0.49,1,{7,7,999},&cache);
        check(uncached&&cached&&cached->dynamic_body==7&&uncached->dynamic_body==cached->dynamic_body&&
              uncached->hit.length==cached->hit.length&&norm(uncached->hit.point-cached->hit.point)==0&&
              norm(uncached->hit.normal-cached->hit.normal)==0,"cached and direct support parity");
        const auto capacity=cache.dynamic.front().shape.boxes.capacity();
        check(world.body(7)->reset({{2,1,0},{}},{}),"move scratch support");
        cache.rebuild(world,{7});
        check(cache.dynamic.size()==1&&cache.dynamic.front().id==7&&cache.dynamic.front().shape.boxes.capacity()==capacity,"reuse compound storage");
        check(std::abs(cache.dynamic.front().shape.boxes.front().center.x-2)<1e-12,"rebuild moved geometry");
        check(world.remove_bodies({7})&&world.remove_obstacle(9),"remove scratch support");
        cache.rebuild(world,{7});
        check(cache.dynamic.empty()&&cache.obstacles.empty(),"no stale geometry after removal");
    }
    // A real dynamic curb at the same pose as the established static
    // side-contact fixture. Predict forces from the pre-step geometry.
    for(double mass:{5.0,100.0}){
        auto design=car();
        for(auto& part:design.parts)if(part.kind=="cab")part.settings["transmission"]={{"tire_model",std::string("rotational")}};
        auto v=Vehicle::create(design);check(bool(v),"dynamic side contact fixture");
        // Preserve the force telemetry from this tick: collision damage
        // may otherwise fracture the vehicle and clear its wheel state.
        v->collision_damage(false);
        check(v->add_prop({90,PropKind::crate,{2.22,0.55,0},{0.10,0.55,0.35},mass,{}}),"dynamic curb");
        const auto& chassis=v->body();
        const auto* curb=v->world().body(90);
        Ground ground;
        std::vector<std::optional<TireSideHit>> sides;
        std::size_t contacts=0,side_count=0;
        for(const auto& w:v->wheels()){
            const auto up=rotate(chassis.pose().rotation,{0,1,0});
            const auto forward=rotate(chassis.pose().rotation,{0,0,1});
            const auto mount=chassis.world_point(w.mount);
            const auto tread=finite_tire_contact(v->world(),ground,mount,up,forward,w.radius,w.rest+w.travel,{90});
            if(tread&&tread->dynamic_body==90)++contacts;
            const double length=tread?std::clamp(tread->hit.length,w.rest-w.travel,w.rest+w.travel):w.rest+w.travel;
            const auto tire=tire_shape(mount-up*length,up,forward,w.radius);
            check(bool(tire),"dynamic curb tire geometry");
            sides.push_back(tire_side_contact(v->world(),*tire,up,{90}));
            if(sides.back()&&sides.back()->dynamic_body==90){++contacts;++side_count;}
        }
        check(side_count>0,"dynamic curb exercises side contact");
        std::vector<double> expected(v->wheels().size());
        for(std::size_t k=0;k<sides.size();++k)if(sides[k]&&sides[k]->dynamic_body==90){
            const auto& s=*sides[k];const auto& w=v->wheels()[k];
            const auto speed=dot(chassis.point_velocity(s.point)-curb->point_velocity(s.point),s.normal);
            const auto inverse=tire_point_inverse_mass(chassis,curb,s.point,s.normal,w.mass_share,contacts);
            expected[k]=tire_side_implicit_load(s.depth,w.spring,w.damping,speed,w.max_force,inverse,dt);
            check(expected[k]>0&&expected[k]<std::clamp(2*w.spring*s.depth-w.damping*speed,0.0,w.max_force),"dynamic curb feedback reduces raw reaction");
        }
        // Exercise the public complete tick rather than the private
        // Arena preparation phase. Wheel force telemetry is sampled before
        // world integration and remains available after the tick.
        check(bool(v->step(dt,{},ground)),"dynamic curb full physics tick");
        check(v->wheels().size()==expected.size(),"dynamic curb preserves wheel count");
        for(std::size_t k=0;k<sides.size();++k)if(expected[k]>0){
            const auto& w=v->wheels()[k];
            check(w.side_contact&&std::abs(w.side_load-expected[k])<1e-8,"production dynamic side response");
        }
    }
    {
        auto design=car();
        for(auto& part:design.parts)if(part.kind=="cab")part.settings["transmission"]={{"tire_model",std::string("rotational")}};
        auto v=Vehicle::create(design);check(bool(v),"predictive vehicle fixture");
        v->collision_damage(false);
        check(v->add_obstacle(90,{2.35,0.55,0},{0.10,0.55,0.35}),"separated curb");
        const auto& chassis=v->body();
        check(v->impulse(v->root_id(),{24/chassis.inverse_mass(),0,0},chassis.pose().center),"lateral approach velocity");
        Ground ground;std::vector<double> expected(v->wheels().size());
        bool predicted=false;
        for(std::size_t k=0;k<v->wheels().size();++k){
            const auto& w=v->wheels()[k];
            const auto up=rotate(chassis.pose().rotation,{0,1,0}),forward=rotate(chassis.pose().rotation,{0,0,1});
            const auto mount=chassis.world_point(w.mount);
            const auto tread=finite_tire_contact(v->world(),ground,mount,up,forward,w.radius,w.rest+w.travel,{});
            const auto length=tread?std::clamp(tread->hit.length,w.rest-w.travel,w.rest+w.travel):w.rest+w.travel;
            const auto tire=tire_shape(mount-up*length,up,forward,w.radius);
            check(bool(tire),"predictive vehicle tire");
            if(tire_side_contact(v->world(),*tire,up,{}))continue;
            const auto hit=tire_side_sweep(v->world(),*tire,up,chassis.point_velocity(tire->center),dt,{});
            if(!hit)continue;
            const auto inverse=tire_point_inverse_mass(chassis,nullptr,hit->point,hit->normal,w.mass_share,1);
            expected[k]=tire_predictive_side_load(dot(chassis.point_velocity(hit->point)-hit->surface_velocity,hit->normal),hit->fraction,inverse,dt,w.max_force);
            predicted|=expected[k]>0;
        }
        check(predicted,"vehicle fixture has an approaching swept side hit");
        run(*v,1,{},ground);
        check(v->wheels().size()==expected.size(),"predictive wheel count preserved");
        for(std::size_t k=0;k<expected.size();++k)if(expected[k]>0){
            const auto& w=v->wheels()[k];
            check(w.side_contact&&w.side_penetration==0&&std::abs(w.side_load-expected[k])<1e-8,"production speculative force before penetration");
        }
    }
    {
        auto sidecar=Vehicle::create(car());check(bool(sidecar),"side contact fixture");
        check(sidecar->add_obstacle(90,{2.22,0.55,0},{0.10,0.55,0.35}),"sidewall obstacle");
        run(*sidecar,1);
        bool touched=false;
        for(const auto& w:sidecar->wheels())touched|=w.side_contact&&w.side_penetration>0&&w.side_load>0;
        check(touched,"side contact recorded");
        // A second vehicle step after separation must not retain side load.
        bool separated=false;
        for(int i=0;i<480&&!separated;++i){
            run(*sidecar,1,{0.8,-0.2,false});
            separated=std::none_of(sidecar->wheels().begin(),sidecar->wheels().end(),[](const auto& w){return w.side_contact;});
        }
        check(separated,"side contact clears after leaving obstacle");
        for(const auto& w:sidecar->wheels())check(w.side_penetration==0&&w.side_load==0,"cleared side telemetry");
    }
    {
        auto stock=car(),raised=stock;
        for(auto& p:raised.parts)if(cv::domain::is_wheel(p))p.settings["wheel_config"]["ride_height"]=30.0;
        auto a=Vehicle::create(stock),b=Vehicle::create(raised);
        check(a&&b,"ride height fixtures");
        for(std::size_t i=0;i<a->wheels().size();++i){
            const auto& base=a->wheels()[i];const auto& high=b->wheels()[i];
            check(base.radius==high.radius&&base.travel==high.travel&&base.spring==high.spring&&base.damping==high.damping,"height independent of tire size and suspension tuning");
            check(std::abs(high.rest-base.rest-0.30)<1e-9&&high.attached&&std::abs(norm(high.mount-high.attachment)-0.5)<1e-9,"physical mount and hub offset");
            check(std::abs(high.center.y-b->body().world_point(high.mount).y+high.rest)<1e-9,"initial hub pose");
        }
        auto ar=run(*a,480),br=run(*b,480);
        check(ar.grounded==6&&br.grounded==6,"raised and stock settled");
        const auto lift=b->body().world_point({0,0,0}).y-a->body().world_point({0,0,0}).y;
        check(lift>0.25&&lift<0.35,"measured clearance gain on flat ground");
    }
    {
        auto design_with_mounts=car();
        for(auto& part:design_with_mounts.parts)if(part.kind=="block"&&std::abs(part.anchor.x)==1)part.kind=part.anchor.z==1?"axle_mount":"suspension_mount";
        auto mounted=Vehicle::create(design_with_mounts);check(bool(mounted),"standalone mounts connected");
        for(const auto& wheel:mounted->wheels()){
            const double expected=wheel.mount.z==1?0.45:0.60;
            check(wheel.attached&&std::abs(wheel.rest-expected)<1e-9&&wheel.radius==cv::domain::wheel_radius,"mount type contributes actual hub drop");
        }
        auto rotated=design_with_mounts;
        for(auto& part:rotated.parts)if(part.kind=="axle_mount"||part.kind=="suspension_mount")part.yaw=1;
        check(!Vehicle::create(rotated),"reject unsupported mount orientation");
    }
    {
        auto design_with_axle=car();
        std::erase_if(design_with_axle.parts,[](const auto& p){return p.kind=="block"&&p.anchor.x!=0;});
        for(auto& p:design_with_axle.parts)if(p.kind=="block"&&p.anchor.x==0)p.kind="paired_axle";
        auto axle_vehicle=Vehicle::create(design_with_axle);
        check(bool(axle_vehicle)&&axle_vehicle->wheels().size()==6,"paired crossmembers physically admitted");
        for(const auto& wheel:axle_vehicle->wheels()){
            check(wheel.attached&&std::abs(wheel.rest-0.45)<1e-9,"paired crossmember physical drop");
            check(wheel.radius==cv::domain::wheel_radius,"paired axle retains tire radius");
        }
        auto settled=run(*axle_vehicle,480);
        check(settled.grounded==6&&norm(axle_vehicle->body().velocity())<0.2,"paired axle heights settle");
        auto rotated=design_with_axle;
        for(auto& p:rotated.parts)if(p.kind=="paired_axle"&&p.anchor.z==0)p.yaw=1;
        check(!Vehicle::create(rotated),"reject rotated crossmember with original wheels");
    }
    // Destroy the shared support: one wheel has a real alternate face,
    // the other has none. Neither may keep the destroyed crossmember drop.
    {
        auto draft=car();
        std::erase_if(draft.parts,[](const auto& p){return p.kind=="block"&&p.anchor.z==-1&&p.anchor.x!=0;});
        for(auto& p:draft.parts)if(p.kind=="block"&&p.anchor.z==-1&&p.anchor.x==0)p.kind="paired_axle";
        check(cv::domain::add_part(draft,"block",{2,0,-2})==Fault::none&&
              cv::domain::add_part(draft,"block",{1,0,-2})==Fault::none,"alternate wheel support");
        cv::domain::Index ix;check(cv::domain::index(draft,ix)==Fault::none,"fracture fixture index");
        const auto axle=ix.occupancy.at({0,0,-1}),left=ix.occupancy.at({-2,0,-1}),right=ix.occupancy.at({2,0,-1});
        auto fractured=Vehicle::create(draft);check(bool(fractured),"paired fracture vehicle");
        check(fractured->hit_part(axle,10000),"destroy paired crossmember");
        check(fractured->damage().destroyed().contains(axle)&&fractured->wheels().size()==5,"unsupported wheel becomes debris");
        check(std::none_of(fractured->wheels().begin(),fractured->wheels().end(),[&](const auto& w){return w.id==left;}),"no phantom left suspension");
        auto remaining=std::find_if(fractured->wheels().begin(),fractured->wheels().end(),[&](const auto& w){return w.id==right;});
        check(remaining!=fractured->wheels().end()&&remaining->attached&&std::abs(remaining->rest-0.30)<1e-9,"fallback support removes destroyed mount drop");
        check(norm(remaining->attachment-remaining->mount-Vec3{0,0,-0.5})<1e-9,"fallback uses surviving face");
        check(fractured->part_owner(left)!=fractured->part_owner(right),"debris independent of surviving wheel");
        check(fractured->design()==draft,"fracture preserves source blueprint");
        run(*fractured,120);
    }
    // Ballast is real catalog mass, not an external force or a pose reset.
    // Cross three graded ramps with paired axles and unchanged collision.
    for(double height:{0.10,0.20,0.30})for(bool reverse:{false,true}){
        auto draft=car();
        std::erase_if(draft.parts,[](const auto& p){return p.kind=="block"&&p.anchor.x!=0;});
        for(auto& p:draft.parts)if(p.kind=="block"&&p.anchor.x==0)p.kind="paired_axle";
        check(cv::domain::add_part(draft,"reinforced_block",{0,1,-1})==Fault::none,"loaded axle ballast");
        auto loaded=Vehicle::create(draft,{0,1,reverse?14.0:0.0});check(bool(loaded),"loaded axle vehicle");
        Ground ground;ground.base=Surface::gravel;
        std::vector<double> heights(17*33);
        for(unsigned z=0;z<33;++z){
            const double world_z=double(z)-16;
            const double rise=std::clamp((world_z-3)/2,0.0,1.0),fall=std::clamp((11-world_z)/2,0.0,1.0);
            for(unsigned x=0;x<17;++x)heights[z*17+x]=height*std::min(rise,fall);
        }
        auto field=Heightfield::create(17,33,-8,-16,1,heights,std::vector<Surface>(16*32,Surface::gravel));
        check(bool(field),"loaded ramp heightfield");ground.field=std::make_shared<Heightfield>(*field);
        auto settled=run(*loaded,480,{},ground);check(settled.grounded==6,"loaded axle flat settlement");
        double peak=loaded->body().pose().center.y;unsigned ticks=0;
        const double start_y=peak;
        const auto finished=[&](){return reverse?loaded->body().pose().center.z<=2:loaded->body().pose().center.z>=12;};
        while(!finished()&&ticks<2400){
            const auto report=loaded->step(dt,{reverse?-0.6:0.6,0,false},ground);
            check(bool(report)&&loaded->cab_operational()&&loaded->wheels().size()==6,"loaded ramp vehicle intact");
            check(rotate(loaded->body().pose().rotation,{0,1,0}).y>0.5,"loaded ramp stays upright");
            peak=std::max(peak,loaded->body().pose().center.y);++ticks;
        }
        check(finished()&&peak-start_y>height*0.5,"loaded ramp traversal");
        std::cout<<"PAIRED_RAMP height="<<height<<" reverse="<<reverse<<" ticks="<<ticks<<" peak_lift="<<peak-start_y<<'\n';
    }
    // A real vertical-faced deck, not a heightfield ramp. Keep all body
    // and tire collisions and damage active. Stock car must pass 10/20 cm;
    // 30 cm stock is a measured capability probe (S03C stalled).
    // A separate traction-oriented configuration must pass 30 cm with
    // exactly the same deck, tire radius, payload and tick limit.
    for(double height:{0.10,0.20,0.30})for(bool reverse:{false,true})for(bool crawler:{false,true}){
        if(crawler&&height<0.30)continue;
        auto draft=car();
        std::erase_if(draft.parts,[](const auto& p){return p.kind=="block"&&p.anchor.x!=0;});
        for(auto& p:draft.parts)if(p.kind=="block"&&p.anchor.x==0)p.kind="paired_axle";
        check(cv::domain::add_part(draft,"reinforced_block",{0,1,-1})==Fault::none,"step ballast");
        if(crawler){
            // Real catalog power and traction, not test-only impulses.
            // Six driven hubs with differential steering; symmetric power
            // placement and the same ballast and paired crossmembers.
            for(auto& p:draft.parts){
                if(p.kind=="motor")p.kind="block";
                if(p.kind=="cab")p.settings["transmission"]["steering_mode"]=std::string("differential");
                if(cv::domain::is_wheel(p))p.kind="wheel_offroad_drive";
            }
            check(cv::domain::add_part(draft,"motor_heavy",{-1,1,1})==Fault::none&&
                  cv::domain::add_part(draft,"motor_heavy",{1,1,1})==Fault::none,"crawler symmetric motors");
        }
        auto v=Vehicle::create(draft,{0,1,reverse?14.0:0.0});check(bool(v),"step vehicle");
        for(const auto& w:v->wheels())check(w.radius==cv::domain::wheel_radius,"unchanged step tire radius");
        check(v->add_obstacle(90,{0,height*0.5,7},{4,height*0.5,2}),"solid vertical deck");
        Ground ground;ground.base=Surface::gravel;
        check(run(*v,480,{},ground).grounded==6,"step approach settled");
        const auto start=v->body().pose().center.y;
        double peak=start;unsigned ticks=0,deck_ticks=0;
        const auto finished=[&](){return reverse?v->body().pose().center.z<3:v->body().pose().center.z>11;};
        while(!finished()&&ticks<2400){
            const double throttle=crawler?1.0:0.6;
            auto report=v->step(dt,{reverse?-throttle:throttle,0,false},ground);
            check(report&&v->cab_operational()&&v->wheels().size()==6,"vertical deck vehicle intact");
            check(rotate(v->body().pose().rotation,{0,1,0}).y>0.5,"vertical deck upright");
            peak=std::max(peak,v->body().pose().center.y);
            if(v->body().pose().center.z>6&&v->body().pose().center.z<8&&report->grounded==6)++deck_ticks;
            ++ticks;
        }
        const bool passed=finished()&&peak-start>height*0.5&&deck_ticks>0;
        std::cout<<"PAIRED_STEP height="<<height<<" reverse="<<reverse<<" crawler="<<crawler<<" ticks="<<ticks<<" z="<<v->body().pose().center.z
                 <<" lift="<<peak-start<<" deck_ticks="<<deck_ticks<<" traversed="<<passed<<std::endl;
        if(!passed){
            const auto pose=v->body().pose();
            std::cout<<"PAIRED_STEP_STOP up="<<rotate(pose.rotation,{0,1,0}).y<<" speed="<<norm(v->body().velocity())<<std::endl;
            for(const auto& w:v->wheels())std::cout<<"STEP_WHEEL id="<<w.id<<" x="<<w.mount.x<<" z="<<w.mount.z<<" load="<<w.load
                <<" drive="<<w.drive_request<<" side="<<w.side_load<<" compression="<<w.compression<<" contact="<<w.contact<<std::endl;
        }
        if(crawler||height<0.30)check(passed,"loaded vertical step traversal");
        else check(std::isfinite(peak)&&v->cab_operational(),"stock 30cm capability probe remains bounded");
    }
    // A force sample at one solver tick is not a static load measurement.
    // Integrate a full second and require mirrored load response, total
    // support, all contacts and upright attitude throughout the window.
    for(int side:{-1,1}){
        auto draft=car();
        std::erase_if(draft.parts,[](const auto& p){return p.kind=="block"&&p.anchor.x!=0;});
        for(auto& p:draft.parts)if(p.kind=="block"&&p.anchor.x==0)p.kind="paired_axle";
        check(cv::domain::add_part(draft,"reinforced_block",{side,1,0})==Fault::none,"asymmetric ballast");
        auto loaded=Vehicle::create(draft);check(bool(loaded),"asymmetric vehicle");
        check(run(*loaded,600).grounded==6,"asymmetric load settled");
        double left=0,right=0,peak_speed=0,peak_spin=0;
        for(unsigned tick=0;tick<120;++tick){
            const auto report=loaded->step(dt);
            check(report&&report->grounded==6,"continuous asymmetric wheel support");
            check(rotate(loaded->body().pose().rotation,{0,1,0}).y>0.95,"asymmetric vehicle stable");
            for(const auto& w:loaded->wheels())(w.mount.x<0?left:right)+=w.load/120;
            peak_speed=std::max(peak_speed,norm(loaded->body().velocity()));
            peak_spin=std::max(peak_spin,norm(loaded->body().angular_velocity()));
        }
        const double weight=9.81/loaded->body().inverse_mass();
        std::cout<<"PAIRED_ASYM side="<<side<<" left="<<left<<" right="<<right<<" weight="<<weight
                 <<" speed="<<peak_speed<<" spin="<<peak_spin<<" com_x="<<loaded->body().pose().center.x<<std::endl;
        check(std::isfinite(left+right)&&std::abs(left+right-weight)<weight*0.05,"asymmetric averaged weight support");
        check(side*(right-left)>0,"ballast shifts measured wheel loading");
    }
    // Compare measured average compression with the actual linear force
    // estimate on flat ground, away from bump stops and impact contacts.
    {
        auto draft=car();
        for(auto& p:draft.parts)if(cv::domain::is_wheel(p))p.settings["wheel_config"]["ride_height"]=30.0;
        auto v=Vehicle::create(draft);check(bool(v),"sag vehicle");
        run(*v,600);
        double sag=0,expected=0;
        for(unsigned tick=0;tick<120;++tick){
            auto report=v->step(dt);check(report&&report->grounded==6,"sag all wheels supported");
            for(const auto& w:v->wheels()){
                check(w.bump_penetration<1e-8&&w.suspension_length>=w.rest-w.travel&&w.suspension_length<=w.rest+w.travel,"sag within stroke");
                sag+=w.compression;expected+=w.load/w.spring;
            }
        }
        const double count=120*6;
        std::cout<<"SUSPENSION_SAG measured="<<sag/count<<" linear="<<expected/count<<std::endl;
        check(sag/count>0&&std::abs(sag-expected)/count<0.015,"measured average sag matches linear estimate");
    }
    auto design=car();auto v=Vehicle::create(design);check(bool(v)&&v->wheels().size()==6,"six wheel setup");
    auto r=run(*v,360);
    check(r.grounded==6&&norm(v->body().velocity())<0.15,"suspension equilibrium");
    double total=0;for(auto& w:v->wheels())total+=w.load;
    check(total>1000&&std::isfinite(total),"supported weight");
    const auto axles=axle_loads(v->wheels());
    check(axles.size()==3,"three physical axles");
    double measured=0;
    for(const auto& a:axles){
        check(a.wheels==2&&a.grounded==2&&a.left>0&&a.right>0&&a.center==0,"axle contact distribution");
        check(std::abs(a.load-a.left-a.right-a.center)<1e-8,"axle load conserved");
        measured+=a.load;
    }
    check(std::abs(total-measured)<1e-8,"vehicle support equals axle loads");
    {
        auto wheels=v->wheels();auto separate=wheels.front();separate.owner+=1000;
        separate.contact=false;separate.load=500;separate.bump_penetration=1;separate.grip_limited=true;wheels.push_back(separate);
        auto groups=axle_loads(wheels);
        check(groups.size()==4&&groups.back().wheels==1&&groups.back().grounded==0&&groups.back().load==0&&groups.back().bottomed==0&&groups.back().limited==0,"exclude stale airborne telemetry and separate rigid bodies");
    }
    r=run(*v,240,{0.6,0,false});
    check(r.speed>1&&v->body().pose().center.z>1,"forward motion");
    r=run(*v,120,{0.4,0.35,false});
    check(std::abs(v->body().pose().rotation.y)>0.01,"steering");
    const double speed=norm(v->body().velocity());
    run(*v,240,{0,0,true});
    check(norm(v->body().velocity())<speed*0.4,"braking");
    auto electric=Vehicle::create(car(true,true));auto dead=Vehicle::create(car(true,false));
    check(bool(electric)&&bool(dead),"electric setup");
    run(*electric,360);run(*dead,360);
    auto powered=run(*electric,120,{0.5,0,false});
    auto unpowered=run(*dead,120,{0.5,0,false});
    check(powered.motor_force>0&&powered.delivered_energy>0&&unpowered.motor_force==0,"energy drives physics");
    check(powered.speed>1&&std::abs(unpowered.speed)<0.2,"electric movement");
    auto road=Vehicle::create(design),mud=Vehicle::create(design);
    check(bool(road)&&bool(mud),"surface setup");
    run(*road,360);run(*mud,360);
    auto asphalt=run(*road,240,{0.8,0,false});
    Ground muddy;muddy.base=Surface::mud;
    auto dirt=run(*mud,240,{0.8,0,false},muddy);
    check(asphalt.speed>dirt.speed+0.1,"surface resistance");
    for(auto& w:mud->wheels())check(w.surface==Surface::mud,"wheel material");
    auto settings=car();
    for(auto& p:settings.parts)if(p.kind=="cab")p.settings["transmission"]={{"mode",std::string("manual")},{"profile",std::string("crawl")}};
    auto manual=Vehicle::create(settings);check(bool(manual),"manual");
    check(manual->shift(-1),"neutral shift");run(*manual,360);
    auto neutral=run(*manual,120,{1,0,false});check(neutral.gear==0&&std::abs(neutral.speed)<0.2,"neutral disconnect");
    check(manual->shift(1),"first gear");auto first=run(*manual,240,{1,0,false});check(first.speed>1,"first gear drive");
    check(!manual->step(1)&&!manual->step(dt,{NAN,0,false}),"invalid input");
    std::cout<<"vehicle physics checks passed\n";
}
