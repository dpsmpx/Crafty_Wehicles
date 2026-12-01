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
