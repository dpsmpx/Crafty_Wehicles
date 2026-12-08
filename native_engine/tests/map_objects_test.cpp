#include "vehicle_physics.h"
#include <cstdlib>
#include <iostream>
using namespace cv::physics;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
bool near(double a,double b,double e=1e-6){return std::abs(a-b)<e;}
int main(){
    auto box=Body::box({0,3,0},{1,0.25,0.6},30);
    check(bool(box),"box body");
    auto shape=collider(*box);
    check(shape.boxes.size()==1&&near(shape.bounds.high.y,3.25)&&near(shape.bounds.high.x,1),"custom geometry");
    check(near(box->inverse_mass(),1.0/30),"mass");
    check(!Body::box({},{0,1,1},10)&&!Body::box({},{1,1,1},0),"invalid box");
    constexpr double dt=1.0/120;
    World props;
    check(add_prop(props,{10,PropKind::crate,{0,1,0},{0.5,0.5,0.5},20,{}}),"crate");
    check(add_prop(props,{11,PropKind::container,{2,1,0},{0.7,0.5,0.4},50,{}}),"container");
    check(!add_prop(props,{10,PropKind::crate,{},{1,1,1},10,{}}),"duplicate id");
    check(props.body(10)->add_impulse({40,0,0},props.body(10)->pose().center),"push");
    bool touched=false;
    for(int i=0;i<240;++i){auto r=props.step(dt,{});check(bool(r),"prop tick");touched|=r->contacts>0;}
    check(touched&&props.body(11)->velocity().x>0.1,"crate pushes container");
    World bridge;
    BridgeDesc d;d.first_id=100;d.start={0,3,0};d.end={0,3,6};d.segments=6;
    auto ids=add_bridge(bridge,d);
    check(ids&&ids->size()==6&&bridge.body_count()==6&&bridge.pins().size()==7,"bridge setup");
    const auto count=bridge.body_count();
    check(!add_bridge(bridge,d)&&bridge.body_count()==count,"atomic duplicate rejection");
    auto invalid=d;invalid.first_id=200;invalid.segment_mass=-1;
    check(!add_bridge(bridge,invalid)&&bridge.body_count()==count,"atomic invalid rejection");
    for(int i=0;i<240;++i){auto r=bridge.step(dt);check(r&&r->broken_pins==0,"bridge under gravity");}
    for(auto id:*ids)check(finite(bridge.body(id)->pose().center)&&bridge.body(id)->pose().center.y>1.0,"bridge remains suspended");
    const auto& first=bridge.pins().front();
    check(first.b==0&&norm(bridge.body(first.a)->point_from_local(first.local_a)-first.local_b)<0.2,"fixed anchor");
    World platform;
    check(add_prop(platform,{30,PropKind::platform,{0,0.25,0},{2,0.25,2},200,{}}),"dynamic platform");
    auto hit=dynamic_wheel_contact(platform,Ground{},{0,1.3,0},{0,1,0},0.49,0.7,{30});
    check(hit&&hit->dynamic_body==30&&near(hit->hit.point.y,0.5),"dynamic support");
    auto excluded=dynamic_wheel_contact(platform,Ground{},{0,1.3,0},{0,1,0},0.49,0.7,{});
    check(!excluded,"unregistered support excluded");
    // The production tire query must hit an edge even if the centre ray
    // misses; the force point must remain near the wheel on a broad deck.
    const Vec3 up{0,1,0},forward{0,0,1};
    auto wide=finite_tire_contact(platform,Ground{},{0.8,1.3,0},up,forward,0.49,0.7,{30});
    check(wide&&wide->dynamic_body==30&&near(wide->hit.length,0.31)&&near(wide->hit.point.y,0.5)&&near(wide->hit.point.x,0.8),"finite tire platform support point");
    check(!finite_tire_contact(platform,Ground{},{0,1.3,0},up,forward,0.49,0.7,{}),"finite tire excludes unregistered body");
    World edge;
    check(edge.add_obstacle(91,{0.22,0.10,0},{0.10,0.10,0.5}),"edge block");
    auto edge_hit=finite_tire_contact(edge,Ground{},{0,1.0,0},up,forward,0.49,0.7,{});
    check(edge_hit&&edge_hit->hit.length<0.4&&near(edge_hit->hit.point.y,0.2),"finite tread catches narrow offset ledge");
    auto miss=finite_tire_contact(edge,Ground{},{-0.25,1.0,0},up,forward,0.49,0.7,{});
    check(miss&&near(miss->hit.length,0.51),"no false support beyond tread");
    World curb;
    // Near edge z=0.30: the raised corner actually intersects the round
    // tread above its flat-ground tangent. At z=0.40 and height 0.20
    // the corner is outside the tire when it is on the ground.
    check(curb.add_obstacle(92,{0,0.1,0.40},{0.4,0.1,0.1}),"curb");
    auto curb_hit=finite_tire_contact(curb,Ground{},{0,0.9,0},up,forward,0.49,0.6,{});
    check(curb_hit&&curb_hit->hit.length<0.41&&curb_hit->hit.normal.y>0.15,"leading tread contacts curb before central ray");
    World wall;
    check(wall.add_obstacle(93,{0.22,0.6,0},{0.10,0.6,0.6}),"wall");
    auto tire=tire_shape({0,0.6,0},up,forward,0.49);
    check(bool(tire),"valid wheel prism");
    auto side=tire_side_contact(wall,*tire,up,{});
    check(side&&side->normal.x<-0.99&&near(side->depth,0.04),"sidewall penetration and outward normal");
    auto turned=tire_shape({0,0.6,0},up,{1,0,0},0.49);
    check(turned&&tire_side_contact(wall,*turned,up,{}),"steered tire uses rotated geometry");
    check(!tire_shape({},up,up,0.49)&&!tire_shape({},up,forward,NAN),"invalid tire basis");
    // Shared prepass geometry retains exact selected contact and tie order
    // for static, moving and registered compound obstacles.
    {
        World mixed;
        check(mixed.add_kinematic_box(41,{0,0.2,0},{1,0.2,1},{0.5,0,0}),"cached moving platform");
        check(mixed.add_obstacle(42,{0.22,0.7,0},{0.1,0.6,0.5}),"cached wall");
        std::vector<MassBox> cells;
        for(int z=-1;z<=1;++z){
            MassBox cell;cell.center={0,0,double(z)};cell.half={0.4,0.2,0.4};cell.mass=5;cells.push_back(cell);
        }
        auto compound=Body::compound(cells,{2,0.4,0});
        check(compound&&mixed.add_body(43,std::move(*compound)),"cached compound");
        const std::vector<BodyId> registered{43,999,43};
        const TireObstacleCache cache(mixed,registered);
        check(cache.obstacles.size()==2&&cache.dynamic.size()==2&&cache.dynamic.front().areas.size()==3,"cache preserves traversal and skips missing IDs");
        for(double x:{-1.0,0.0,0.1,1.0,2.0,3.0})for(double angle:{0.0,0.4}){
            const Vec3 direction{std::sin(angle),0,std::cos(angle)};
            const Vec3 mount{x,1.1,0};
            const auto direct=finite_tire_contact(mixed,Ground{},mount,up,direction,0.49,0.7,registered);
            const auto reused=finite_tire_contact(mixed,Ground{},mount,up,direction,0.49,0.7,registered,&cache);
            check(bool(direct)==bool(reused),"cached tread presence");
            if(direct)check(direct->dynamic_body==reused->dynamic_body&&direct->hit.length==reused->hit.length&&
                norm(direct->hit.point-reused->hit.point)==0&&norm(direct->hit.normal-reused->hit.normal)==0&&
                norm(direct->surface_velocity-reused->surface_velocity)==0&&direct->hit.surface==reused->hit.surface,"cached tread exact parity");
            const auto proxy=tire_shape(mount-up*0.4,up,direction,0.49);
            check(bool(proxy),"cache tire");
            const auto direct_side=tire_side_contact(mixed,*proxy,up,registered);
            const auto reused_side=tire_side_contact(mixed,*proxy,up,registered,&cache);
            check(bool(direct_side)==bool(reused_side),"cached side presence");
            if(direct_side)check(direct_side->dynamic_body==reused_side->dynamic_body&&direct_side->depth==reused_side->depth&&
                norm(direct_side->point-reused_side->point)==0&&norm(direct_side->normal-reused_side->normal)==0&&
                norm(direct_side->surface_velocity-reused_side->surface_velocity)==0,"cached side exact parity");
        }
    }
    cv::domain::Blueprint b;
    auto add=[&](const char* kind,cv::vehicle::Cell p){check(cv::domain::add_part(b,kind,p)==cv::domain::Fault::none,"part");};
    for(int x=-1;x<=1;++x)for(int z=-1;z<=1;++z)add("block",{x,0,z});
    add("cab",{0,1,0});add("motor",{0,1,1});
    for(int x:{-2,2})for(int z=-1;z<=1;++z)add("wheel_drive",{x,0,z});
    auto vehicle=Vehicle::create(b);check(bool(vehicle),"vehicle");
    check(vehicle->add_prop({80,PropKind::crate,{0,0.5,4},{0.5,0.5,0.5},15,{}}),"shared prop");
    for(int i=0;i<360;++i)check(bool(vehicle->step(dt)),"settle");
    for(int i=0;i<360;++i)check(bool(vehicle->step(dt,{0.5,0,false})),"drive");
    check(vehicle->world().body(80)->pose().center.z>4.1,"vehicle pushes prop");
    std::cout<<"map object checks passed\n";
}
