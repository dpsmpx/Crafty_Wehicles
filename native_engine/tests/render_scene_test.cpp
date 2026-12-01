#include "render_mesh.h"
#include <cstdlib>
#include <iostream>
using namespace cv::physics;
namespace r=cv::render;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
bool near(double a,double b,double e=1e-6){return std::abs(a-b)<e;}
int main(){
    for(auto kind:{ShapeKind::box,ShapeKind::prism24}){
        auto m=r::primitive(kind);
        check(m.indices.size()==(kind==ShapeKind::box?36u:288u),"primitive triangles");
        for(std::size_t i=0;i<m.indices.size();i+=3){
            const auto& a=m.vertices[m.indices[i]];
            const auto& b=m.vertices[m.indices[i+1]];
            const auto& c=m.vertices[m.indices[i+2]];
            check(near(norm(a.normal),1)&&dot(a.normal,(a.position+b.position+c.position)/3)>0,"outward winding");
        }
    }
    Ground g;auto f=Heightfield::create(2,2,10,-3,2,{0,1,2,4},{Surface::mud});
    check(bool(f),"heightfield");g.field=std::make_shared<Heightfield>(*f);g.height=1;
    auto mesh=r::terrain_mesh(g);check(mesh&&mesh->indices.size()==6,"terrain triangles");
    for(std::size_t i=0;i<mesh->vertices.size();i+=3){
        const auto& a=mesh->vertices[i];const auto& b=mesh->vertices[i+1];const auto& c=mesh->vertices[i+2];
        auto p=(a.position+b.position+c.position)/3;auto sample=g.sample(p);
        check(near(p.y,sample.height)&&dot(a.normal,sample.normal)>0.999,"terrain parity");
    }
    auto b=Body::box({0,3,0},{1,1,1},10);
    check(b&&b->reset({{0,3,0},{}},{12,0,0})&&b->step(1.0/120,{},std::nullopt),"interpolation setup");
    check(near(r::interpolated(*b,0.5).center.x,0.05),"interpolated position");
    cv::domain::Blueprint d;
    auto add=[&](const char* kind,cv::vehicle::Cell p){auto id=d.next_id;check(cv::domain::add_part(d,kind,p)==cv::domain::Fault::none,"part");return id;};
    auto cab=add("cab",{0,1,0});auto connector=add("block",{0,1,1});auto motor=add("motor",{0,1,2});
    add("wheel_drive",{-1,1,0});add("wheel_drive",{1,1,0});add("wheel_free",{-1,1,2});add("wheel_free",{1,1,2});
    auto v=Vehicle::create(d);check(bool(v),"vehicle");
    check(v->add_prop({80,PropKind::barrel,{4,1,4},{0.5,0.7,0.5},20,{}})&&v->add_obstacle(90,{8,1,8},{1,1,1}),"props");
    check(bool(v->add_rope(v->root_id(),80,v->body().pose().center,{4,1,4},8)),"rope");
    auto scene=r::capture(*v);auto batches=r::batches(scene);
    check(scene.instances.size()==9&&batches.boxes.size()==4&&batches.cylinders.size()==5&&scene.ropes.size()==1,"batches");
    auto before=scene;
    check(v->hit_part(connector,10000),"fracture");
    scene=r::capture(*v);
    auto owner=[&](PartId id){for(const auto& i:scene.instances)if(i.key.kind==r::Kind::part&&i.key.id==id)return i.owner;return BodyId{};};
    check(owner(cab)==v->root_id()&&owner(motor)!=v->root_id()&&owner(motor)!=0&&scene.ropes.empty(),"fragment snapshot");
    check(before.ropes.size()==1&&before.instances.size()==9,"owned snapshot");
    auto packed=r::pack(scene.instances.front());
    check(near(packed.model[15],1),"instance matrix");
    std::cout<<"render scene checks passed\n";
}
