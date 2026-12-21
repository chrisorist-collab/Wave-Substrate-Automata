#pragma once
#include "field.hpp"
#include <optional>

namespace wave {
// Scale logarithmic loss per collapse. For fixed geometry, 1000 new
// generations retain the energy of one legacy generation before rounding.
inline R loss_fraction(const R& compressed) {
    return -expm1(log1p(-legacy_recoil_coupling*compressed)/cascade_persistence);
}

// Uniform shell energy density and compression work integrated over the
// participating shell. Use a mode's complete support during launch.
inline Parent compress(const Packet& p,R at) {
    R outer=std::max(p.radius(at),2*p.width),inner=outer-2*p.width;
    R shell=(outer-inner)*(outer*outer+outer*inner+inner*inner);
    R volume=2*tau*shell/3;
    static const R standard_shell=8*half_width*half_width*half_width;
    static const R standard_fraction=1-core*core*core/standard_shell;
    static const R standard_loss=loss_fraction(standard_fraction);
    static const R standard_scale=sqrt(1-standard_loss);
    bool standard=inner==0 && p.width==half_width;
    R fraction=standard?standard_fraction:std::max(R(0),1-core*core*core/shell);
    R energy=amount(p.energy);
    R work=energy*fraction;
    R loss=standard?standard_loss:loss_fraction(fraction);
    Energy emitted=units(energy*loss);
    Energy trapped=p.energy-emitted;
    R scale=standard && energy>R("1e-400")?standard_scale:sqrt(amount(trapped)/energy);
    return {p,at,trapped,volume,work,scale};
}

inline Packet snap_back(Cell& cell,Id packet_id,R at) {
    Energy radiation=0;
    R work=0;
    for(auto& parent:cell.parents) {
        cell.stored+=parent.retained;
        radiation+=parent.packet.energy-parent.retained;
        work+=parent.compression;
    }
    cell.action=work*core/light_speed;
    R ratio=work/reference_work;
    Tone t{reference_wavelength*ratio,reference_amplitude*ratio,
           cell.sign<0?R(0.5):R(0),{},packet_id};
    return {packet_id,cell.x,{},at,half_width,{t},radiation,0,cell.id};
}

// A release contains independent rays. Only the search axis uses the net
// momentum. Probe the first free sphere beyond the compressed source core.
struct Encounter { Id group; R at; V x; };
struct Carrier { R lambda,phase,amp,width; };
struct TemporalJet { R f{},slope{},second{}; };
inline TemporalJet temporal(const std::vector<Carrier>& waves,R time) {
    TemporalJet j;
    for(auto& t:waves) {
        R lag=t.width-time,u=lag/t.width,v=1-u*u;
        if(v<=0) continue;
        R k=tau/t.lambda,angle=tau*mod1(t.phase+lag/t.lambda);
        R a=t.amp*v*v*v*exp(-R(4.5)*u*u);
        R c=a*cos(angle),sn=a*sin(angle);
        R l=(9*u+6*u/v)/t.width;
        R dl=(-9-6*(1+u*u)/(v*v))/sq(t.width);
        j.f+=c;
        j.slope+=l*c+k*sn;
        j.second+=(l*l+dl-k*k)*c+2*l*k*sn;
    }
    return j;
}
inline std::optional<Encounter> downstream(const std::vector<Packet>& packets,Id group,R now) {
    V momentum;
    const Packet* first=nullptr;
    for(auto& p:packets) if(p.release==group) {
        if(!first) first=&p;
        for(auto& t:p.tones) momentum=momentum+t.momentum;
    }
    if(!first) return {};
    V axis=momentum.norm2()==0?first->dir:momentum.unit();
    V x=first->start+axis*(2*core);
    R distance=sqrt((x-first->start).norm2());
    std::vector<Carrier> waves;
    R bound=0,shortest=first->tones[0].lambda,span=0;
    for(auto& p:packets) if(p.release==group) {
        R g=p.gain(x);
        for(auto& t:p.tones) {
            bound+=t.amp*g;
            shortest=std::min(shortest,t.lambda);
            span=std::max(span,p.width);
            auto same=std::find_if(waves.begin(),waves.end(),[&](const Carrier& v){
                return v.lambda==t.lambda&&v.phase==t.phase&&v.width==p.width;
            });
            if(same==waves.end()) waves.push_back({t.lambda,t.phase,t.amp*g,p.width});
            else same->amp+=t.amp*g;
        }
    }
    if(bound<threshold) return {};
    // Earliest possible arrival using the monotone rising-envelope bound.
    // Only estimate the envelope bracket in binary64. Keep sub-cycle
    // offsets, the clock, phase reduction and extremum checks in R.
    struct Profile { double width,amp; };
    std::vector<Profile> profiles;
    profiles.reserve(waves.size());
    for(auto& t:waves) profiles.push_back({double(t.width),double(t.amp)});
    constexpr uint64_t divisions=uint64_t(1)<<48;
    uint64_t left=0,right=divisions;
    const double duration=double(span),limit=double(threshold)-1e-12;
    while(right-left>1) {
        uint64_t mid=(left+right)/2;
        double time=duration*(double(mid)/divisions),upper=0;
        for(auto& t:profiles) {
            double u=std::max(0.,1.-time/t.width),v=1-u*u;
            upper+=t.amp*v*v*v*std::exp(-4.5*u*u);
        }
        if(upper>=limit) right=mid;
        else left=mid;
    }
    R hi=span*right/divisions;
    auto carrier=std::min_element(waves.begin(),waves.end(),[](auto& a,auto& b){return a.lambda<b.lambda;});
    // First crest/trough at or beyond the bound, then envelope-spaced
    // seeds for detuned parents. Newton steps use exact temporal derivatives.
    R phase=mod1(2*(carrier->phase+(carrier->width-hi)/shortest));
    R next=hi+(phase<0?phase+1:phase)*shortest/2;
    for(int seed=0;seed<=26;++seed) {
        R time;
        if(seed<2) time=next+seed*shortest/2;
        else {
            time=hi+(span-hi)*(seed-2)/24;
            if(shortest<span) time+=mod1(2*(carrier->phase+(carrier->width-time)/shortest))*shortest/2;
        }
        for(int step=0;step<10 && time>0 && time<2*span;++step) {
            auto j=temporal(waves,time);
            if(j.second==0) break;
            R correction=j.slope/j.second;
            if(abs(correction)<std::min(span,shortest)*R("1e-16")) {
                if(abs(j.f)>=threshold && j.f*j.second<0)
                    return Encounter{group,now+distance+time,x};
                break;
            }
            if(abs(correction)>std::min(span,shortest)/3) break;
            time-=correction;
        }
    }
    return {};
}
} // namespace wave
