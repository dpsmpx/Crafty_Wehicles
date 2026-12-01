#include "diagnostic_journal.h"
#include <cstdlib>
#include <iostream>
using namespace cv::diagnostics;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
    Journal j(12);
    j.append("first");j.append("second");
    auto s=j.snapshot();check(j.bytes()==7&&s.find("first")==std::string::npos&&s.find("second")!=std::string::npos,"bounded eviction");
    j.append("oversized message");
    check(j.snapshot().find("omitted=2")!=std::string::npos&&j.bytes()==7,"oversized record");
    j.append("last");
    check(j.bytes()==12&&j.snapshot().find("second\nlast\n")!=std::string::npos,"chronological export");
    for(int cap:{0,30,60,90,120,144})check(valid_fps_cap(cap),"valid cap");
    check(!valid_fps_cap(-1)&&!valid_fps_cap(999),"invalid cap");
    std::cout<<"journal and settings checks passed\n";
}
