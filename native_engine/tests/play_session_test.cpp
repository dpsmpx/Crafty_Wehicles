#include "play_session.h"
#include <cstdlib>
#include <iostream>
using namespace cv::physics;
using namespace std::chrono_literals;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
    auto s=cv::play::Session::create();check(bool(s),"demo");
    auto f=s->advance(0ns,{});check(f&&f->ticks==0&&s->vehicle().wheels().size()==6,"initial scene");
    check(s->vehicle().world().body_count()==5,"map props");
    auto simple=f->batches.boxes.size();s->spring_style=cv::render::SpringStyle::coil;
    f=s->advance(0ns,{});check(f&&f->batches.boxes.size()==simple+47,"visual spring style");
    s->spring_style=cv::render::SpringStyle::simple;
    for(int i=0;i<180;++i)check(bool(s->advance(16666667ns,{})),"settle");
    double z=s->vehicle().body().pose().center.z;
    for(int i=0;i<90;++i)check(bool(s->advance(16666667ns,{0.6,0,false})),"drive");
    check(s->vehicle().body().pose().center.z>z+0.5,"motion");
    f=s->advance(1s,{});check(f&&f->ticks==8&&f->dropped>=112,"bounded catch-up");
    s->resume();f=s->advance(0ns,{});check(f&&f->ticks==0&&f->alpha==0,"resume phase");
    check(!s->advance(1ms,{NAN,0,false}),"invalid control");
    check(bool(s->camera.matrix(16.0/9)),"follow camera");
    std::cout<<"play session checks passed\n";
}
