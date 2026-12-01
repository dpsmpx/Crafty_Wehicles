#include "blueprint_json.h"
#include <cstdlib>
#include <iostream>
using namespace cv::domain;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
int main(){
    Blueprint b;
    const auto valid=R"({"schema":8,"parts":[{"id":7,"kind":"cab","yaw":0,"cell":[0,0,0],"paint":2,"transmission":{"mode":"manual","profile":"crawl"},"logic":{"a":2,"threshold":0.25}},{"id":8,"kind":"wheel_drive","yaw":2,"cell":[1,0,0],"wheel_config":{"drive":75,"steering":-100}},{"id":9,"kind":"turret","yaw":0,"cell":[0,1,0],"weapon_config":{"group":4,"powered":true}},{"id":10,"kind":"servo_heavy","yaw":0,"cell":[0,0,1],"actuator_config":{"bipolar":true,"range":50}}],"next_id":20})";
    check(decode_json(valid,b),"schema 8 all config families");
    check(b.next_id==20&&b.parts.size()==4,"sequence");
    check(std::get<double>(b.parts[1].settings.at("wheel_config").at("spring"))==100,"wheel default");
    auto bytes=encode_json(b);Blueprint round;
    check(bytes&&decode_json(*bytes,round)&&round==b,"round trip");
    const auto old=b;
    for(auto bad:{
      R"({"schema":9,"parts":[]})",
      R"({"schema":1,"parts":[{"id":1,"kind":"cab","yaw":4,"cell":[0,0,0]}]})",
      R"({"schema":8,"schema":8,"parts":[]})",
      R"({"schema":8,"parts":[],"next_id":0})",
      R"({"schema":8,"parts":[{"id":1,"kind":"cab","yaw":0,"cell":[0,0,0],"wheel_config":{}}]})",
      R"({"schema":8,"parts":[{"id":1,"kind":"wheel_drive","yaw":0,"cell":[0,0,0],"wheel_config":{"drive":101}}]})",
      R"({"schema":8,"parts":[{"id":1,"kind":"piston","yaw":0,"cell":[0,0,0],"actuator_config":{"bipolar":true}}]})",
      R"({"schema":8,"parts":[{"id":1,"kind":"cab","yaw":0,"cell":[0,0,0],"logic":{"threshold":1e999}}]})",
      R"({"schema":8,"parts":[{"id":1,"kind":"cab","yaw":0,"cell":[0,0,0],"paint":true}]})",
      R"({"schema":8,"parts":[{"id":1,"kind":"cab","yaw":0,"cell":[0,0,0],"transmission":{"mode":"invalid"}}]})",
      R"({"schema":8,"parts":[],})",
      R"({"schema":08,"parts":[]})",
      R"({"schema":8,"parts":[]} garbage)",
      R"({"schema":8,"parts":[],"extra":"\ud800"})"
    })check(!decode_json(bad,b)&&b==old,"invalid atomic import");
    check(!decode_json(std::string(cv::json::max_bytes+1,' '),b)&&b==old,"byte limit");
    check(!decode_json(std::string(20,'[')+std::string(20,']'),b),"depth limit");
    for(int version=1;version<=8;++version){
        auto text=std::string("{\"schema\":")+std::to_string(version)+R"(,"parts":[{"id":5,"kind":"c\u0061b","yaw":2,"cell":[0,0,0],"paint":0}]})";
        check(decode_json(text,b)&&b.next_id==6&&b.parts[0].kind=="cab"&&b.parts[0].settings.empty(),"schema migration");
    }
    check(decode_json(R"({"schema":8,"parts":[{"id":1,"kind":"cab","yaw":0,"cell":[0,0,0],"transmission":{"mode":"direct","profile":"sport"}}]})",b)&&b.parts[0].settings.empty(),"canonical default");
    auto invalid=b;invalid.parts[0].settings["paint"]["value"]=9.0;
    check(!encode_json(invalid),"invalid export");
    std::cout<<"blueprint JSON checks passed\n";
}
