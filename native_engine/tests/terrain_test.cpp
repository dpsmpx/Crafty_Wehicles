#include "vehicle_physics.h"
#include <cstdlib>
#include <iostream>
using namespace cv::physics;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
bool near(double a,double b,double e=1e-8){return std::abs(a-b)<e;}
int main(){
    {
        Ground terrain;terrain.height=1.25;terrain.base=Surface::grass;terrain.boundary=2;terrain.beyond=Surface::mud;
        terrain.field=std::make_shared<const Heightfield>(*Heightfield::create(3,3,-1,-1,1.5,{0,2,1,-1,3,2,0,1,-2},
            {Surface::ice,Surface::sand,Surface::gravel,Surface::grass}));
        terrain.water={{-1,-1,2,2,3}};
        for(int z=-16;z<=16;++z)for(int x=-16;x<=16;++x){
            const Vec3 point{double(x)/4,0,double(z)/4};
            const auto sample=terrain.sample(point);
            check(terrain.height_at(point)==sample.height,"height-only parity");
            const auto wet=terrain.water_at(point),known=terrain.water_at_bed(point,sample.height);
            check(bool(wet)==bool(known)&&(!wet||(wet->level==known->level&&wet->depth==known->depth)),"water bed parity");
        }
        check(terrain.height_at({NAN,0,0})==terrain.sample({NAN,0,0}).height,"invalid height fallback");
        check(Ground{}.height_at({1,2,3})==0,"flat height");
    }
    {
        Ground wet;wet.field=std::make_shared<Heightfield>(*Heightfield::create(3,3,0,0,2,{0,0,2,0,-2,2,0,0,2}));
        wet.water={{0,0,4,4,1}};
        check(wet.valid(),"bounded water");
        auto deep=wet.water_at({2,20,2});
        check(deep&&near(deep->level,1)&&near(deep->depth,3),"depth query independent of point height");
        check(!wet.water_at({4,0,2})&&!wet.water_at({5,0,2}),"dry bank and outside map");
        auto bottom=terrain_contact_fraction(wet,{2,3,2},{2,-3,2});
        check(bottom&&near(*bottom,5.0/6),"water not a solid collider");
        auto invalid=wet;invalid.water.push_back({1,1,2,2,0});check(!invalid.valid(),"overlap rejected");
        invalid=wet;invalid.water[0].x_max=5;check(!invalid.valid(),"outside region rejected");
        invalid=wet;invalid.water[0].level=NAN;check(!invalid.valid(),"nonfinite level rejected");
        invalid=wet;invalid.field.reset();check(!invalid.valid(),"water requires heightfield");
        invalid=wet;invalid.water={{0,0,2,4,0.5},{2,0,4,4,1}};
        auto edge=invalid.water_at({2,0,2});check(invalid.valid()&&edge&&near(edge->level,1),"touching regions deterministic");
    }
    check(valid_surface(Surface::sand)&&!valid_surface(static_cast<Surface>(6)),"sand material validation");
    check(surface_profile(Surface::sand).grip<surface_profile(Surface::gravel).grip&&surface_profile(Surface::sand).drag>surface_profile(Surface::gravel).drag,"sand traction and drag");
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
    // A grazing segment can enter and leave a ridge between two samples.
    Ground ridge;ridge.field=std::make_shared<const Heightfield>(
        *Heightfield::create(3,2,0,0,0.25,{0,1,0,0,1,0},{Surface::gravel,Surface::ice}));
    auto first=terrain_contact_fraction(ridge,{0,0.99,0.1},{20,0.99,0.1});
    check(first&&near(*first,0.2475/20),"first narrow ridge intersection");
    auto reverse=terrain_contact_fraction(ridge,{20,0.99,0.1},{0,0.99,0.1});
    check(reverse&&near(*reverse,(20-0.2525)/20),"reverse ridge and outside edge");
    check(!terrain_contact_fraction(ridge,{0,1.01,0.1},{20,1.01,0.1}),"clear above ridge");
    auto tangent=terrain_contact_fraction(ridge,{0,1,0.1},{20,1,0.1});
    check(tangent&&near(*tangent,0.25/20),"exact grid-line grazing contact");
    auto embedded=terrain_contact_fraction(ridge,{0.25,0.5,0.1},{0,2,0.1});
    check(embedded&&*embedded==0,"embedded start");
    World empty;
    check(near(proximity(empty,ridge,{0,0.99,0.1},{1,0,0},20),1-0.2475/20),
        "sensor sees narrow ridge before next old sample");
    Ground diagonal;diagonal.field=std::make_shared<const Heightfield>(
        *Heightfield::create(2,2,0,0,1,{0,1,1,0}));
    auto crest=terrain_contact_fraction(diagonal,{0,0.9,0},{1,0.9,1});
    check(crest&&near(*crest,0.45),"interior triangle-diagonal crest");
    auto diagonal_touch=terrain_contact_fraction(diagonal,{0,1,0},{1,1,1});
    check(diagonal_touch&&near(*diagonal_touch,0.5),"interior diagonal grazing");
    auto extension=terrain_contact_fraction(diagonal,{-2,0.6,0},{-2,0.6,1});
    check(extension&&near(*extension,0.6),"clamped edge extension");
    auto corner=terrain_contact_fraction(diagonal,{-2,2,-2},{-1,-2,-1});
    check(corner&&near(*corner,0.5),"clamped corner");
    check(!terrain_contact_fraction(Ground{},{0,1,0},{0,1,0}),"zero length clear");
    check(!terrain_contact_fraction(Ground{},{NAN,1,0},{0,0,0}),"invalid point");
    Ground large;large.field=std::make_shared<const Heightfield>(
        *Heightfield::create(129,129,0,0,0.25,std::vector<double>(129*129,0)));
    auto all_lines=terrain_contact_fraction(large,{-1,1,-1},{33,-0.1,33});
    check(all_lines&&near(*all_lines,1.0/1.1),"maximum grid traversal with coincident cuts");
    // Inclined suspension reaches the same narrow peak as the point ray.
    const Vec3 lean{0.8,0.6,0};
    auto oblique=wheel_contact(ridge,{0.4,1.2,0.1},lean,0.2,1);
    check(oblique&&near(oblique->length,0.6/3.8,1e-8)&&oblique->surface==Surface::ice,
        "inclined suspension first intersection");
    // Finite tire flat support and camber; old ray remains a reference
    // API, not the production vehicle contact path.
    auto tire=tire_shape({0,1,0},{0,1,0},{0,0,1},0.49);
    auto flat=tire_ground_contact(Ground{},*tire,{0,1,0},0.7);
    check(flat&&near(flat->length,0.51)&&near(flat->point.x,0),"flat tread contact");
    const auto tilted_up=rotate(rotation_delta({0,0,1},0.3),{0,1,0});
    auto tilted=tire_shape({0,1,0},tilted_up,{0,0,1},0.49);
    auto camber=tire_ground_contact(Ground{},*tilted,tilted_up,0.7);
    check(camber&&near(camber->length,(1-0.49*std::cos(0.3)-tire_half_width*std::sin(0.3))/tilted_up.y,0.005)&&std::abs(camber->point.x)>0.03,"cambered tire support extent");
    // The inclined production finite-tire path must agree with flat
    // analytic support when a heightfield is a plane, including its edges.
    Ground flat_field;flat_field.base=Surface::grass;
    flat_field.field=std::make_shared<const Heightfield>(
        *Heightfield::create(2,2,-0.25,-0.25,0.25,{0,0,0,0}));
    auto field_camber=tire_ground_contact(flat_field,*tilted,tilted_up,0.7);
    check(field_camber&&near(field_camber->length,camber->length)&&field_camber->surface==Surface::grass,
        "inclined finite tire plane parity");
    auto finite_hit=finite_tire_contact(empty,flat_field,{0,1,0},tilted_up,{0,0,1},0.49,0.7,{});
    check(finite_hit&&near(finite_hit->hit.length,camber->length)&&finite_hit->dynamic_body==0,
        "production contact uses inclined terrain query");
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
