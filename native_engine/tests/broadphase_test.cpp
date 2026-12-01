#include "workbench.h"
#include <iostream>
#include <cstdlib>
#include <chrono>
using namespace cv::physics;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
    std::vector<Aabb> boxes;
    for(int i=0;i<128;++i)boxes.push_back({{double(i),0,0},{double(i)+0.4,0.4,0.4}});
    BoxIndex index,reference;index.reset(boxes);
    std::size_t fast=0,slow=0;std::vector<std::size_t> a,b;
    for(int i=0;i<128;++i){
        const Aabb q{{double(i)-0.25,-0.1,-0.1},{double(i)+0.25,0.5,0.5}};
        index.query(q,boxes,a,fast);reference.query(q,boxes,b,slow);
        check(a==b,"exact candidate parity");
    }
    check(fast<slow/3,"hierarchy reduces sparse AABB checks");
    // Refit after a complete spatial permutation, without changing
    // stable shape IDs. Exact query results must still match brute force.
    std::reverse(boxes.begin(),boxes.end());check(index.refit(boxes),"refit");
    for(int i=0;i<128;++i){
        const Aabb q{{double(i)-0.25,-0.1,-0.1},{double(i)+0.25,0.5,0.5}};
        index.query(q,boxes,a,fast);reference.query(q,boxes,b,slow);
        check(a==b,"refit candidate parity");
    }
    boxes.pop_back();check(!index.refit(boxes),"refit topology size guard");
    auto fixture=[](){
        World w;
        std::vector<MassBox> cells;
        for(int z=0;z<8;++z)for(int x=0;x<16;++x){
            MassBox s;s.center={double(x),0,double(z)};s.half={0.45,0.45,0.45};s.mass=1;cells.push_back(s);
        }
        auto l=Body::compound(cells,{0,3,0}),r=Body::compound(cells,{0.8,3,0});
        check(l&&r&&w.add_body(1,std::move(*l))&&w.add_body(2,std::move(*r)),"compound fixture");
        for(unsigned i=100;i<120;++i)check(w.add_obstacle(i,{double(i),3,0},{0.5,0.5,0.5}),"static cache fixture");
        w.enable_ccd(false);return w;
    };
    auto accelerated=fixture(),baseline=fixture();baseline.enable_shape_index(false);baseline.enable_static_cache(false);
    std::size_t n=0,m=0;
    const auto start=std::chrono::steady_clock::now();
    for(int i=0;i<8;++i){
        auto x=accelerated.step(1.0/120,{}),y=baseline.step(1.0/120,{});
        check(x&&y&&x->contacts==y->contacts&&x->box_tests==y->box_tests,"solver contact parity");
        n+=x->shape_aabb_checks;m+=y->shape_aabb_checks;
        for(auto id:{1u,2u}){
            const auto* p=accelerated.body(id),*q=baseline.body(id);
            check(norm(p->pose().center-q->pose().center)<1e-10&&norm(p->velocity()-q->velocity())<1e-10&&
                  norm(p->angular_momentum()-q->angular_momentum())<1e-10,"simulation parity");
        }
        check(i==0?x->static_cache_misses==20:x->static_cache_hits==20,"static bounds reuse");
        check(i==0?x->index_rebuilds==2:x->index_refits==2,"persistent hierarchy");
        check(x->total_ms>=0&&x->integrate_ms>=0&&x->ccd_ms>=0&&x->contacts_ms>=0&&x->solve_ms>=0&&
              x->total_ms+1e-8>=x->integrate_ms+x->ccd_ms+x->contacts_ms+x->solve_ms,"stage timings");
    }
    check(n<m/2,"compound broad phase savings");
    check(accelerated.remove_obstacle(100)&&accelerated.add_obstacle(100,{99,3,0},{1,1,1}),"replace obstacle");
    auto rr=accelerated.step(1.0/120,{});check(rr&&rr->static_cache_misses==1,"cache invalidation");
    World rotor;
    std::vector<MassBox> blades;
    for(double x:{-1.5,1.5}){
        MassBox s;s.center={x,0,0};s.half={0.5,0.12,0.12};s.mass=5;blades.push_back(s);
    }
    Tensor inertia;auto rb=Body::compound(blades,{0,3,0},&inertia);
    check(rb&&rb->reset({{0,3,0},{}},{},{0,-inertia.yy*std::acos(-1.0)*60,0})&&rotor.add_body(1,std::move(*rb))&&
          rotor.add_obstacle(100,{1.25,3,1.25},{0.12,0.3,0.12}),"compound rotor");
    auto rot=rotor.step(1.0/120,{});
    check(rot&&rot->angular_ccd==1&&rot->angular_probes<=4096&&rotation_distance({},rotor.body(1)->pose().rotation)<1.4,"compound angular clip");
    auto map=cv::maps::stress_yard();check(cv::maps::valid(map),"stress map");
    auto bytes=cv::maps::encode(map);cv::maps::Definition decoded;
    check(bytes&&cv::maps::decode(*bytes,decoded)&&cv::maps::encode(decoded)==bytes,"stress map roundtrip");
    auto d=cv::engineering::preset("rover");check(bool(d),"rover");
    auto v=cv::maps::instantiate(map,*d);auto g=cv::maps::ground(map);
    check(v&&g&&v->world().body_count()==37,"stress bodies");
    for(int i=0;i<240;++i){
        auto tick=v->step(1.0/120,{},*g);check(bool(tick),"stress tick");
        for(const auto& [id,body]:v->world().bodies()){(void)id;check(finite(body.pose().center)&&finite(body.velocity()),"finite stress state");}
    }
    std::cout<<"AABB checks indexed="<<n<<" reference="<<m<<" query indexed="<<fast<<" reference="<<slow
             <<" fixture+stress ms="<<std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()<<'\n';
}
