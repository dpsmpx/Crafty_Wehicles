#pragma once
#include "stream_frames.h"
#include <string>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>
#include <cerrno>
#endif
namespace cv::net {
#ifdef _WIN32
using NativeSocket=SOCKET;
using AddressLength=int;
inline constexpr NativeSocket invalid_socket=INVALID_SOCKET;
inline void close_socket(NativeSocket s){closesocket(s);}
inline bool would_block(){const int e=WSAGetLastError();return e==WSAEWOULDBLOCK||e==WSAEINPROGRESS;}
inline bool nonblocking(NativeSocket s){u_long value=1;return ioctlsocket(s,FIONBIO,&value)==0;}
#else
using NativeSocket=int;
using AddressLength=socklen_t;
inline constexpr NativeSocket invalid_socket=-1;
inline void close_socket(NativeSocket s){::close(s);}
inline bool would_block(){return errno==EAGAIN||errno==EWOULDBLOCK||errno==EINPROGRESS||errno==EINTR;}
inline bool nonblocking(NativeSocket s){const int old=fcntl(s,F_GETFL,0);return old>=0&&fcntl(s,F_SETFL,old|O_NONBLOCK)==0;}
#endif
class SocketRuntime {
    bool ready_{};
public:
    SocketRuntime(){
#ifdef _WIN32
        WSADATA data{};ready_=WSAStartup(MAKEWORD(2,2),&data)==0;
#else
        ready_=true;
#endif
    }
    ~SocketRuntime(){
#ifdef _WIN32
        if(ready_)WSACleanup();
#endif
    }
    SocketRuntime(const SocketRuntime&)=delete;
    SocketRuntime& operator=(const SocketRuntime&)=delete;
    bool ready()const{return ready_;}
};
enum class IoStatus {progress,again,closed,error};
struct Io {IoStatus status;std::size_t count{};};
class TcpSocket {
    NativeSocket fd_=invalid_socket;
    explicit TcpSocket(NativeSocket fd):fd_(fd){}
    static std::optional<sockaddr_in> address(std::string_view ip,std::uint16_t port){
        if(ip.empty()||ip.size()>15||ip.find('\0')!=std::string_view::npos)return std::nullopt;
        sockaddr_in a{};a.sin_family=AF_INET;a.sin_port=htons(port);
        if(inet_pton(AF_INET,std::string(ip).c_str(),&a.sin_addr)!=1)return std::nullopt;
        return a;
    }
    bool tune(){
        int one=1;
        if(!nonblocking(fd_))return false;
        if(setsockopt(fd_,IPPROTO_TCP,TCP_NODELAY,reinterpret_cast<const char*>(&one),static_cast<AddressLength>(sizeof(one)))!=0)return false;
#ifdef SO_NOSIGPIPE
        if(setsockopt(fd_,SOL_SOCKET,SO_NOSIGPIPE,reinterpret_cast<const char*>(&one),static_cast<AddressLength>(sizeof(one)))!=0)return false;
#endif
        return true;
    }
public:
    TcpSocket()=default;
    TcpSocket(const TcpSocket&)=delete;
    TcpSocket& operator=(const TcpSocket&)=delete;
    TcpSocket(TcpSocket&& o)noexcept:fd_(std::exchange(o.fd_,invalid_socket)){}
    TcpSocket& operator=(TcpSocket&& o)noexcept{
        if(this!=&o){close();fd_=std::exchange(o.fd_,invalid_socket);}return *this;
    }
    ~TcpSocket(){close();}
    void close(){if(fd_!=invalid_socket){close_socket(fd_);fd_=invalid_socket;}}
    bool open()const{return fd_!=invalid_socket;}
    static std::optional<TcpSocket> listen(std::string_view ip,std::uint16_t port){
        auto a=address(ip,port);if(!a)return std::nullopt;
        TcpSocket s(::socket(AF_INET,SOCK_STREAM,IPPROTO_TCP));
        if(!s.open()||!nonblocking(s.fd_))return std::nullopt;
        if(::bind(s.fd_,reinterpret_cast<const sockaddr*>(&*a),static_cast<AddressLength>(sizeof(*a)))!=0||::listen(s.fd_,8)!=0)return std::nullopt;
        return s;
    }
    std::optional<std::uint16_t> port()const{
        sockaddr_in a{};AddressLength n=static_cast<AddressLength>(sizeof(a));
        if(!open()||getsockname(fd_,reinterpret_cast<sockaddr*>(&a),&n)!=0)return std::nullopt;
        return ntohs(a.sin_port);
    }
    std::optional<TcpSocket> accept(){
        if(!open())return std::nullopt;
        TcpSocket s(::accept(fd_,nullptr,nullptr));
        if(!s.open()||!s.tune())return std::nullopt;
        return s;
    }
    // Initiate a nonblocking connection; caller polls without waiting.
    static std::optional<TcpSocket> begin_connect(std::string_view ip,std::uint16_t port,bool& pending){
        pending=false;auto a=address(ip,port);if(!a||!port)return std::nullopt;
        TcpSocket s(::socket(AF_INET,SOCK_STREAM,IPPROTO_TCP));
        if(!s.open()||!s.tune())return std::nullopt;
        if(::connect(s.fd_,reinterpret_cast<const sockaddr*>(&*a),static_cast<AddressLength>(sizeof(*a)))!=0){
            if(!would_block())return std::nullopt;
            pending=true;
        }
        return s;
    }
    IoStatus connect_status()const{
        if(!open())return IoStatus::closed;
#ifdef _WIN32
        fd_set writable,errors;FD_ZERO(&writable);FD_ZERO(&errors);FD_SET(fd_,&writable);FD_SET(fd_,&errors);
        timeval timeout{};const auto ready=select(0,nullptr,&writable,&errors,&timeout);
#else
        pollfd p{fd_,POLLOUT,0};const auto ready=poll(&p,1,0);
#endif
        if(ready==0)return IoStatus::again;
        if(ready<0)return would_block()?IoStatus::again:IoStatus::error;
        int error=0;AddressLength size=static_cast<AddressLength>(sizeof(error));
        return getsockopt(fd_,SOL_SOCKET,SO_ERROR,reinterpret_cast<char*>(&error),&size)==0&&error==0?IoStatus::progress:IoStatus::error;
    }
    static std::optional<TcpSocket> connect(std::string_view ip,std::uint16_t port,unsigned timeout_ms=1000){
        auto a=address(ip,port);
        if(!a||port==0||timeout_ms==0||timeout_ms>5000)return std::nullopt;
        TcpSocket s(::socket(AF_INET,SOCK_STREAM,IPPROTO_TCP));
        if(!s.open()||!s.tune())return std::nullopt;
        if(::connect(s.fd_,reinterpret_cast<const sockaddr*>(&*a),static_cast<AddressLength>(sizeof(*a)))!=0){
            if(!would_block())return std::nullopt;
#ifdef _WIN32
            fd_set writable,errors;FD_ZERO(&writable);FD_ZERO(&errors);FD_SET(s.fd_,&writable);FD_SET(s.fd_,&errors);
            timeval timeout{static_cast<long>(timeout_ms/1000),static_cast<long>((timeout_ms%1000)*1000)};
            if(select(0,nullptr,&writable,&errors,&timeout)<=0)return std::nullopt;
#else
            pollfd p{s.fd_,POLLOUT,0};
            if(poll(&p,1,static_cast<int>(timeout_ms))<=0)return std::nullopt;
#endif
            int error=0;AddressLength size=static_cast<AddressLength>(sizeof(error));
            if(getsockopt(s.fd_,SOL_SOCKET,SO_ERROR,reinterpret_cast<char*>(&error),&size)!=0||error!=0)return std::nullopt;
        }
        return s;
    }
    Io write(std::span<const std::uint8_t> data){
        if(!open())return {IoStatus::closed,0};
        if(data.empty())return {IoStatus::again,0};
#ifdef MSG_NOSIGNAL
        constexpr int flags=MSG_NOSIGNAL;
#else
        constexpr int flags=0;
#endif
        const auto n=::send(fd_,reinterpret_cast<const char*>(data.data()),static_cast<int>(std::min<std::size_t>(data.size(),65536)),flags);
        if(n>0)return {IoStatus::progress,static_cast<std::size_t>(n)};
        if(n==0)return {IoStatus::closed,0};
        return {would_block()?IoStatus::again:IoStatus::error,0};
    }
    Io read(std::span<std::uint8_t> data){
        if(!open())return {IoStatus::closed,0};
        if(data.empty())return {IoStatus::again,0};
        const auto n=::recv(fd_,reinterpret_cast<char*>(data.data()),static_cast<int>(std::min<std::size_t>(data.size(),65536)),0);
        if(n>0)return {IoStatus::progress,static_cast<std::size_t>(n)};
        if(n==0)return {IoStatus::closed,0};
        return {would_block()?IoStatus::again:IoStatus::error,0};
    }
};
class FramedSocket {
    TcpSocket socket_;
    FrameReader reader_;
    FrameWriter writer_;
public:
    explicit FramedSocket(TcpSocket s):socket_(std::move(s)){}
    bool open()const{return socket_.open();}
    void close(){socket_.close();}
    bool queue(std::span<const std::uint8_t> data,QueueClass kind=QueueClass::reliable){return open()&&writer_.push(data,kind);}
    bool group(std::span<const std::span<const std::uint8_t>> frames,QueueClass kind){return open()&&writer_.group(frames,kind);}
    std::optional<Bytes> pop(){auto out=reader_.pop();if(reader_.failed())close();return out;}
    std::size_t pending()const{return writer_.pending();}
    std::size_t peak()const{return writer_.peak();}
    std::uint64_t replaced()const{return writer_.replaced();}
    std::uint64_t sent()const{return writer_.sent();}
    bool pump(){
        if(!open())return false;
        std::array<std::uint8_t,8192> buffer{};
        // Bound both RX and TX work per tick.
        std::size_t received=0,sent=0;
        while(received<65536&&reader_.available()){
            const auto limit=std::min({buffer.size(),reader_.available(),std::size_t(65536)-received});
            const auto r=socket_.read(std::span<std::uint8_t>(buffer).first(limit));
            if(r.status==IoStatus::again)break;
            if(r.status!=IoStatus::progress||!reader_.feed(std::span<const std::uint8_t>(buffer).first(r.count))){close();return false;}
            received+=r.count;
        }
        while(writer_.pending()&&sent<65536){
            const auto part=writer_.front().first(std::min(writer_.front().size(),65536-sent));
            const auto r=socket_.write(part);
            if(r.status==IoStatus::again)break;
            if(r.status!=IoStatus::progress||!writer_.consume(r.count)){close();return false;}
            sent+=r.count;
        }
        return true;
    }
};
}
