#pragma once
#include "tcp_transport.h"
namespace cv::net {
inline constexpr std::uint64_t handshake_version=21;
inline constexpr std::uint16_t discovery_port=27852;
inline constexpr std::uint16_t editor_discovery_fallback_port=27854;
// Additional destinations are limited to private/link-local IPv4 networks.
// No public unicast probing, DNS, interface-wide host sweeps or IPv6 guesses.
inline bool private_discovery_address(std::string_view ip){
    if(ip.empty()||ip.size()>15||ip.find('\0')!=std::string_view::npos)return false;
    in_addr addr{};
    if(inet_pton(AF_INET,std::string(ip).c_str(),&addr)!=1)return false;
    const auto value=ntohl(addr.s_addr);
    return (value&0xff000000u)==0x0a000000u||(value&0xfff00000u)==0xac100000u||
           (value&0xffff0000u)==0xc0a80000u||(value&0xffff0000u)==0xa9fe0000u;
}
inline std::vector<std::string> discovery_destinations(std::string_view extra){
    std::vector<std::string> out{"255.255.255.255","127.0.0.1"};
    if(extra.size()>128)return out;
    while(!extra.empty()&&out.size()<10){
        const auto split=extra.find('\n');
        const auto ip=extra.substr(0,split);
        if(private_discovery_address(ip)&&std::find(out.begin(),out.end(),ip)==out.end())out.emplace_back(ip);
        if(split==std::string_view::npos)break;
        extra.remove_prefix(split+1);
    }
    return out;
}
inline constexpr std::uint32_t discovery_magic=0x444c5643;
// Fixed-size request and reply (32 bytes each). No user data, strings,
// map contents or arbitrary reply address in the discovery protocol.
struct DiscoveryInfo {
    std::uint64_t nonce{},epoch{};
    std::uint16_t tcp_port{};
    unsigned players{},capacity{};
    bool cooperative{};Competition competition=Competition::none;bool code_required{};bool shared{};
};
inline Bytes discovery_query(std::uint64_t nonce){
    Writer w;w.u32(discovery_magic);w.u32(static_cast<std::uint32_t>(handshake_version));
    w.u64(nonce);w.u64(0);w.u32(0);w.u32(0);return w.finish();
}
inline std::optional<DiscoveryInfo> decode_discovery(std::span<const std::uint8_t> data,bool reply){
    if(data.size()!=32)return std::nullopt;
    Reader r(data);
    if(r.u32()!=discovery_magic||r.u32()!=handshake_version)return std::nullopt;
    DiscoveryInfo info;info.nonce=r.u64();info.epoch=r.u64();
    const auto port=r.u32();info.players=r.u8();info.capacity=r.u8();const auto mode=r.u8(),competition=r.u8();
    if(!r.done()||!info.nonce||competition>6||port>65535||mode>7||((mode&1)&&competition)||((mode&4)&&((mode&1)||competition)))return std::nullopt;
    info.tcp_port=static_cast<std::uint16_t>(port);info.cooperative=(mode&1)!=0;info.code_required=(mode&2)!=0;info.shared=(mode&4)!=0;info.competition=static_cast<Competition>(competition);
    if(reply){
        if(!info.epoch||!info.tcp_port||info.capacity<1||info.capacity>8||info.players>info.capacity||(info.shared&&(info.capacity!=5||info.players<1))||(info.competition!=Competition::none&&(info.capacity!=match_capacity(info.competition)||info.cooperative)))return std::nullopt;
    }else if(info.epoch||port||info.players||info.capacity||mode||competition)return std::nullopt;
    return info;
}
inline std::optional<Bytes> discovery_reply(const DiscoveryInfo& info){
    if(static_cast<unsigned>(info.competition)>6||!info.nonce||!info.epoch||!info.tcp_port||info.capacity<1||info.capacity>8||info.players>info.capacity||(info.shared&&(info.capacity!=5||info.players<1||info.cooperative||info.competition!=Competition::none))||(info.competition!=Competition::none&&(info.capacity!=match_capacity(info.competition)||info.cooperative)))return std::nullopt;
    Writer w;w.u32(discovery_magic);w.u32(static_cast<std::uint32_t>(handshake_version));w.u64(info.nonce);w.u64(info.epoch);
    w.u32(info.tcp_port);w.u8(static_cast<std::uint8_t>(info.players));w.u8(static_cast<std::uint8_t>(info.capacity));
    w.u8(static_cast<std::uint8_t>((info.cooperative?1:0)|(info.code_required?2:0)|(info.shared?4:0)));w.u8(static_cast<std::uint8_t>(info.competition));return w.finish();
}
struct Datagram {Bytes data;sockaddr_in source{};};
class DiscoverySocket {
    NativeSocket fd_=invalid_socket;
    explicit DiscoverySocket(NativeSocket fd):fd_(fd){}
public:
    DiscoverySocket(const DiscoverySocket&)=delete;
    DiscoverySocket& operator=(const DiscoverySocket&)=delete;
    DiscoverySocket(DiscoverySocket&& other)noexcept:fd_(std::exchange(other.fd_,invalid_socket)){}
    DiscoverySocket& operator=(DiscoverySocket&& other)noexcept{
        if(this!=&other){if(fd_!=invalid_socket)close_socket(fd_);fd_=std::exchange(other.fd_,invalid_socket);}return *this;
    }
    ~DiscoverySocket(){if(fd_!=invalid_socket)close_socket(fd_);}
    static std::optional<sockaddr_in> address(std::string_view ip,std::uint16_t port){
        if(ip.empty()||ip.size()>15||ip.find('\0')!=std::string_view::npos)return std::nullopt;
        sockaddr_in a{};a.sin_family=AF_INET;a.sin_port=htons(port);
        if(inet_pton(AF_INET,std::string(ip).c_str(),&a.sin_addr)!=1)return std::nullopt;
        return a;
    }
    static std::optional<DiscoverySocket> bind(std::string_view ip,std::uint16_t port,bool broadcast=false){
        auto a=address(ip,port);if(!a)return std::nullopt;
        DiscoverySocket s(::socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP));
        if(s.fd_==invalid_socket||!nonblocking(s.fd_))return std::nullopt;
        int one=1;
#ifdef _WIN32
        if(setsockopt(s.fd_,SOL_SOCKET,SO_EXCLUSIVEADDRUSE,reinterpret_cast<const char*>(&one),static_cast<AddressLength>(sizeof(one)))!=0)return std::nullopt;
#endif
        if(broadcast&&setsockopt(s.fd_,SOL_SOCKET,SO_BROADCAST,reinterpret_cast<const char*>(&one),static_cast<AddressLength>(sizeof(one)))!=0)return std::nullopt;
        if(::bind(s.fd_,reinterpret_cast<const sockaddr*>(&*a),static_cast<AddressLength>(sizeof(*a)))!=0)return std::nullopt;
        return s;
    }
    std::optional<std::uint16_t> port()const{
        sockaddr_in a{};AddressLength size=static_cast<AddressLength>(sizeof(a));
        if(getsockname(fd_,reinterpret_cast<sockaddr*>(&a),&size)!=0)return std::nullopt;
        return ntohs(a.sin_port);
    }
    bool send(std::span<const std::uint8_t> data,const sockaddr_in& destination){
        if(data.size()!=32||!destination.sin_port)return false;
        const auto count=::sendto(fd_,reinterpret_cast<const char*>(data.data()),32,0,reinterpret_cast<const sockaddr*>(&destination),static_cast<AddressLength>(sizeof(destination)));
        return count==32;
    }
    std::optional<Datagram> receive(){
        // One extra byte prevents accepting a truncated oversized packet.
        std::array<std::uint8_t,33> bytes{};
        Datagram out;AddressLength size=static_cast<AddressLength>(sizeof(out.source));
        const auto count=::recvfrom(fd_,reinterpret_cast<char*>(bytes.data()),static_cast<int>(bytes.size()),0,reinterpret_cast<sockaddr*>(&out.source),&size);
        if(count<0)return std::nullopt;
        if(count==32&&out.source.sin_family==AF_INET&&out.source.sin_port)out.data.assign(bytes.begin(),bytes.begin()+32);
        return out;
    }
};
class DiscoveryResponder {
    DiscoverySocket socket_;
    std::uint64_t window_{};
    unsigned replies_{};
    explicit DiscoveryResponder(DiscoverySocket socket):socket_(std::move(socket)){}
public:
    static std::optional<DiscoveryResponder> create(std::string_view bind,std::uint16_t port=discovery_port){
        auto socket=DiscoverySocket::bind(bind,port);
        if(!socket)return std::nullopt;
        return DiscoveryResponder(std::move(*socket));
    }
    std::optional<std::uint16_t> port()const{return socket_.port();}
    void pump(std::uint64_t tick,DiscoveryInfo info){
        if(tick-window_>=120){window_=tick;replies_=0;}
        for(unsigned i=0;i<4;++i){
            auto packet=socket_.receive();if(!packet)break;
            if(replies_>=16)continue;
            auto query=decode_discovery(packet->data,false);if(!query)continue;
            info.nonce=query->nonce;
            auto reply=discovery_reply(info);
            if(reply){++replies_;socket_.send(*reply,packet->source);}
        }
    }
};
struct DiscoveredRoom {std::string ip;DiscoveryInfo info;};
class DiscoveryProbe {
    DiscoverySocket socket_;
    std::uint64_t nonce_;
    std::vector<DiscoveredRoom> rooms_;
    DiscoveryProbe(DiscoverySocket socket,std::uint64_t nonce):socket_(std::move(socket)),nonce_(nonce){}
public:
    static std::optional<DiscoveryProbe> create(std::uint64_t nonce){
        if(!nonce)return std::nullopt;
        auto socket=DiscoverySocket::bind("0.0.0.0",0,true);if(!socket)return std::nullopt;
        return DiscoveryProbe(std::move(*socket),nonce);
    }
    bool query(std::string_view ip,std::uint16_t port=discovery_port){
        auto destination=DiscoverySocket::address(ip,port);
        return destination&&socket_.send(discovery_query(nonce_),*destination);
    }
    void poll(){
        for(unsigned i=0;i<32;++i){
            auto packet=socket_.receive();if(!packet)break;
            auto info=decode_discovery(packet->data,true);if(!info||info->nonce!=nonce_)continue;
            std::array<char,16> address{};
            if(!inet_ntop(AF_INET,&packet->source.sin_addr,address.data(),static_cast<AddressLength>(address.size())))continue;
            const std::string ip=address.data();
            auto found=std::find_if(rooms_.begin(),rooms_.end(),[&](const auto& room){return room.ip==ip&&room.info.tcp_port==info->tcp_port&&room.info.shared==info->shared;});
            if(found!=rooms_.end())found->info=*info;
            else if(rooms_.size()<32)rooms_.push_back({ip,*info});
        }
    }
    const std::vector<DiscoveredRoom>& rooms()const{return rooms_;}
};
}
