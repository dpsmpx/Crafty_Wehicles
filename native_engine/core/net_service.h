#pragma once
#include "net_roster.h"
#include "arena.h"
namespace cv::net {
struct ServiceAccount {
    unsigned credits{},repairs{};
    bool repair(Arena& arena,PlayerId peer,unsigned team){
        if(!credits||team<1||team>2)return false;
        const double restored=arena.service(peer,service_station(team),std::min(25.0,double(credits)));
        if(restored<=0)return false;
        credits-=std::min(credits,static_cast<unsigned>(std::ceil(restored)));++repairs;return true;
    }
};
} // namespace cv::net
