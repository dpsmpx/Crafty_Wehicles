#include "vehicle_physics.h"
#include <cstdlib>
#include <iostream>
using namespace cv::physics;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
bool near(double a,double b,double e=1e-8){return std::abs(a-b)<e;}
int main(){
    auto field=Heightfield::create(2,2,0,0,1,{0,0,0,1},{Surface::gravel});
    check(bool(field),"grid creation");
    auto a=field->sample(0.25,0.25,Surface::asphalt),b=field->sample(0.75,0.75,Surface::asphalt);
    check(near(a.height,0)&&near(b.height,0.5)&&b.normal.x<0&&b.normal.z<0&&near(norm(b.normal),1),"triangle samples");
    check(near(field->sample(0.5,0.5,Surface::asphalt).height,0),"continuous diagonal");
    check(b.surface==Surface::gravel&&near(field->sample(2,2,Surface::asphalt).height,1),"edge extension");
    check(!Heightfield::create(1,2,0,0,1,{0,0}),"invalid dimensions");
    check(!Heightfield::create(2,2,0,0,0,{0,0,0,0}),"invalid spacing");
    check(!Heightfield::create(2,2,0,0,1,{0,0,NAN,0}),"invalid height");
    check(!Heightfield::create(2,2,0,0,1,{0,0,0,0},{Surface::ice,Surface::mud}),"material count");
    Ground g;g.field=std::make_shared<const Heightfield>(*field);
    auto hit=wheel_contact(g,{0.75,1.2,0.75},{0,1,0},0.49,0.5);
    check(hit&&near(hit->length,0.21,1e-5)&&near(hit->point.y,0.5)&&hit->surface==Surface::gravel,"wheel ray");
    check(!wheel_contact(g,{0.75,5,0.75},{0,1,0},0.49,0.5),"airborne");
    check(!wheel_contact(g,{0,1,0},{0,-1,0},0.49,0.5),"inverted suspension");
    // Finite tire flat support and camber; old ray remains a reference
    // API, not the production vehicle contact path.
    auto tire=tire_shape({0,1,0},{0,1,0},{0,0,1},0.49);
    auto flat=tire_ground_contact(Ground{},*tire,{0,1,0},0.7);
    check(flat&&near(flat->length,0.51)&&near(flat->point.x,0),"flat tread contact");
    const auto tilted_up=rotate(rotation_delta({0,0,1},0.3),{0,1,0});
    auto tilted=tire_shape({0,1,0},tilted_up,{0,0,1},0.49);
    auto camber=tire_ground_contact(Ground{},*tilted,tilted_up,0.7);
    check(camber&&near(camber->length,(1-0.49*std::cos(0.3)-tire_half_width*std::sin(0.3))/tilted_up.y,0.005)&&std::abs(camber->point.x)>0.03,"cambered tire support extent");
    auto on_slope=tire_shape({0.75,1.2,0.75},{0,1,0},{0,0,1},0.49);
    auto slope=tire_ground_contact(g,*on_slope,{0,1,0},0.5);
    check(slope&&slope->length<hit->length&&slope->surface==Surface::gravel,"finite tread supports slope before centre ray");
    check(!tire_ground_contact(Ground{},*tire,{0,-1,0},0.7),"no inverted suspension support");
    // Gentle ramp with flat approach and plateau. Materials vary by cell.
    std::vector<double> heights;
    for(int z=-8;z<=32;++z)for(int x=0;x<5;++x){(void)x;heights.push_back(std::clamp((double(z)-3)*0.12,0.0,1.2));}
    auto ramp=Heightfield::create(5,41,-4,-8,1,std::move(heights));
    check(bool(ramp),"ramp");
    Ground course;course.field=std::make_shared<const Heightfield>(*ramp);course.boundary=3;course.beyond=Surface::gravel;
    cv::domain::Blueprint design;
    auto add=[&](const char* kind,cv::vehicle::Cell p){check(cv::domain::add_part(design,kind,p)==cv::domain::Fault::none,"part");};
    for(int x=-1;x<=1;++x)for(int z=-1;z<=1;++z)add("block",{x,0,z});
    add("cab",{0,1,0});add("motor",{0,1,1});
    for(int x:{-2,2})for(int z=-1;z<=1;++z)add(z==1?"wheel_steer":"wheel_offroad_drive",{x,0,z});
    auto v=Vehicle::create(design);check(bool(v),"vehicle");
    constexpr double dt=1.0/120;
    for(int i=0;i<360;++i)check(bool(v->step(dt,{},course)),"settle");
    const double start=v->body().pose().center.y;
    bool sloped=false,gravel=false;
    for(int i=0;i<720;++i){
        auto r=v->step(dt,{0.45,0,false},course);
        check(bool(r)&&finite(v->body().pose().center),"ramp step");
        for(const auto& w:v->wheels())if(w.contact){sloped|=w.normal.z<-0.05;gravel|=w.surface==Surface::gravel;}
        if(v->body().pose().center.z>15)break;
    }
    check(sloped&&gravel&&v->body().pose().center.z>5&&v->body().pose().center.y>start+0.15,"climb ramp with terrain normals");
    check(v->body().pose().center.y<start+3,"bounded height");
    // Same physical vehicle with the opt-in rotational model. Verify the
    // mixed-surface contact transition, not a predetermined lap time.
    for(auto& p:design.parts)if(p.kind=="cab")p.settings["transmission"]={{"tire_model",std::string("rotational")}};
    auto rotational=Vehicle::create(design);check(bool(rotational),"rotational terrain vehicle");
    Ground mixed;mixed.boundary=1.5;mixed.beyond=Surface::gravel;
    bool road_seen=false,gravel_seen=false,ice_seen=false;
    for(int i=0;i<720;++i){
        if(i==480){mixed.base=Surface::ice;mixed.beyond=Surface::ice;}
        auto r=rotational->step(dt,{i<240?0.0:0.8,0,false},mixed);
        check(bool(r)&&finite(rotational->body().pose().center),"mixed terrain rotational step");
        for(const auto& w:rotational->wheels())if(w.contact){
            road_seen|=w.surface==Surface::asphalt;gravel_seen|=w.surface==Surface::gravel;ice_seen|=w.surface==Surface::ice;
            check(std::isfinite(w.angular_speed)&&std::abs(w.angular_speed)<=300&&std::abs(w.slip_ratio)<=2,"bounded mixed surface rotation");
            const auto profile=surface_profile(w.surface);
            check(std::hypot(w.longitudinal,w.lateral)<=profile.grip*0.6*w.grip*(w.offroad?profile.offroad:1)*w.load+1e-8,"mixed surface friction limit");
        }
    }
    check(road_seen&&gravel_seen&&ice_seen&&rotational->body().pose().center.z>0.5,"rotational vehicle traverses material changes");
    std::cout<<"terrain checks passed\n";
}
