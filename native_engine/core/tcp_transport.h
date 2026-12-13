#pragma once
#include "stream_frames.h"
#include "net_protocol.h" // Compatibility until all transport callers use direct includes.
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
#include "tls_context.h"
namespace cv::net {
#ifdef _WIN32
using NativeSocket=SOCKET;
using AddressLength=int;
inline constexpr NativeSocket invalid_socket=INVALID_SOCKET;
inline void close_socket(NativeSocket s){closesocket(s);}
inline int socket_error_code(){return WSAGetLastError();}
inline bool would_block(){const int e=WSAGetLastError();return e==WSAEWOULDBLOCK||e==WSAEINPROGRESS;}
inline bool nonblocking(NativeSocket s){u_long value=1;return ioctlsocket(s,FIONBIO,&value)==0;}
#else
using NativeSocket=int;
using AddressLength=socklen_t;
inline constexpr NativeSocket invalid_socket=-1;
inline void close_socket(NativeSocket s){::close(s);}
inline int socket_error_code(){return errno;}
inline bool would_block(){return errno==EAGAIN||errno==EWOULDBLOCK||errno==EINPROGRESS||errno==EINTR;}
inline bool nonblocking(NativeSocket s){const int old=fcntl(s,F_GETFL,0);return old>=0&&fcntl(s,F_SETFL,old|O_NONBLOCK)==0;}
#endif
// Cross-platform diagnostic classes; no remote address or arbitrary OS text.
inline const char* tcp_connect_failure(int error){
#ifdef _WIN32
    if(error==WSAECONNREFUSED)return "TCP refused";
    if(error==WSAENETUNREACH||error==WSAEHOSTUNREACH||error==WSAENETDOWN)return "TCP unreachable";
    if(error==WSAEACCES)return "TCP denied";
    if(error==WSAECONNRESET)return "TCP reset";
    if(error==WSAETIMEDOUT)return "TCP timeout";
#else
    if(error==ECONNREFUSED)return "TCP refused";
    if(error==ENETUNREACH||error==EHOSTUNREACH||error==ENETDOWN)return "TCP unreachable";
    if(error==EACCES||error==EPERM)return "TCP denied";
    if(error==ECONNRESET)return "TCP reset";
    if(error==ETIMEDOUT)return "TCP timeout";
#endif
    return "TCP connect";
}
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
        std::array<char,16> address_text{};
        std::copy(ip.begin(),ip.end(),address_text.begin());
        if(inet_pton(AF_INET,address_text.data(),&a.sin_addr)!=1)return std::nullopt;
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
#ifndef _WIN32
        // Allow a new listener after a room closes while old connections are
        // in TIME_WAIT. Do not enable SO_REUSEPORT or share live listeners.
        int reuse=1;
        if(setsockopt(s.fd_,SOL_SOCKET,SO_REUSEADDR,reinterpret_cast<const char*>(&reuse),static_cast<AddressLength>(sizeof(reuse)))!=0)return std::nullopt;
#endif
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
    static bool valid_ipv4(std::string_view ip){return address(ip,1).has_value();}
    // Initiate a nonblocking connection; caller polls without waiting.
    static std::optional<TcpSocket> begin_connect(std::string_view ip,std::uint16_t port,bool& pending,int* native_error=nullptr){
        pending=false;if(native_error)*native_error=0;
        auto a=address(ip,port);if(!a||!port)return std::nullopt;
        TcpSocket s(::socket(AF_INET,SOCK_STREAM,IPPROTO_TCP));
        if(!s.open()||!s.tune()){if(native_error)*native_error=socket_error_code();return std::nullopt;}
        if(::connect(s.fd_,reinterpret_cast<const sockaddr*>(&*a),static_cast<AddressLength>(sizeof(*a)))!=0){
            if(!would_block()){if(native_error)*native_error=socket_error_code();return std::nullopt;}
            pending=true;
        }
        return s;
    }
    IoStatus connect_status(int* native_error=nullptr)const{
        if(native_error)*native_error=0;
        if(!open())return IoStatus::closed;
#ifdef _WIN32
        fd_set writable,errors;FD_ZERO(&writable);FD_ZERO(&errors);FD_SET(fd_,&writable);FD_SET(fd_,&errors);
        timeval timeout{};const auto ready=select(0,nullptr,&writable,&errors,&timeout);
#else
        pollfd p{fd_,POLLOUT,0};const auto ready=poll(&p,1,0);
#endif
        if(ready==0)return IoStatus::again;
        if(ready<0){
            if(would_block())return IoStatus::again;
            if(native_error)*native_error=socket_error_code();
            return IoStatus::error;
        }
        int error=0;AddressLength size=static_cast<AddressLength>(sizeof(error));
        if(getsockopt(fd_,SOL_SOCKET,SO_ERROR,reinterpret_cast<char*>(&error),&size)!=0){
            if(native_error)*native_error=socket_error_code();
            return IoStatus::error;
        }
#ifdef _WIN32
        // select reports unsuccessful connect through exceptfds. Even if the
        // pending SO_ERROR was already cleared, it must not become success.
        if(FD_ISSET(fd_,&errors)&&error==0)error=WSAECONNABORTED;
#endif
        if(native_error)*native_error=error;
        return error==0?IoStatus::progress:IoStatus::error;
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
// Bounded BIO pair keeps TLS independent of native socket handle width.
inline constexpr std::size_t tls_buffer=65536,tls_chunk=16384;
class FramedSocket {
    TcpSocket socket_;
    std::shared_ptr<TlsContext> context_;
    std::unique_ptr<SSL,decltype(&SSL_free)> ssl_{nullptr,SSL_free};
    std::unique_ptr<BIO,decltype(&BIO_free)> network_{nullptr,BIO_free};
    FrameReader reader_;
    FrameWriter writer_;
    std::array<std::uint8_t,tls_chunk> staged_{};
    std::size_t staged_size_{};
    std::uint64_t wire_sent_{},wire_received_{};
    bool ready_{},server_{};
    std::optional<Fingerprint> expected_,peer_;
    bool retryable(int result){
        const auto error=SSL_get_error(ssl_.get(),result);
        return error==SSL_ERROR_WANT_READ||error==SSL_ERROR_WANT_WRITE;
    }
    bool flush(std::size_t& budget){
        while(budget&&BIO_ctrl_pending(network_.get())){
            char* bytes=nullptr;const int n=BIO_nread0(network_.get(),&bytes);
            if(n<=0)return false;
            auto data=std::span<const std::uint8_t>(reinterpret_cast<const std::uint8_t*>(bytes),std::min<std::size_t>(static_cast<std::size_t>(n),budget));
            const auto sent=socket_.write(data);
            if(sent.status==IoStatus::again)return true;
            if(sent.status!=IoStatus::progress||BIO_nread(network_.get(),&bytes,static_cast<int>(sent.count))!=static_cast<int>(sent.count))return false;
            budget-=sent.count;wire_sent_+=sent.count;
        }
        return true;
    }
    bool receive_wire(){
        std::size_t budget=65536;
        while(budget){
            if(!BIO_ctrl_get_write_guarantee(network_.get()))break;
            // Direct BIO pair ring-buffer access (BIO_nwrite0/nwrite).
            // Reserve a contiguous span and commit only actual recv bytes.
            // No SSL/BIO operation may intervene before the commit.
            char* bytes=nullptr;const int writable=BIO_nwrite0(network_.get(),&bytes);
            if(writable<=0||!bytes)return false;
            const auto n=std::min({std::size_t(8192),budget,static_cast<std::size_t>(writable)});
            const auto got=socket_.read(std::span<std::uint8_t>(reinterpret_cast<std::uint8_t*>(bytes),n));
            if(got.status==IoStatus::again)break;
            if(got.status!=IoStatus::progress||!got.count||got.count>n||
               BIO_nwrite(network_.get(),&bytes,static_cast<int>(got.count))!=static_cast<int>(got.count))return false;
            budget-=got.count;wire_received_+=got.count;
        }
        return true;
    }
    bool verify_peer(){
        if(SSL_version(ssl_.get())!=TLS1_3_VERSION)return false;
        if(context_->protected_room())return SSL_session_reused(ssl_.get())==1;
        if(server_)return true;
        std::unique_ptr<X509,decltype(&X509_free)> cert(SSL_get1_peer_certificate(ssl_.get()),X509_free);
        peer_=certificate_fingerprint(cert.get());
        return peer_&&(!expected_||*peer_==*expected_);
    }
public:
    FramedSocket(TcpSocket s,std::shared_ptr<TlsContext> context,bool server,std::optional<Fingerprint> expected={})
        :socket_(std::move(s)),context_(std::move(context)),server_(server),expected_(expected){
        if(!context_){close();return;}
        ssl_.reset(SSL_new(context_->native()));
        BIO* internal=nullptr;BIO* external=nullptr;
        if(!ssl_||BIO_new_bio_pair(&internal,tls_buffer,&external,tls_buffer)!=1){
            BIO_free(internal);BIO_free(external);close();return;
        }
        network_.reset(external);SSL_set_bio(ssl_.get(),internal,internal);
        SSL_set_mode(ssl_.get(),SSL_MODE_ACCEPT_MOVING_WRITE_BUFFER);
        if(server_)SSL_set_accept_state(ssl_.get());else SSL_set_connect_state(ssl_.get());
    }
    bool open()const{return socket_.open();}
    void close(){
        socket_.close();ready_=false;ssl_.reset();network_.reset();context_.reset();
        reader_.release();writer_.release();OPENSSL_cleanse(staged_.data(),staged_.size());staged_size_=0;
    }
    bool secure()const{return ready_&&open();}
    bool authenticated()const{return secure()&&context_->protected_room();}
    std::optional<Fingerprint> peer_fingerprint()const{return peer_;}
    bool queue(std::span<const std::uint8_t> data,QueueClass kind=QueueClass::reliable){return open()&&writer_.push(data,kind);}
    bool group(std::span<const std::span<const std::uint8_t>> frames,QueueClass kind){return open()&&writer_.group(frames,kind);}
    std::optional<Bytes> pop(){if(!open())return std::nullopt;auto out=reader_.pop();if(reader_.failed()){close();return std::nullopt;}return out;}
    std::size_t pending()const{return writer_.pending()+staged_size_+(network_?static_cast<std::size_t>(BIO_ctrl_pending(network_.get())):0);}
    std::size_t peak()const{return writer_.peak();}
    std::size_t buffered_receive()const{
        // Logical queued bytes, not allocator capacity or OS socket buffers.
        const auto bio=network_?tls_buffer-static_cast<std::size_t>(BIO_ctrl_get_write_guarantee(network_.get())):0;
        return max_pending-reader_.available()+bio+(ssl_?static_cast<std::size_t>(SSL_pending(ssl_.get())):0);
    }
    std::uint64_t replaced()const{return writer_.replaced();}
    std::uint64_t sent()const{return wire_sent_;}
    std::uint64_t received()const{return wire_received_;}
    bool pump(std::size_t send_budget=65536){
        if(!open())return false;
        std::size_t budget=std::min<std::size_t>(send_budget,65536);
        if(!flush(budget)||!receive_wire()){close();return false;}
        if(!ready_){
            ERR_clear_error();const auto result=SSL_do_handshake(ssl_.get());
            if(result==1){
                if(!verify_peer()){close();return false;}
                ready_=true;
            }else if(!retryable(result)){close();return false;}
            if(!flush(budget)){close();return false;}
            if(!ready_)return true;
        }
        std::array<std::uint8_t,8192> buffer{};
        std::size_t received=0,staged_work=0;
        while(received<65536&&reader_.available()&&!staged_size_){
            const auto limit=std::min({buffer.size(),reader_.available(),std::size_t(65536)-received});
            std::size_t n=0;ERR_clear_error();const auto result=SSL_read_ex(ssl_.get(),buffer.data(),limit,&n);
            if(result!=1){if(retryable(result))break;close();return false;}
            if(!n||!reader_.feed(std::span<const std::uint8_t>(buffer).first(n))){close();return false;}
            received+=n;
        }
        while((writer_.pending()||staged_size_)&&staged_work<65536){
            if(!staged_size_){
                const auto front=writer_.front();
                const auto part=front.first(std::min({front.size(),staged_.size(),std::size_t(65536)-staged_work}));
                staged_size_=part.size();std::copy(part.begin(),part.end(),staged_.begin());
                if(!writer_.consume(staged_size_)){close();return false;}
            }
            std::size_t n=0;ERR_clear_error();const auto result=SSL_write_ex(ssl_.get(),staged_.data(),staged_size_,&n);
            if(result!=1){if(retryable(result))break;close();return false;}
            if(n!=staged_size_){close();return false;}
            staged_work+=n;staged_size_=0;
            if(!flush(budget)){close();return false;}
        }
        if(!flush(budget)){close();return false;}
        return true;
    }
};
}
