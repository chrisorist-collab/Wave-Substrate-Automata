#pragma once
#include <boost/multiprecision/cpp_bin_float.hpp>
#include <boost/multiprecision/cpp_int.hpp>
#include <boost/math/constants/constants.hpp>
#include <algorithm>
#include <vector>
#include <numeric>
#include <stdexcept>

namespace wave {
using R = boost::multiprecision::number<boost::multiprecision::cpp_bin_float<155>>;
using Id = uint64_t;
inline const R tau = boost::math::constants::two_pi<R>();
inline const R h("6.62607015e-34"), threshold("1.30"), length_scale("0.42"), core("0.035");
inline const R density_floor("1e-5"), half_width("0.14");
inline R mod1(R x) { return x - floor(x + R(0.5)); }
inline R sq(R x) { return x*x; }
// 20.65 mm detector half-diagonal and up to 17.5 mm path delay per core.
inline R sensor_margin(size_t cells) {
    static const R sensor("0.021"),lens("0.018");
    return sensor+lens*cells;
}

// Exact additive accounting in binary model-energy units. Even the square
// of a binary64 subnormal fits. Field evaluation remains high precision.
using Energy=boost::multiprecision::cpp_int;
inline Energy units(R x) { return ldexp(x,2200).convert_to<Energy>(); }
inline R amount(const Energy& x) { return ldexp(R(x),-2200); }
inline const R light_speed(299792458);
inline constexpr unsigned cascade_persistence=1000;
inline const R legacy_recoil_coupling=R(1)/8;
inline const R reference_work=2*(1-R(1)/512); // two standard packets
inline const R reference_amplitude("0.55"), reference_wavelength("550e-9");

struct V {
    R x{}, y{}, z{};
    R& operator[](int i) { return i==0?x:(i==1?y:z); }
    const R& operator[](int i) const { return i==0?x:(i==1?y:z); }
    V operator+(const V& b) const { return {x+b.x,y+b.y,z+b.z}; }
    V operator-(const V& b) const { return {x-b.x,y-b.y,z-b.z}; }
    V operator*(R s) const { return {x*s,y*s,z*s}; }
    R dot(const V& b) const { return x*b.x+y*b.y+z*b.z; }
    R norm2() const { return dot(*this); }
    V unit() const {
        auto n=sqrt(norm2());
        if(n==0) throw std::invalid_argument("Zero ray direction");
        return *this*(1/n);
    }
};
struct Tone {
    R lambda, amp, phase; // metres, field units, cycles at envelope maximum
    V momentum;
    Id source;
};
struct Packet {
    Id id;
    V start, dir;
    R born, width;
    std::vector<Tone> tones;
    Energy energy{};
    Id release=0; // shared release event, never a replacement for packet identity
    Id emitter=0; // nonzero only for a spherical metric recoil
    bool eligible(V x) const {
        return !release || (x-start).norm2()>=4*sq(core)*(1-R("1e-110"));
    }
    R radius(R s) const { return s-born; } // leading edge
    R peak(R s) const { return radius(s)-width; }
    R lag(V x,R s) const { return sqrt((x-start).norm2())-peak(s); }
    bool contains(V x,R s) const { return abs(lag(x,s))<width; }
    R bound() const { R a=0; for(auto& t:tones) a+=abs(t.amp); return a; }
    R expiry() const {
        static const R reach=length_scale/sqrt(density_floor);
        return born+2*width+reach*bound();
    }
    R phase(const Tone& t,V x,R s) const {
        return mod1(t.phase+lag(x,s)/t.lambda);
    }
    R gain(V x) const {
        V d=x-start;
        R angular=emitter?R(0):3*sq(sqrt(d.norm2())-dir.dot(d));
        return length_scale/sqrt(sq(length_scale)+d.norm2()+angular);
    }
    R envelope(V x,R s) const {
        R u=lag(x,s)/width,v=1-u*u;
        if(v<=0) return 0;
        return gain(x)*v*v*v*exp(-R(4.5)*u*u);
    }
};
struct Parent {
    Packet packet;
    R frozen;
    Energy retained{};
    R volume{},compression{},amplitude_scale{1};
    // Inverse volume-coordinate map from the singularity core to the
    // original finite shell. Its volume Jacobian is Veff/Vcore.
    V expand(V offset) const {
        auto& p=packet;
        R r=sqrt(offset.norm2());
        if(r==0) return p.start;
        R outer=std::max(p.radius(frozen),2*p.width);
        R inner=outer-2*p.width;
        R u=r/core;
        R original=cbrt(inner*inner*inner+u*u*u*(3*volume/(2*tau)));
        return p.start+offset*(original/r);
    }
};
struct Cell {
    Id id;
    V x;
    int sign;
    R peak;
    std::vector<Parent> parents;
    Energy stored{};
    R action{};
    R field(V offset) const {
        R u=1-offset.norm2()/sq(core);
        if(u<=0) return 0;
        R f=0;
        for(auto& parent:parents) {
            auto& p=parent.packet;
            R s=parent.frozen;
            V y=offset.norm2()==0?x:parent.expand(offset);
            for(auto& t:p.tones) f+=parent.amplitude_scale*p.envelope(y,s)*t.amp*cos(tau*p.phase(t,y,s));
        }
        return u*u*u*f;
    }
    bool external(const Packet& p) const {
        if(p.emitter==id) return false;
        for(auto& parent:parents) for(auto& stored:parent.packet.tones)
            for(auto& arriving:p.tones) if(stored.source==arriving.source) return false;
        return true;
    }
};
struct Box {
    V lo,hi;
    static Box ball(V x,R r) { V d{r,r,r}; return {x-d,x+d}; }
    void add(const Box& b) {
        for(int i=0;i<3;++i) {
            lo[i]=std::min(lo[i],b.lo[i]); hi[i]=std::max(hi[i],b.hi[i]);
        }
    }
    bool meets(const Box& b) const {
        for(int i=0;i<3;++i) if(lo[i]>b.hi[i]||hi[i]<b.lo[i]) return false;
        return true;
    }
};
// Leaves index dynamic objects, never samples of space. Rebuilt on topology changes.
class BVH {
    struct Node { Box box; int left=-1,right=-1,leaf=-1; };
    std::vector<Node> nodes;
    int build(const std::vector<Box>& b,std::vector<int>& order,int l,int r) {
        int k=int(nodes.size());
        Box a=b[order[l]];
        for(int i=l+1;i<r;++i) a.add(b[order[i]]);
        nodes.push_back({a});
        if(r-l==1) { nodes[k].leaf=order[l]; return k; }
        V span=a.hi-a.lo;
        int axis=span.x>span.y?0:1;
        if(span.z>span[axis]) axis=2;
        int m=(l+r)/2;
        std::nth_element(order.begin()+l,order.begin()+m,order.begin()+r,[&](int i,int j){
            return b[i].lo[axis]+b[i].hi[axis]<b[j].lo[axis]+b[j].hi[axis];
        });
        int left=build(b,order,l,m),right=build(b,order,m,r);
        nodes[k].left=left; nodes[k].right=right;
        return k;
    }
public:
    explicit BVH(const std::vector<Box>& b) {
        if(!b.empty()) nodes.reserve(2*b.size()-1);
        std::vector<int> order(b.size());
        std::iota(order.begin(),order.end(),0);
        if(!b.empty()) build(b,order,0,int(b.size()));
    }
    template<class F> void each(const Box& b,F f,int k=0) const {
        if(nodes.empty()||!nodes[k].box.meets(b)) return;
        const auto& n=nodes[k];
        if(n.leaf>=0) f(n.leaf);
        else { each(b,f,n.left); each(b,f,n.right); }
    }
};

// Value-only queries need neither derivatives nor a second range reduction.
inline R field_value(const std::vector<Packet>& packets,const V& x,const R& s) {
    R value=0;
    for(const auto& p:packets) {
        V d=x-p.start;
        R r=sqrt(d.norm2()),lag=r-p.peak(s);
        if(abs(lag)>=p.width) continue;
        R u=lag/p.width,v=1-u*u;
        R angular=p.emitter?R(0):3*sq(r-p.dir.dot(d));
        R gain=length_scale/sqrt(sq(length_scale)+r*r+angular);
        R w=gain*v*v*v*exp(-R(4.5)*u*u);
        for(const auto& t:p.tones) value+=w*t.amp*cos(tau*mod1(t.phase+lag/t.lambda));
    }
    return value;
}

// Signed gradient and negative Hessian. LDL^T also tests strict curvature.
struct Jet {
    R value{};
    V g;
    R neg[3][3]{};
    R scale{};
    int count=0;
    bool newton(V& step) const {
        R d=neg[0][0];
        if(d<=0) return false;
        R l=neg[1][0]/d,m=neg[2][0]/d;
        R e=neg[1][1]-l*l*d;
        if(e<=0) return false;
        R n=(neg[2][1]-m*l*d)/e;
        R f=neg[2][2]-m*m*d-n*n*e;
        if(f<=0) return false;
        R b=g.y-l*g.x;
        step.z=(g.z-m*g.x-n*b)/f;
        step.y=b/e-n*step.z;
        step.x=g.x/d-l*step.y-m*step.z;
        return true;
    }
};
// Radial carrier and Gaussian derivatives, multiplied by directional spreading.
// Count distinct packets, never tones of the same released bundle.
inline Jet sample(const std::vector<Packet>& packets,V x,R s,int sign,bool estimate=false) {
    Jet j;
    for(auto& p:packets) {
        V d=x-p.start;
        R r=sqrt(d.norm2()), lag=r-p.peak(s),u=lag/p.width,v=1-u*u;
        if(v<=0) continue;
        ++j.count;
        V radial=r==0?p.dir:d*(1/r);
        R b=r-p.dir.dot(d),D=sq(length_scale)+r*r+3*b*b;
        V db=radial-p.dir, gD=d*2+db*(6*b);
        R gain=length_scale/sqrt(D);
        V dg=gD*(-gain/(2*D));
        R exponent=-R(4.5)*u*u;
        R w=v*v*v*(estimate?R(std::exp(double(exponent))):exp(exponent));
        R l=(-9*u-6*u/v)/p.width;
        R dl=(-9-6*(1+u*u)/(v*v))/sq(p.width);
        R F=0,Fr=0,Frr=0;
        for(auto& t:p.tones) {
            R k=tau/t.lambda,phi=tau*mod1(t.phase+lag/t.lambda);
            R a=sign*w*t.amp;
            R c=a*(estimate?R(std::cos(double(phi))):cos(phi));
            R sn=a*(estimate?R(std::sin(double(phi))):sin(phi));
            F+=c;
            Fr+=l*c-k*sn;
            Frr+=(l*l+dl-k*k)*c-2*l*k*sn;
            j.scale+=abs(a)*gain*(k*k+40/sq(p.width)+l*l);
        }
        j.value+=gain*F;
        j.g=j.g+radial*(gain*Fr)+dg*F;
        for(int i=0;i<3;++i) for(int k=0;k<=i;++k) {
            R eye=i==k?1:0;
            R hr=r==0?R(0):(eye-radial[i]*radial[k])/r;
            R hD=2*eye+6*(db[i]*db[k]+b*hr);
            R hg=gain*(3*gD[i]*gD[k]/(4*D*D)-hD/(2*D));
            j.neg[i][k]-=gain*(Frr*radial[i]*radial[k]+Fr*hr)
                +Fr*(dg[i]*radial[k]+dg[k]*radial[i])+F*hg;
        }
    }
    return j;
}
struct Peak { V x; R magnitude{}; int sign=1; };
inline Peak refine(const std::vector<Packet>& packets,V x,R s,int sign) {
    bool estimate=true;
    Jet j=sample(packets,x,s,sign,estimate);
    for(int it=0;it<22 && j.count>=2;++it) {
        V dx;
        bool definite=j.newton(dx);
        if(!definite) dx=j.g*(1/j.scale);
        // Reduced-angle estimates only steer the search. Rebuild the full
        // jet before certification or any precision-limited line search.
        if(estimate && definite && dx.norm2()*j.scale<R("1e-12")) {
            estimate=false;
            j=sample(packets,x,s,sign);
            continue;
        }
        // Test in both envelope and phase units, even on microscopic carriers.
        if(definite && dx.norm2()<R("1e-30") && dx.norm2()*j.scale<R("1e-24"))
            return {x,j.value,sign};
        if(dx.norm2()==0) break;
        bool accepted=false;
        for(int back=0;back<12;++back) {
            Jet next=sample(packets,x+dx,s,sign,estimate);
            if(next.value>j.value) { x=x+dx; j=next; accepted=true; break; }
            dx=dx*R(0.5);
        }
        if(!accepted && estimate) {
            estimate=false;
            j=sample(packets,x,s,sign);
        } else if(!accepted) break;
    }
    return {};
}
} // namespace wave
