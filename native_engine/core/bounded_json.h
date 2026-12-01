#pragma once
#include <sstream>
#include <locale>
#include <cmath>
#include <map>
#include <string>
#include <string_view>
#include <variant>
#include <vector>
namespace cv::json {
struct Value {
    using Array=std::vector<Value>;
    using Object=std::map<std::string,Value>;
    std::variant<std::nullptr_t,bool,double,std::string,Array,Object> data=nullptr;
    template<class T> const T* as() const { return std::get_if<T>(&data); }
};
inline constexpr std::size_t max_bytes=256*1024;
class Parser {
    std::string_view text_;
    std::size_t i_=0,nodes_=0;
    void space(){while(i_<text_.size()&&(text_[i_]==' '||text_[i_]=='\n'||text_[i_]=='\r'||text_[i_]=='\t'))++i_;}
    bool take(char c){space();if(i_<text_.size()&&text_[i_]==c){++i_;return true;}return false;}
    bool literal(std::string_view s){if(text_.substr(i_,s.size())!=s)return false;i_+=s.size();return true;}
    bool hex(unsigned& v){
        v=0;
        for(int n=0;n<4;++n){
            if(i_==text_.size())return false;
            char c=text_[i_++];
            unsigned d=0;
            if(c>='0'&&c<='9')d=static_cast<unsigned>(c-'0');
            else if(c>='a'&&c<='f')d=static_cast<unsigned>(c-'a'+10);
            else if(c>='A'&&c<='F')d=static_cast<unsigned>(c-'A'+10);
            else return false;
            v=v*16+d;
        }
        return true;
    }
    static void utf8(std::string& s,unsigned v){
        if(v<0x80)s+=static_cast<char>(v);
        else if(v<0x800){s+=static_cast<char>(0xc0|(v>>6));s+=static_cast<char>(0x80|(v&63));}
        else if(v<0x10000){s+=static_cast<char>(0xe0|(v>>12));s+=static_cast<char>(0x80|((v>>6)&63));s+=static_cast<char>(0x80|(v&63));}
        else {s+=static_cast<char>(0xf0|(v>>18));s+=static_cast<char>(0x80|((v>>12)&63));s+=static_cast<char>(0x80|((v>>6)&63));s+=static_cast<char>(0x80|(v&63));}
    }
    bool string(std::string& out){
        if(!take('"'))return false;
        while(i_<text_.size()){
            unsigned char c=static_cast<unsigned char>(text_[i_++]);
            if(c=='"')return true;
            if(c<32)return false;
            if(c!='\\'){
                if(c>=128){
                    unsigned v=0,count=0,min=0;
                    if(c>=0xc2&&c<=0xdf){v=c&31;count=1;min=0x80;}
                    else if(c>=0xe0&&c<=0xef){v=c&15;count=2;min=0x800;}
                    else if(c>=0xf0&&c<=0xf4){v=c&7;count=3;min=0x10000;}
                    else return false;
                    for(unsigned k=0;k<count;++k){if(i_==text_.size())return false;unsigned char d=static_cast<unsigned char>(text_[i_++]);if((d&0xc0)!=0x80)return false;v=(v<<6)|(d&63);}
                    if(v<min||v>0x10ffff||(v>=0xd800&&v<=0xdfff))return false;
                    utf8(out,v);
                }else out+=static_cast<char>(c);
                continue;
            }
            if(i_==text_.size())return false;
            switch(text_[i_++]){
                case '"':out+='"';break;case '\\':out+='\\';break;case '/':out+='/';break;
                case 'b':out+='\b';break;case 'f':out+='\f';break;case 'n':out+='\n';break;case 'r':out+='\r';break;case 't':out+='\t';break;
                case 'u':{
                    unsigned v=0;if(!hex(v))return false;
                    if(v>=0xd800&&v<=0xdbff){
                        unsigned low=0;
                        if(!literal("\\u")||!hex(low)||low<0xdc00||low>0xdfff)return false;
                        v=0x10000+((v-0xd800)<<10)+(low-0xdc00);
                    }else if(v>=0xdc00&&v<=0xdfff)return false;
                    utf8(out,v);break;
                }
                default:return false;
            }
        }
        return false;
    }
    bool digit()const{return i_<text_.size()&&text_[i_]>='0'&&text_[i_]<='9';}
    bool number(double& n){
        const auto start=i_;
        if(i_<text_.size()&&text_[i_]=='-')++i_;
        if(!digit())return false;
        if(text_[i_]=='0')++i_;else while(digit())++i_;
        if(i_<text_.size()&&text_[i_]=='.'){++i_;if(!digit())return false;while(digit())++i_;}
        if(i_<text_.size()&&(text_[i_]=='e'||text_[i_]=='E')){
            ++i_;if(i_<text_.size()&&(text_[i_]=='+'||text_[i_]=='-'))++i_;
            if(!digit())return false;
            while(digit())++i_;
        }
        // The lexer already enforces JSON grammar. Classic locale stream
        // conversion is available on Android NDK 27 as well as host C++20.
        const auto token=text_.substr(start,i_-start);
        std::istringstream input{std::string(token)};
        input.imbue(std::locale::classic());
        input>>std::noskipws>>n;
        if(!input||!input.eof()||!std::isfinite(n))return false;
        // Match the old out-of-range behavior for nonzero underflow.
        if(n==0){
            for(char c:token){
                if(c=='e'||c=='E')break;
                if(c>='1'&&c<='9')return false;
            }
        }
        return true;
    }
    bool value(Value& v,unsigned depth){
        space();if(i_==text_.size()||depth>16||++nodes_>16384)return false;
        switch(text_[i_]){
            case '{':{
                ++i_;Value::Object o;
                if(!take('}'))for(;;){
                    std::string key;Value child;
                    if(!string(key)||!take(':')||!value(child,depth+1)||!o.emplace(std::move(key),std::move(child)).second)return false;
                    if(take('}'))break;
                    if(!take(','))return false;
                }
                v.data=std::move(o);return true;
            }
            case '[':{
                ++i_;Value::Array a;
                if(!take(']'))for(;;){
                    Value child;if(!value(child,depth+1))return false;
                    a.push_back(std::move(child));if(take(']'))break;
                    if(!take(','))return false;
                }
                v.data=std::move(a);return true;
            }
            case '"':{std::string s;if(!string(s))return false;v.data=std::move(s);return true;}
            case 't':if(!literal("true"))return false;v.data=true;return true;
            case 'f':if(!literal("false"))return false;v.data=false;return true;
            case 'n':if(!literal("null"))return false;v.data=nullptr;return true;
            default:{double n=0;if(!number(n))return false;v.data=n;return true;}
        }
    }
public:
    explicit Parser(std::string_view text):text_(text){}
    bool parse(Value& out){
        if(text_.size()>max_bytes)return false;
        Value v;if(!value(v,0))return false;
        space();if(i_!=text_.size())return false;
        out=std::move(v);return true;
    }
};
inline const Value* get(const Value::Object& o,std::string_view k){
    auto it=o.find(std::string(k));return it==o.end()?nullptr:&it->second;
}
} // namespace cv::json
