#pragma once
#include "rigid_body.h"
#include "logic_runtime.h"
#include "transmission.h"
namespace cv::physics {
enum class Surface {asphalt,grass,gravel,mud,ice};
struct SurfaceProfile {double grip,drag,offroad;};
inline SurfaceProfile surface_profile(Surface s){
    switch(s){
        case Surface::grass:return {1.85,0.10,1.12};
        case Surface::gravel:return {1.55,0.18,1.18};
        case Surface::mud:return {0.95,0.65,1.35};
        case Surface::ice:return {0.45,0.035,1};
        default:return {2.5,0,0.88};
    }
}
// Horizontal proving ground; optional material strip along world Z.
// Body and tire contacts share the same plane height.
struct Ground {
    double height{};
    Surface base=Surface::asphalt;
    std::optional<double> boundary;
    Surface beyond=Surface::mud;
    Surface at(Vec3 p)const{return boundary&&p.z>=*boundary?beyond:base;}
};
struct DriverInput {double throttle{},steer{};bool brake{};};
struct WheelState {
    runtime::Id id{};
    Vec3 mount{},center{};
    double radius=0.49,rest{},travel{},spring{},damping{},max_force{},grip{},steer_factor{},drive{},brake{};
    bool offroad{},steering{},driven{},contact{};
    double angle{},compression{},load{},longitudinal{},lateral{},rotation{};
    Surface surface=Surface::asphalt;
};
struct VehicleReport {
    StepReport chassis;
    std::size_t grounded{};
    double motor_force{},requested_energy{},delivered_energy{},speed{};
    int gear=5;
};
class Vehicle {
    Body body_;
    runtime::Energy energy_;
    runtime::Logic logic_;
    Transmission transmission_;
    std::vector<WheelState> wheels_;
    struct Motor {runtime::Id id;double force,draw;bool electric;};
    std::vector<Motor> motors_;
    std::vector<runtime::Id> lamps_,speed_sensors_,tilt_sensors_;
    double mass_{},steer_{};
    Vehicle(Body body,runtime::Energy energy,runtime::Logic logic,Transmission transmission)
        :body_(std::move(body)),energy_(std::move(energy)),logic_(std::move(logic)),transmission_(std::move(transmission)){}
public:
    static std::optional<Vehicle> create(const domain::Blueprint& input,Vec3 origin={0,1,0}){
        domain::Blueprint b;
        if(domain::replace(b,input)!=domain::Fault::none)return std::nullopt;
        domain::Plan plan;
        if(domain::plan(b,plan)!=domain::Fault::none||plan.clusters.size()!=1)return std::nullopt;
        const auto& g=plan.clusters.at(plan.root);
        auto body=Body::create(g,origin,true);
        auto energy=runtime::Energy::create(b);
        auto logic=runtime::Logic::create(b);
        if(!body||!energy||!logic||g.wheels.empty())return std::nullopt;
        domain::Settings cab;
        for(const auto& p:b.parts)if(p.kind=="cab")cab=p.settings;
        Vehicle v(std::move(*body),std::move(*energy),std::move(*logic),Transmission(cab));
        v.mass_=g.properties.mass;
        const double share=v.mass_/static_cast<double>(g.wheels.size());
        for(const auto& p:b.parts){
            const auto& s=*domain::find_spec(p.kind);
            if(s.power>0)v.motors_.push_back({p.id,s.power,s.draw,s.has(domain::Flag::electric)});
            if(p.kind=="lamp")v.lamps_.push_back(p.id);
            if(p.kind=="sensor_speed")v.speed_sensors_.push_back(p.id);
            if(p.kind=="sensor_tilt")v.tilt_sensors_.push_back(p.id);
            if(!s.has(domain::Flag::wheel))continue;
            // Legacy wheels use a vertical suspension and vehicle Z axis.
            // Non-horizontal orientation is not supported by this slice.
            if(p.yaw!=0&&p.yaw!=2)return std::nullopt;
            const auto factor=[&](const char* key){return runtime::number(p.settings,"wheel_config",key,100)/100;};
            WheelState w;
            w.id=p.id;w.mount={double(p.anchor.x),double(p.anchor.y),double(p.anchor.z)};
            w.offroad=s.has(domain::Flag::offroad);w.driven=s.has(domain::Flag::drive);w.steering=s.has(domain::Flag::steer);
            w.rest=(w.offroad?0.38:0.30)*factor("travel");
            w.travel=(w.offroad?0.34:0.24)*factor("travel");
            // Native spring uses N/m and a share of chassis mass. Legacy
            // stiffness is dimensionless in its backend, so retune explicitly.
            w.spring=share*(w.offroad?92.0:120.0)*factor("spring");
            w.damping=2*std::sqrt(w.spring*share)*(w.offroad?0.95:0.85)*factor("damping");
            w.max_force=w.offroad?9000:8000;
            w.grip=factor("grip");w.steer_factor=factor("steering");
            w.drive=factor("drive");w.brake=factor("brake");
            w.center=v.body_.world_point(w.mount);
            v.wheels_.push_back(w);
        }
        return v;
    }
    const Body& body()const{return body_;}
    const std::vector<WheelState>& wheels()const{return wheels_;}
    runtime::Energy& energy(){return energy_;}
    runtime::Logic& logic(){return logic_;}
    bool shift(int direction){return transmission_.shift(direction);}
    std::optional<VehicleReport> step(double dt,DriverInput input={},Ground ground={}){
        if(!std::isfinite(dt)||dt<=0||dt>1.0/30||!std::isfinite(input.throttle)||!std::isfinite(input.steer)||!std::isfinite(ground.height)||(ground.boundary&&!std::isfinite(*ground.boundary)))return std::nullopt;
        const auto orientation=body_.pose().rotation;
        const Vec3 up=rotate(orientation,{0,1,0}),forward=rotate(orientation,{0,0,1});
        const double signed_speed=dot(body_.velocity(),forward);
        runtime::SensorFrame sensors;
        for(auto id:speed_sensors_)sensors[id]=runtime::signal(norm(body_.velocity())/20);
        for(auto id:tilt_sensors_)sensors[id]=runtime::signal(std::acos(std::clamp(up.y,-1.0,1.0))/(std::acos(-1.0)*0.5));
        if(!logic_.apply_relays(energy_)||!energy_.begin(dt))return std::nullopt;
        if(!logic_.tick(energy_,sensors)){energy_.end();return std::nullopt;}
        const auto command=logic_.drive_command(input.throttle,input.brake,energy_);
        const auto gear=transmission_.step(command.throttle,signed_speed,dt,command.brake);
        double available=0;
        for(const auto& m:motors_)if(energy_.alive(m.id)){
            const double fraction=m.electric?energy_.consume(m.id,m.draw*std::abs(gear.demand)*dt):1;
            available+=m.force*fraction;
        }
        for(auto id:lamps_)if(energy_.alive(id)&&logic_.lamp_enabled(id))energy_.consume(id,2*dt);
        energy_.end();
        const double target=std::clamp(input.steer,-1.0,1.0)*0.48;
        steer_+=std::clamp(target-steer_,-3.3*dt,3.3*dt);
        VehicleReport report;
        report.motor_force=available;report.requested_energy=energy_.requested();report.delivered_energy=energy_.delivered();report.gear=gear.gear;
        const double share=mass_/static_cast<double>(wheels_.size());
        for(auto& w:wheels_){
            w.contact=false;w.load=w.compression=w.longitudinal=w.lateral=0;
            w.angle=w.steering?steer_*w.steer_factor:0;
            auto mount=body_.world_point(w.mount);
            w.center=mount-up*w.rest;
            if(!energy_.alive(w.id)||up.y<0.15)continue;
            // Ray along suspension axis. The radius is a vertical support
            // approximation, not a finite cylinder contact manifold.
            const double length=(mount.y-ground.height-w.radius)/up.y;
            if(length>w.rest+w.travel||length<-w.radius)continue;
            const double used=std::clamp(length,w.rest-w.travel,w.rest+w.travel);
            w.center=mount-up*used;
            Vec3 point{w.center.x,ground.height,w.center.z};
            w.surface=ground.at(point);w.contact=true;++report.grounded;
            w.compression=std::max(0.0,w.rest-used);
            const auto pv=body_.point_velocity(point);
            const double vertical=dot(pv,up);
            w.load=std::clamp(w.spring*(w.rest-length)-w.damping*vertical,0.0,w.max_force);
            Vec3 local{std::sin(w.angle),0,std::cos(w.angle)};
            auto heading=rotate(orientation,local);heading.y=0;
            const double length_h=norm(heading);
            if(length_h<1e-8)continue;
            heading=heading/length_h;
            const Vec3 lateral{heading.z,0,-heading.x};
            const double long_speed=dot(pv,heading),lat_speed=dot(pv,lateral);
            const auto profile=surface_profile(w.surface);
            const double mu=profile.grip*0.6*w.grip*(w.offroad?profile.offroad:1);
            // Bounded per-wheel slip correction; force model (not full
            // rotating tire dynamics). Normalize combined force to friction circle.
            const double resist=(0.04+profile.drag)*share*long_speed;
            double longitudinal=(w.driven?available*gear.demand*gear.multiplier*w.drive:0)-resist;
            if(gear.brake)longitudinal=-long_speed*share*w.brake*0.35/dt;
            double side=-lat_speed*share*0.22/dt;
            const double limit=mu*w.load,combined=std::hypot(longitudinal,side);
            if(combined>limit){longitudinal*=limit/combined;side*=limit/combined;}
            w.longitudinal=longitudinal;w.lateral=side;
            w.rotation=std::remainder(w.rotation+long_speed*dt/w.radius,2*std::acos(-1.0));
            if(!body_.add_force(Vec3{0,w.load,0}+heading*longitudinal+lateral*side,point))return std::nullopt;
        }
        auto result=body_.step(dt,{0,-9.81,0},Plane{ground.height,0.8,0});
        if(!result)return std::nullopt;
        report.chassis=*result;report.speed=dot(body_.velocity(),rotate(body_.pose().rotation,{0,0,1}));
        return report;
    }
};
} // namespace cv::physics
