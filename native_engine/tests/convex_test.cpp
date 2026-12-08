#include "vehicle_physics.h"
#include <cstdlib>
#include <iostream>
using namespace cv::physics;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
bool near(double a,double b,double e=1e-7){return std::abs(a-b)<e;}
int main(){
    auto c=Body::cylinder({0,2,0},0.5,0.7,20);
    check(c&&c->shape_kind()==ShapeKind::prism24,"cylinder");
    check(near(c->angular_inverse_mass({0,1,0}),1.0/2.5),"axial inertia");
    check(!Body::cylinder({},0,1,20),"invalid radius");
    auto shape=collider(*c);check(shape.boxes.size()==1&&shape.boxes[0].kind==ShapeKind::prism24,"shape propagation");
    const auto b=shape.boxes[0];
    check(near(bounds(b).high.y,2.7)&&near(bounds(b).high.x,0.5),"bounds");
    auto corner=make_box({0.49,2,0.49},{0.04,0.04,0.04});
    check(corner&&overlaps(bounds(b),bounds(*corner))&&!intersect(b,*corner),"not a square collision hull");
    auto touching=make_box({0.55,2,0},{0.1,0.1,0.1});
    auto contact=intersect(b,*touching);check(contact&&contact->depth>0&&contact->normal.x>0.9,"prism box");
    auto second=make_cylinder({0.8,2,0},0.5,0.7);
    check(second&&intersect(b,*second)&&intersect(*second,b),"prism pair");
    auto remote=make_cylinder({1.2,2,0},0.5,0.7);
    check(remote&&!intersect(b,*remote),"prism separation");
    auto ray=ray_box(b,{0,4,0},{0,-1,0},4);
    check(ray&&near(ray->point.y,2.7)&&ray->normal.y>0.99,"cap ray");
    check(!ray_box(b,{0.49,4,0.49},{0,-1,0},4),"corner ray miss");
    auto side=ray_box(b,{2,2,0},{-1,0,0},4);
    check(side&&near(side->point.x,0.5)&&side->normal.x>0.95,"side ray");
    constexpr double dt=1.0/120;
    // A finite tire crosses a thin barrier completely between two poses.
    const auto tire=tire_shape({0,1,0},{0,1,0},{0,0,1},0.49);
    check(bool(tire),"swept tire fixture");
    World barriers;
    check(barriers.add_obstacle(10,{0.6,1,0},{0.02,0.7,0.6})&&
          barriers.add_obstacle(11,{1.0,1,0},{0.02,0.7,0.6}),"thin tire barriers");
    auto end=*tire;end.center.x+=2;
    check(!tire_side_contact(barriers,*tire,{0,1,0},{})&&!tire_side_contact(barriers,end,{0,1,0},{}),"discrete misses entire crossing");
    auto swept=tire_side_sweep(barriers,*tire,{0,1,0},{240,0,0},dt,{});
    check(swept&&swept->predicted&&swept->depth==0&&near(swept->fraction,0.21)&&swept->normal.x<-0.99,"earliest swept side crossing");
    check(!tire_side_sweep(barriers,*tire,{0,1,0},{-240,0,0},dt,{}),"moving away misses");
    check(!tire_side_sweep(barriers,*tire,{0,1,0},{240,0,0},0,{}),"invalid sweep step");
    World top;
    check(top.add_obstacle(12,{0,0,0},{2,0.1,2}),"top surface");
    check(!tire_side_sweep(top,*tire,{0,1,0},{0,-240,0},dt,{}),"top contact not a side impact");
    World moving;
    check(moving.add_kinematic_box(13,{0.19,1,0},{0.01,0.6,0.6},{-3,0,0}),"moving barrier");
    auto moving_hit=tire_side_sweep(moving,*tire,{0,1,0},{},dt,{});
    check(moving_hit&&near(moving_hit->fraction,0.8)&&moving_hit->surface_velocity.x==-3,"moving barrier reaches stationary tire");
    World dynamic;
    // Dynamic bodies enforce a minimum half extent of 0.05 m, unlike
    // static obstacle geometry. Keep this fixture within that contract.
    check(!add_prop(dynamic,{14,PropKind::crate,{0.6,1,0},{0.02,0.7,0.6},10,{}}),"invalid thin dynamic body rejected");
    constexpr double dynamic_half=0.05;
    check(add_prop(dynamic,{14,PropKind::crate,{0.6,1,0},{dynamic_half,0.7,0.6},10,{}}),"dynamic swept barrier");
    auto* moving_body=dynamic.body(14);
    check(moving_body->add_impulse({-120,0,0},moving_body->pose().center),"dynamic barrier velocity");
    auto dynamic_hit=tire_side_sweep(dynamic,*tire,{0,1,0},{48,0,0},dt,{14});
    const double dynamic_fraction=(0.6-dynamic_half-tire_half_width)/((48+12)*dt);
    check(near(dynamic_fraction,0.78),"dynamic fixture analytic time of impact");
    check(dynamic_hit&&dynamic_hit->predicted&&dynamic_hit->dynamic_body==14&&near(dynamic_hit->fraction,dynamic_fraction)&&dynamic_hit->normal.x<-0.99,"dynamic relative swept crossing");
    check(!tire_side_sweep(dynamic,*tire,{0,1,0},{48,0,0},dt,{}),"excluded body not swept");
    // Pure obstacle rotation: neither center moves, but the long box
    // rotates into the stationary tread. Translation alone cannot see it.
    World rotating;
    check(add_prop(rotating,{15,PropKind::crate,{0.65,1,0},{0.05,0.2,0.7},10,{}}),"rotating obstacle");
    auto* rotor=rotating.body(15);
    const double omega=std::acos(-1.0)/(2*dt);
    check(rotor->add_angular_impulse({0,omega/rotor->angular_inverse_mass({0,1,0}),0}),"obstacle angular velocity");
    check(!tire_side_contact(rotating,*tire,{0,1,0},{15}),"rotating obstacle starts separated");
    check(!tire_side_sweep(rotating,*tire,{0,1,0},{},dt,{15}),"translation misses pure rotation");
    std::size_t budget=512;
    const auto rotating_hit=tire_side_sweep(rotating,*tire,{0,1,0},{},dt,{15},nullptr,&budget);
    check(rotating_hit&&rotating_hit->predicted&&rotating_hit->dynamic_body==15&&rotating_hit->fraction>0&&rotating_hit->fraction<1&&finite(rotating_hit->point),"angular obstacle crossing");
    check(budget<512&&budget>=448,"angular pair budget");
    {
        const TireObstacleCache cache(rotating,{15});
        std::size_t cached_budget=512;
        const auto cached=tire_side_sweep(rotating,*tire,{0,1,0},{},dt,{15},nullptr,&cached_budget,&cache);
        check(cached&&cached_budget==budget&&cached->fraction==rotating_hit->fraction&&cached->dynamic_body==rotating_hit->dynamic_body&&
            norm(cached->point-rotating_hit->point)==0&&norm(cached->normal-rotating_hit->normal)==0,"cached angular sweep exact parity");
        const TireObstacleCache moving_cache(moving,{});
        const auto cached_moving=tire_side_sweep(moving,*tire,{0,1,0},{},dt,{},nullptr,nullptr,&moving_cache);
        check(cached_moving&&cached_moving->fraction==moving_hit->fraction&&cached_moving->obstacle==moving_hit->obstacle&&
            norm(cached_moving->surface_velocity-moving_hit->surface_velocity)==0,"cached moving sweep exact parity");
        const TireObstacleCache dynamic_cache(dynamic,{14});
        const auto cached_dynamic=tire_side_sweep(dynamic,*tire,{0,1,0},{48,0,0},dt,{14},nullptr,nullptr,&dynamic_cache);
        check(cached_dynamic&&cached_dynamic->fraction==dynamic_hit->fraction&&cached_dynamic->dynamic_body==dynamic_hit->dynamic_body&&
            norm(cached_dynamic->point-dynamic_hit->point)==0&&norm(cached_dynamic->normal-dynamic_hit->normal)==0,"cached dynamic sweep exact parity");
    }
    std::size_t empty_budget=0;
    check(!tire_side_sweep(rotating,*tire,{0,1,0},{},dt,{15},nullptr,&empty_budget)&&empty_budget==0,"angular budget exhaustion fallback");
    // Pure carrier yaw changes the tire's orientation, without rim spin.
    World yaw_wall;
    check(yaw_wall.add_obstacle(16,{0.35,1,0},{0.02,0.7,0.7}),"carrier rotation wall");
    auto carrier=Body::box({0,1,0},{0.5,0.5,0.5},100);
    check(bool(carrier),"carrier body");
    check(carrier->add_angular_impulse({0,omega/carrier->angular_inverse_mass({0,1,0}),0}),"carrier angular velocity");
    check(!tire_side_contact(yaw_wall,*tire,{0,1,0},{}),"carrier initially separated");
    budget=512;
    const auto yaw_hit=tire_side_sweep(yaw_wall,*tire,{0,1,0},{},dt,{},&*carrier,&budget);
    check(yaw_hit&&yaw_hit->predicted&&yaw_hit->fraction>0&&yaw_hit->fraction<1&&finite(yaw_hit->point),"carrier angular crossing");
    check(!tire_side_sweep(yaw_wall,*tire,{0,1,0},{},dt,{}),"carrier translation misses yaw crossing");
    // Zero angular velocity retains exact translation and spends no probes.
    budget=512;
    const auto parity=tire_side_sweep(barriers,*tire,{0,1,0},{240,0,0},dt,{},nullptr,&budget);
    check(parity&&near(parity->fraction,swept->fraction)&&budget==512,"translation fast path parity");
    // The carrier itself reaches the wall later than its offset tire.
    // Rechecking actual integrated motion clips to the wheel TOI even
    // when the bounded speculative force could not stop the vehicle.
    for(bool enabled:{false,true}){
        World guard;
        auto body=Body::box({0,2,0},{0.2,0.2,0.2},100);
        check(body&&guard.add_body(1,std::move(*body))&&guard.add_obstacle(20,{1.6,2,0},{0.02,0.7,0.7}),"wheel guard world");
        auto* carrier_body=guard.body(1);
        check(carrier_body->add_impulse({24000,0,0},carrier_body->pose().center),"wheel guard high velocity");
        auto proxy=tire_shape({1,2,0},{0,1,0},{0,0,1},0.49);
        check(bool(proxy),"wheel guard proxy");
        guard.enable_ccd(enabled);
        const auto result=guard.step(dt,{},nullptr,{{1,20,*proxy}});
        check(bool(result),"wheel guard tick");
        if(enabled){
            check(result->ccd_contacts>0&&near(carrier_body->pose().center.x,0.42,1e-4),"wheel TOI precedes chassis impact");
            check(result->normal_impulse>0&&std::abs(carrier_body->velocity().x)<240,"wheel normal constraint reduces approach");
            check(std::abs(carrier_body->velocity().z)<1e-8,"wheel guard no tangential impulse");
        }else check(carrier_body->pose().center.x>1.9,"CCD disabled retains reference travel");
    }
    // Prescribed motion must use the actual obstacle start and end poses.
    // The existing world clip then keeps the wheel on the entry side
    // through the remainder of the obstacle's tick.
    for(double wall_speed:{-3.0,0.0,3.0}){
        World guard;
        auto body=Body::box({0,2,0},{0.2,0.2,0.2},100);
        check(body&&guard.add_body(1,std::move(*body))&&guard.add_kinematic_box(20,{1.6,2,0},{0.02,0.7,0.7},{wall_speed,0,0}),"moving wheel guard");
        auto* carrier=guard.body(1);
        check(carrier->add_impulse({24000,0,0},carrier->pose().center),"moving guard approach");
        const auto proxy=tire_shape({1,2,0},{0,1,0},{0,0,1},0.49);
        check(bool(proxy),"moving guard tire");
        const auto result=guard.step(dt,{},nullptr,{{1,20,*proxy}});
        const double fraction=0.42/((240-wall_speed)*dt);
        const double expected=240*dt*fraction+std::min(0.0,wall_speed*dt*(1-fraction));
        check(result&&result->ccd_contacts>0&&near(carrier->pose().center.x,expected,1e-4),"relative wheel guard TOI and remaining motion");
        check(result->normal_impulse>0&&std::abs(carrier->velocity().z)<1e-8,"moving guard normal-only impulse");
        const auto& obstacle=guard.obstacles().at(20);
        check(near(obstacle.center.x,1.6+wall_speed*dt),"kinematic obstacle retains prescribed endpoint");
        check(carrier->pose().center.x+1+tire_half_width<=obstacle.center.x-0.02+1e-4,"wheel remains on entry side");
    }
    // A prescribed obstacle can strike a stationary wheel while leaving
    // the carrier's normal collision hull completely untouched.
    {
        World guard;
        auto body=Body::box({0,2,0},{0.2,0.2,0.2},100);
        check(body&&guard.add_body(1,std::move(*body))&&guard.add_kinematic_box(20,{1.20,2,0},{0.02,0.7,0.7},{-3,0,0}),"stationary tire moving obstacle");
        const auto proxy=tire_shape({1,2,0},{0,1,0},{0,0,1},0.49);
        check(bool(proxy),"stationary tire proxy");
        const auto result=guard.step(dt,{},nullptr,{{1,20,*proxy}});
        check(result&&result->ccd_contacts>0&&near(guard.body(1)->pose().center.x,-0.005,1e-4),"moving obstacle pushes stationary tire");
        check(result->normal_impulse>0&&guard.body(1)->velocity().x<0,"stationary carrier receives normal impulse");
    }
    // Registered candidates are only hints: no relative crossing means
    // no world CCD contact or artificial clipping.
    {
        World guard;
        auto body=Body::box({0,2,0},{0.2,0.2,0.2},100);
        check(body&&guard.add_body(1,std::move(*body))&&guard.add_kinematic_box(20,{1.6,2,0},{0.02,0.7,0.7},{3,0,0}),"co-moving guard");
        auto* carrier=guard.body(1);
        check(carrier->add_impulse({300,0,0},carrier->pose().center),"co-moving carrier velocity");
        const auto proxy=tire_shape({1,2,0},{0,1,0},{0,0,1},0.49);
        check(bool(proxy),"co-moving proxy");
        const auto result=guard.step(dt,{},nullptr,{{1,20,*proxy}});
        check(result&&result->ccd_contacts==0&&near(result->normal_impulse,0),"no relative crossing, no impulse");
        check(near(carrier->pose().center.x,3*dt)&&near(carrier->velocity().x,3),"co-moving carrier motion preserved");
        check(near(guard.obstacles().at(20).center.x,1.6+3*dt),"co-moving obstacle motion preserved");
    }
    // Finite-mass CCD must clip both actual trajectories to the same
    // impact fraction, then exchange only normal impulses. Exercise both
    // ID orders because the common contact solver canonicalizes the pair.
    for(double mass:{5.0,100.0,1000.0})for(bool reversed:{false,true}){
        World guard;
        const BodyId carrier_id=reversed?20:1,obstacle_id=reversed?1:20;
        auto body=Body::box({0,2,0},{0.2,0.2,0.2},100);
        check(body&&guard.add_body(carrier_id,std::move(*body))&&
              add_prop(guard,{obstacle_id,PropKind::crate,{1.6,2,0},{0.05,0.7,0.7},mass,{}}),"finite mass wheel guard");
        auto* carrier=guard.body(carrier_id);auto* obstacle=guard.body(obstacle_id);
        check(carrier->add_impulse({24000,0,0},carrier->pose().center)&&
              obstacle->add_impulse({-12*mass,0,0},obstacle->pose().center),"dynamic guard velocities");
        const auto energy=[](const Body& b){
            return 0.5*(dot(b.velocity(),b.velocity())/b.inverse_mass()+dot(b.angular_momentum(),b.angular_velocity()));
        };
        const auto momentum_before=carrier->velocity()*100+obstacle->velocity()*mass;
        const double energy_before=energy(*carrier)+energy(*obstacle);
        const auto proxy=tire_shape({1,2,0},{0,1,0},{0,0,1},0.49);
        check(bool(proxy),"finite mass wheel proxy");
        const auto result=guard.step(dt,{},nullptr,{{carrier_id,obstacle_id,*proxy}});
        const double fraction=(1.6-0.05-1-tire_half_width)/((240+12)*dt);
        check(result&&result->ccd_contacts==1&&result->normal_impulse>0,"dynamic wheel guard wins earliest event");
        check(near(carrier->pose().center.x,240*dt*fraction,1e-4)&&
              near(obstacle->pose().center.x,1.6-12*dt*fraction,1e-4),"both bodies clipped to common TOI");
        check(near(carrier->pose().center.x+1+tire_half_width,obstacle->pose().center.x-0.05,1e-4),"dynamic wheel entry side");
        check(norm(carrier->velocity()*100+obstacle->velocity()*mass-momentum_before)<1e-6,"dynamic wheel impulse conserves linear momentum");
        check(energy(*carrier)+energy(*obstacle)<=energy_before+1e-6,"dynamic wheel normal impulse dissipates");
        check(carrier->velocity().x<240&&obstacle->velocity().x>-12&&
              std::abs(carrier->velocity().z)+std::abs(obstacle->velocity().z)<1e-8,"dynamic wheel opposing normal impulses");
    }
    // A linked obstacle may not be independently rewound, even if a
    // wheel hint requests a collision. Chassis is far from this target.
    {
        World guard;
        auto body=Body::box({0,2,0},{0.2,0.2,0.2},100);
        check(body&&guard.add_body(1,std::move(*body))&&
              add_prop(guard,{20,PropKind::crate,{1.20,2,0},{0.05,0.7,0.7},10,{}}),"linked wheel guard fixture");
        check(guard.anchor(20,{1.20,2,0}),"linked obstacle anchor");
        const auto proxy=tire_shape({1,2,0},{0,1,0},{0,0,1},0.49);
        check(bool(proxy),"linked wheel proxy");
        // Use a separated pose to exercise the linked-body restriction.
        auto separated=*proxy;separated.center.x=0.9;
        auto* carrier=guard.body(1);
        check(carrier->add_impulse({1200,0,0},carrier->pose().center),"linked guard approach");
        const auto result=guard.step(dt,{},nullptr,{{1,20,separated}});
        check(result&&result->ccd_contacts==0&&near(carrier->pose().center.x,12*dt),"linked body guard is excluded");
    }
    // The first listed compound shape need not be the first hit.
    // Reversing shape order must preserve the earliest physical event.
    for(bool reverse:{false,true}){
        World guard;
        auto body=Body::box({0,2,0},{0.2,0.2,0.2},100);
        std::vector<MassBox> parts(3);
        parts[0].center={2.2,2,0};parts[1].center={1.6,2,0};parts[2].center={1.4,2,3};
        for(auto& part:parts){part.half={0.05,0.7,0.7};part.mass=10;}
        if(reverse)std::reverse(parts.begin(),parts.end());
        auto target=Body::compound(parts);
        check(body&&target&&guard.add_body(1,std::move(*body))&&guard.add_body(20,std::move(*target)),"compound wheel target");
        auto* carrier=guard.body(1);auto* obstacle=guard.body(20);
        check(collider(*obstacle).boxes.size()==3,"compound target shape count");
        const auto initial=obstacle->pose().center;
        check(carrier->add_impulse({24000,0,0},carrier->pose().center)&&
              obstacle->add_impulse({-360,0,0},initial),"compound relative velocities");
        const auto proxy=tire_shape({1,2,0},{0,1,0},{0,0,1},0.49);
        check(bool(proxy),"compound wheel proxy");
        const auto result=guard.step(dt,{},nullptr,{{1,20,*proxy}});
        const double fraction=(1.6-0.05-1-tire_half_width)/((240+12)*dt);
        check(result&&result->ccd_contacts==1&&result->normal_impulse>0,"compound earliest wheel event");
        check(near(carrier->pose().center.x,240*dt*fraction,1e-4)&&
              near(obstacle->pose().center.x,initial.x-12*dt*fraction,1e-4),"compound TOI independent of shape order");
        check(norm(carrier->velocity()*100+obstacle->velocity()*30-Vec3{23640,0,0})<1e-6,"compound linear momentum");
    }
    // Actual world angular motion, rather than a pre-force prediction,
    // brings a rotating obstacle into an offset stationary wheel.
    {
        World guard;
        auto body=Body::box({-2,1,0},{0.2,0.2,0.2},100);
        check(body&&guard.add_body(1,std::move(*body))&&
              add_prop(guard,{20,PropKind::crate,{0.65,1,0},{0.05,0.2,0.7},10,{}}),"angular wheel guard");
        auto* rotor=guard.body(20);
        const auto from=rotor->pose().rotation;
        const double omega=std::acos(-1.0)/(2*dt);
        check(rotor->add_angular_impulse({0,omega/rotor->angular_inverse_mass({0,1,0}),0}),"angular guard velocity");
        const auto proxy=tire_shape({0,1,0},{0,1,0},{0,0,1},0.49);
        check(bool(proxy),"angular guard proxy");
        const auto result=guard.step(dt,{},nullptr,{{1,20,*proxy}});
        const double angle=rotation_distance(from,rotor->pose().rotation);
        check(result&&result->ccd_contacts==1&&result->angular_ccd==1,"actual angular wheel event");
        check(angle>0&&angle<std::acos(-1.0)/2,"rotor clipped before endpoint");
        check(norm(guard.body(1)->velocity()*100+rotor->velocity()*10)<1e-6,"angular guard linear momentum");
    }
    World rolling;
    PropDesc barrel{1,PropKind::barrel,{0,0.51,0},{0.5,0.7,0.5},20,rotation_delta({0,0,1},std::acos(-1.0)/2)};
    check(add_prop(rolling,barrel),"barrel prop");
    auto* p=rolling.body(1);
    check(p->add_impulse({0,0,40},p->pose().center),"roll impulse");
    for(int i=0;i<240;++i){
        auto r=rolling.step(dt,{0,-9.81,0},nullptr);
        // World without ground is used for zero-contact tests; add actual
        // ground in the next scenario to verify friction-generated rotation.
        check(bool(r),"free step");
    }
    World groundWorld;check(add_prop(groundWorld,barrel),"ground barrel");
    auto* rollingBody=groundWorld.body(1);
    check(rollingBody->add_impulse({0,0,40},rollingBody->pose().center),"rolling impulse");
    Ground g;
    double maxSpin=0;
    for(int i=0;i<240;++i){
        check(bool(groundWorld.step(dt,{0,-9.81,0},&g)),"rolling tick");
        maxSpin=std::max(maxSpin,std::abs(rollingBody->angular_velocity().x));
    }
    check(rollingBody->pose().center.z>0.3&&maxSpin>0.5&&rollingBody->pose().center.y>0.35,"barrel rolls on ground");
    World impact;
    auto upright=barrel;upright.center={0,2,0};upright.rotation={};
    check(add_prop(impact,upright)&&impact.add_static_cylinder(10,{2,2,0},0.5,1),"static cylinder");
    auto* mover=impact.body(1);check(mover->add_impulse({60,0,0},mover->pose().center),"impact push");
    bool touched=false;
    for(int i=0;i<180;++i){auto r=impact.step(dt,{});check(bool(r),"impact");touched|=r->contacts>0;}
    check(touched&&mover->pose().center.x<1.1,"cylinder collision stops motion");
    auto bad=barrel;bad.id=2;bad.half.z=0.6;
    check(!add_prop(rolling,bad),"non circular descriptor rejected");
    std::cout<<"convex shape checks passed\n";
}
