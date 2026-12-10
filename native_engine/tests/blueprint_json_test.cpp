#include "blueprint_json.h"
#include <cstdlib>
#include <iostream>
#include <array>
#include <bit>
#include <cstdint>
using namespace cv::domain;
void check(bool pass,const char* msg){if(!pass){std::cerr<<msg<<'\n';std::exit(1);}}
struct CommaDecimal : std::numpunct<char> {
    char do_decimal_point()const override{return ',';}
};
int main(){
    const auto previous=std::locale();
    std::locale::global(std::locale(previous,new CommaDecimal));
    cv::json::Value number;
    check(cv::json::Parser("1.2345678901234567").parse(number)&&*number.as<double>()==1.2345678901234567,"locale independent parse");
    std::string encoded;write_number(encoded,1.2345678901234567);
    check(encoded.find(',')==std::string::npos&&cv::json::Parser(encoded).parse(number)&&*number.as<double>()==1.2345678901234567,"locale independent roundtrip");
    for(auto invalid:{"1,5","1e999","1e-999","01","+1","1.","1e","NaN","Infinity"})
        check(!cv::json::Parser(invalid).parse(number),"invalid numeric token");
    check(cv::json::Parser("-0.0").parse(number)&&std::signbit(*number.as<double>()),"negative zero");
    check(cv::json::Parser("4.9406564584124654e-324").parse(number)&&*number.as<double>()==std::numeric_limits<double>::denorm_min(),"subnormal");
    // Byte-for-byte oracle for the original number writer, including
    // the non-C global locale and signed zero. No floating formatter swap.
    const auto same_number=[](double n){
        std::ostringstream oracle;oracle.imbue(std::locale::classic());
        oracle<<std::setprecision(std::numeric_limits<double>::max_digits10)<<n;
        std::string actual="prefix:";write_number(actual,n);
        check(actual=="prefix:"+oracle.str(),"canonical numeric bytes");
    };
    for(double n:{0.0,-0.0,1.0,-1.0,15.0,65535.0,100000000.0,9007199254740991.0,
        9007199254740992.0,-9007199254740992.0,9007199254740994.0,1e16,1e17,1e-5,
        1e-4,-1.2345678901234567,std::numeric_limits<double>::denorm_min(),
        std::numeric_limits<double>::min(),std::numeric_limits<double>::max()})same_number(n);
    for(int i=-65536;i<=65536;i+=31)same_number(double(i));
    std::uint64_t state=0x9e3779b97f4a7c15ull;
    for(unsigned i=0;i<4096;++i){
        state^=state<<13;state^=state>>7;state^=state<<17;
        const double n=std::bit_cast<double>(state);
        if(std::isfinite(n))same_number(n);
    }
    std::locale::global(previous);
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
