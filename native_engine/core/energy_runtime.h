#pragma once
#include "blueprint_domain.h"
#include <utility>
namespace cv::runtime {
using domain::Blueprint;
using domain::Spec;
using domain::Flag;
using Id=std::uint32_t;
inline double number(const domain::Settings& s,const char* section,const char* key,double fallback) {
    auto i=s.find(section);if(i==s.end())return fallback;
    auto j=i->second.find(key);if(j==i->second.end())return fallback;
    auto* v=std::get_if<double>(&j->second);return v?*v:fallback;
}
inline bool boolean(const domain::Settings& s,const char* section,const char* key,bool fallback) {
    auto i=s.find(section);if(i==s.end())return fallback;
    auto j=i->second.find(key);if(j==i->second.end())return fallback;
    auto* v=std::get_if<bool>(&j->second);return v?*v:fallback;
}
// Runtime owns charge and damage separately from the original blueprint.
// Graph rebuilds only on switch, destruction or physical group changes.
class Energy {
    struct Node {
        const Spec* spec{};
        std::size_t group{};
        std::vector<Id> neighbors;
        bool electric{},alive=true,manual_closed=true;
        std::optional<bool> relay;
        double health=1,charge=0,generation_scale=1,powered=0;
        std::optional<std::size_t> circuit;
    };
    struct Circuit {std::vector<Id> ids,batteries,generators;double available=0,capacity=0;};
    std::map<Id,Node> nodes_;
    std::vector<Circuit> circuits_;
    bool dirty_=true,enabled_=true,open_=false;
    double dt_=0,requested_=0,delivered_=0;
    bool conductive(const Node& n)const {
        return n.alive&&n.electric&&(n.spec->id!="switch"||(enabled_&&n.relay.value_or(n.manual_closed)));
    }
    void rebuild(){
        if(!dirty_)return;
        circuits_.clear();
        for(auto& [id,node]:nodes_){(void)id;node.circuit.reset();}
        for(auto& [id,node]:nodes_){
            if(!conductive(node)||node.circuit)continue;
            auto index=circuits_.size();circuits_.emplace_back();
            auto& c=circuits_.back();
            c.ids.push_back(id);node.circuit=index;
            for(std::size_t j=0;j<c.ids.size();++j){
                const auto& n=nodes_.at(c.ids[j]);
                for(auto other:n.neighbors){
                    auto& q=nodes_.at(other);
                    if(q.group==n.group&&conductive(q)&&!q.circuit){
                        q.circuit=index;c.ids.push_back(other);
                    }
                }
            }
            std::sort(c.ids.begin(),c.ids.end());
            for(auto q:c.ids){
                const auto& spec=*nodes_.at(q).spec;
                if(spec.capacity>0){c.batteries.push_back(q);c.capacity+=spec.capacity;}
                if(spec.generation>0)c.generators.push_back(q);
            }
        }
        dirty_=false;
    }
public:
    static std::optional<Energy> create(const Blueprint& input){
        Blueprint b;if(domain::replace(b,input)!=domain::Fault::none)return std::nullopt;
        domain::Plan p;if(domain::plan(b,p)!=domain::Fault::none)return std::nullopt;
        return create_with_groups(b,p.owner);
    }
    // Caller supplies the physical grouping from a validated compiler.
    // Mechanical beams are NOT conductive: only existing electric adjacency.
    static std::optional<Energy> create_with_groups(const Blueprint& input,const std::map<Id,std::size_t>& groups){
        Blueprint b;if(domain::replace(b,input)!=domain::Fault::none||groups.size()!=b.parts.size())return std::nullopt;
        domain::Index i;if(domain::index(b,i)!=domain::Fault::none)return std::nullopt;
        Energy e;
        for(const auto& part:b.parts){
            Node n;
            auto group=groups.find(part.id);if(group==groups.end())return std::nullopt;
            n.spec=domain::find_spec(part.kind);n.group=group->second;
            n.neighbors.assign(i.neighbors.at(part.id).begin(),i.neighbors.at(part.id).end());
            n.electric=n.spec->has(Flag::electric)||(n.spec->has(Flag::weapon)&&boolean(part.settings,"weapon_config","powered",false));
            n.charge=n.spec->capacity;
            e.nodes_.emplace(part.id,std::move(n));
        }
        return e;
    }
    double health(Id id)const{auto i=nodes_.find(id);return i==nodes_.end()||!i->second.alive?0:i->second.health;}
    bool alive(Id id)const{auto i=nodes_.find(id);return i!=nodes_.end()&&i->second.alive;}
    bool set_health(Id id,double ratio){
        auto i=nodes_.find(id);
        if(open_||i==nodes_.end()||!i->second.alive||!std::isfinite(ratio)||ratio<0||ratio>1)return false;
        i->second.health=ratio;
        if(ratio==0){i->second.alive=false;i->second.charge=0;dirty_=true;}
        return true;
    }
    bool disconnect(Id a,Id b){
        if(open_)return false;
        auto first=nodes_.find(a),second=nodes_.find(b);
        if(first==nodes_.end()||second==nodes_.end())return false;
        auto& x=first->second.neighbors;auto& y=second->second.neighbors;
        if(std::find(x.begin(),x.end(),b)==x.end())return false;
        std::erase(x,b);std::erase(y,a);dirty_=true;return true;
    }
    bool set_group(Id id,std::size_t group){
        auto i=nodes_.find(id);
        if(open_||i==nodes_.end()||!i->second.alive)return false;
        if(i->second.group!=group){i->second.group=group;dirty_=true;}
        return true;
    }
    bool set_switch(Id id,bool closed){
        auto i=nodes_.find(id);
        if(open_||i==nodes_.end()||!i->second.alive||i->second.spec->id!="switch")return false;
        if(i->second.manual_closed!=closed){i->second.manual_closed=closed;dirty_=true;}
        return true;
    }
    bool set_relay(Id id,std::optional<bool> closed){
        auto i=nodes_.find(id);
        if(open_||i==nodes_.end()||!i->second.alive||i->second.spec->id!="switch")return false;
        if(i->second.relay!=closed){i->second.relay=closed;dirty_=true;}
        return true;
    }
    bool set_switches_enabled(bool enabled){
        if(open_)return false;
        if(enabled_!=enabled){enabled_=enabled;dirty_=true;}
        return true;
    }
    bool generation_scale(Id id,double scale){
        auto i=nodes_.find(id);if(open_||i==nodes_.end()||!std::isfinite(scale)||scale<0||scale>1)return false;
        i->second.generation_scale=scale;return true;
    }
    bool in_tick()const{return open_;}
    double step_seconds()const{return dt_;}
    bool begin(double dt){
        if(open_||!std::isfinite(dt)||dt<=0||dt>1)return false;
        rebuild();open_=true;dt_=dt;requested_=delivered_=0;
        for(auto& [id,node]:nodes_){(void)id;node.powered=0;}
        for(auto& c:circuits_){
            c.available=0;
            for(auto id:c.generators){const auto& n=nodes_.at(id);c.available+=n.spec->generation*n.health*n.generation_scale*dt;}
        }
        return true;
    }
    double consume(Id id,double amount){
        if(!open_||!std::isfinite(amount)||amount<0)return 0;
        auto node=nodes_.find(id);
        if(node==nodes_.end()||!node->second.alive)return 0;
        if(amount==0)return 1;
        requested_+=amount;
        auto& consumer=node->second;
        if(!consumer.circuit){consumer.powered=0;return 0;}
        auto& c=circuits_[*consumer.circuit];
        double used=std::min(amount,c.available);c.available-=used;
        for(auto battery:c.batteries){
            if(used>=amount)break;
            auto& n=nodes_.at(battery);
            const double take=std::min(std::max(0.0,amount-used),n.charge);
            n.charge-=take;used+=take;
            if(used>=amount)break;
        }
        delivered_+=used;const double ratio=std::clamp(used/amount,0.0,1.0);consumer.powered=ratio;
        return ratio;
    }
    bool end(){
        if(!open_)return false;
        for(auto& c:circuits_){
            for(auto battery:c.batteries){
                if(c.available<=0)break;
                auto& n=nodes_.at(battery);
                const double take=std::min(c.available,std::max(0.0,n.spec->capacity-n.charge));
                n.charge+=take;c.available-=take;
            }
            c.available=0;
        }
        open_=false;return true;
    }
    // Read-only equipment preview. Never rebuild a live graph from the renderer.
    bool has_stored(Id id,double amount)const{
        if(dirty_){auto copy=*this;copy.rebuild();return copy.has_stored(id,amount);}
        const auto node=nodes_.find(id);
        if(node==nodes_.end()||!node->second.circuit)return false;
        double total=0;
        for(auto b:circuits_[*node->second.circuit].batteries)total+=nodes_.at(b).charge;
        return total>=amount;
    }
    // Atomic all-or-nothing withdrawal after continuous consumers and recharge.
    bool spend_stored(Id id,double amount){
        if(open_||!std::isfinite(amount)||amount<=0)return false;
        auto node=nodes_.find(id);if(node==nodes_.end()||!node->second.alive)return false;
        rebuild();if(!has_stored(id,amount))return false;
        auto& c=circuits_[*node->second.circuit];
        double remaining=amount;
        for(auto b:c.batteries){
            if(remaining<=0)break;
            auto& charge=nodes_.at(b).charge;
            const double take=std::min(remaining,charge);charge-=take;remaining-=take;
        }
        return true;
    }
    // Effective contact includes manual, relay, global enable and damage.
    bool switch_closed(Id id)const{
        const auto i=nodes_.find(id);
        return i!=nodes_.end()&&i->second.spec->id=="switch"&&conductive(i->second);
    }
    double charge(Id id)const{auto i=nodes_.find(id);return i==nodes_.end()?0:i->second.charge;}
    double powered(Id id)const{auto i=nodes_.find(id);return i==nodes_.end()?0:i->second.powered;}
    double requested()const{return requested_;}
    double delivered()const{return delivered_;}
    double circuit_storage_ratio(Id id){
        rebuild();const auto node=nodes_.find(id);
        if(node==nodes_.end()||!node->second.circuit)return 0;
        const auto& c=circuits_[*node->second.circuit];
        double total=0;
        for(auto b:c.batteries)total+=nodes_.at(b).charge;
        return c.capacity>0?std::clamp(total/c.capacity,0.0,1.0):0;
    }
    std::size_t circuit_count(){rebuild();return circuits_.size();}
};
} // namespace cv::runtime
