#pragma once
// OpenSSL may include Windows SDK headers itself. Establish the platform
// policy before the first such include, including standalone header users.
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#endif
#include <openssl/ssl.h>
#include <openssl/rand.h>
#include <openssl/evp.h>
#include <openssl/x509.h>
#include <openssl/err.h>
#include <array>
#include <string>
#include <string_view>
#include <memory>
#include <algorithm>
#include <optional>
#include <cstring>
namespace cv::net {
using Fingerprint=std::array<unsigned char,32>;
inline int hex_digit(char c){
    if(c>='0'&&c<='9')return c-'0';
    if(c>='a'&&c<='f')return c-'a'+10;
    if(c>='A'&&c<='F')return c-'A'+10;
    return -1;
}
inline bool valid_room_code(std::string_view code){
    return code.empty()||(code.size()==64&&std::all_of(code.begin(),code.end(),[](char c){return hex_digit(c)>=0;}));
}
inline std::optional<Fingerprint> certificate_fingerprint(X509* cert){
    Fingerprint digest{};unsigned size=0;
    if(!cert||X509_digest(cert,EVP_sha256(),digest.data(),&size)!=1||size!=digest.size())return std::nullopt;
    return digest;
}
class TlsContext {
    std::unique_ptr<SSL_CTX,decltype(&SSL_CTX_free)> ctx_{nullptr,SSL_CTX_free};
    Fingerprint key_{};
    friend class LanHost;
    friend class SharedEditorRoom;
    // Export only through the local host's explicit invitation action.
    std::string invitation_code()const{
        if(!protected_)return {};
        constexpr char hex[]="0123456789abcdef";
        std::string out;out.reserve(64);
        for(const auto b:key_){out+=hex[b>>4];out+=hex[b&15];}
        return out;
    }
    bool protected_{};
    static constexpr unsigned char identity_[]="cv-room-v18";
    static SSL_SESSION* session(SSL* ssl,const TlsContext& context){
        const unsigned char suite[]={0x13,0x01};
        const auto* cipher=SSL_CIPHER_find(ssl,suite);
        auto* out=SSL_SESSION_new();
        if(!out||!cipher||SSL_SESSION_set_protocol_version(out,TLS1_3_VERSION)!=1||
           SSL_SESSION_set_cipher(out,cipher)!=1||
           SSL_SESSION_set1_master_key(out,context.key_.data(),context.key_.size())!=1){
            SSL_SESSION_free(out);return nullptr;
        }
        return out;
    }
    static int client_psk(SSL* ssl,const EVP_MD* md,const unsigned char** id,std::size_t* id_size,SSL_SESSION** out){
        auto* context=static_cast<TlsContext*>(SSL_CTX_get_app_data(SSL_get_SSL_CTX(ssl)));
        *out=nullptr;
        if(!context||!context->protected_||(md&&!EVP_MD_is_a(md,"SHA256")))return 0;
        *id=identity_;*id_size=sizeof(identity_)-1;*out=session(ssl,*context);
        return *out?1:0;
    }
    static int server_psk(SSL* ssl,const unsigned char* id,std::size_t size,SSL_SESSION** out){
        auto* context=static_cast<TlsContext*>(SSL_CTX_get_app_data(SSL_get_SSL_CTX(ssl)));
        *out=nullptr;
        if(!context||!context->protected_||size!=sizeof(identity_)-1||std::memcmp(id,identity_,size)!=0)return 1;
        *out=session(ssl,*context);return *out?1:0;
    }
    bool install_certificate(){
        std::unique_ptr<EVP_PKEY,decltype(&EVP_PKEY_free)> key(EVP_PKEY_Q_keygen(nullptr,nullptr,"EC","prime256v1"),EVP_PKEY_free);
        std::unique_ptr<X509,decltype(&X509_free)> cert(X509_new(),X509_free);
        if(!key||!cert||X509_set_version(cert.get(),2)!=1||ASN1_INTEGER_set(X509_get_serialNumber(cert.get()),1)!=1||
           !X509_gmtime_adj(X509_getm_notBefore(cert.get()),-60)||!X509_gmtime_adj(X509_getm_notAfter(cert.get()),31536000L)||
           X509_set_pubkey(cert.get(),key.get())!=1)return false;
        auto* name=X509_get_subject_name(cert.get());
        const unsigned char cn[]="Crafty Vehicles LAN";
        if(!name||X509_NAME_add_entry_by_txt(name,"CN",MBSTRING_ASC,cn,-1,-1,0)!=1||
           X509_set_issuer_name(cert.get(),name)!=1||X509_sign(cert.get(),key.get(),EVP_sha256())<=0)return false;
        return SSL_CTX_use_certificate(ctx_.get(),cert.get())==1&&SSL_CTX_use_PrivateKey(ctx_.get(),key.get())==1&&SSL_CTX_check_private_key(ctx_.get())==1;
    }
public:
    ~TlsContext(){OPENSSL_cleanse(key_.data(),key_.size());}
    static std::shared_ptr<TlsContext> create(bool server,std::string_view code){
        if(!valid_room_code(code))return {};
        auto result=std::make_shared<TlsContext>();
        result->ctx_.reset(SSL_CTX_new(server?TLS_server_method():TLS_client_method()));
        auto* ctx=result->ctx_.get();
        if(!ctx||SSL_CTX_set_min_proto_version(ctx,TLS1_3_VERSION)!=1||SSL_CTX_set_max_proto_version(ctx,TLS1_3_VERSION)!=1||
           SSL_CTX_set_ciphersuites(ctx,"TLS_AES_128_GCM_SHA256")!=1||
           SSL_CTX_set_num_tickets(ctx,0)!=1||SSL_CTX_set_max_early_data(ctx,0)!=1)return {};
        SSL_CTX_set_session_cache_mode(ctx,SSL_SESS_CACHE_OFF);
        SSL_CTX_set_options(ctx,SSL_OP_NO_TICKET|SSL_OP_NO_RENEGOTIATION);
        SSL_CTX_set_verify(ctx,SSL_VERIFY_NONE,nullptr);
        SSL_CTX_set_app_data(ctx,result.get());
        result->protected_=!code.empty();
        if(result->protected_){
            for(std::size_t i=0;i<result->key_.size();++i)result->key_[i]=static_cast<unsigned char>(hex_digit(code[2*i])*16+hex_digit(code[2*i+1]));
            if(server)SSL_CTX_set_psk_find_session_callback(ctx,server_psk);
            else SSL_CTX_set_psk_use_session_callback(ctx,client_psk);
        }else if(server&&!result->install_certificate())return {};
        return result;
    }
    SSL_CTX* native()const{return ctx_.get();}
    bool protected_room()const{return protected_;}
    std::optional<Fingerprint> fingerprint()const{return certificate_fingerprint(SSL_CTX_get0_certificate(ctx_.get()));}
};
}
