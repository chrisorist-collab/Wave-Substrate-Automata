#pragma once
#include <boost/multiprecision/cpp_bin_float.hpp>
#include <boost/math/constants/constants.hpp>
#include <algorithm>
#include <vector>
#include <numeric>
#include <stdexcept>

namespace wave {
using R = boost::multiprecision::number<boost::multiprecision::cpp_bin_float<155>>;
using Id = uint64_t;
inline const R tau = boost::math::constants::two_pi<R>();
inline const R h("6.62607015e-34"), threshold("1.30"), spread("0.16"), core("0.035");
inline const R density_floor("1e-5"), clearance("0.22");
inline R mod1(R x) { return x - floor(x + R(0.5)); }
inline R sq(R x) { return x*x; }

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
    R lambda, amp, phase; // metres, field units, cycles at packet centre
    V momentum;
    Id source;
};
struct Packet {
    Id id;
    V start, dir;
    R born, ready, width;
    std::vector<Tone> tones;
    V center(R s) const { return start+dir*(s-born); }
    R radius(R s) const { return width+spread*(s-born); }
    R gain(R s) const { R u=width/radius(s); return u*sqrt(u); }
    R bound() const { R a=0; for(auto& t:tones) a+=abs(t.amp); return a; }
    R expiry() const {
        return born+width*(cbrt(sq(bound())/density_floor)-1)/spread;
    }
    R phase(const Tone& t,V x,R s) const {
        return mod1(t.phase+dir.dot(x-center(s))/t.lambda);
    }
};
struct Parent {
    Packet packet;
    R frozen;
};
struct Cell {
    Id id;
    V x;
    int sign;
    R peak;
    std::vector<Parent> parents;
    // Pull the original waveform back to a smaller ball about the extremum.
    R field(V offset) const {
        R u=1-offset.norm2()/sq(core);
        if(u<=0) return 0;
        R f=0;
        for(auto& [p,s]:parents) {
            V y=x+offset*(p.radius(s)/core);
            R a=1-(y-p.center(s)).norm2()/sq(p.radius(s));
            if(a<=0) continue;
            for(auto& t:p.tones) f+=a*a*a*p.gain(s)*t.amp*cos(tau*p.phase(t,y,s));
        }
        return u*u*u*f;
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
inline Jet sample(const std::vector<Packet>& packets,V x,R s,int sign,bool eligible_only=true) {
    Jet j;
    for(auto& p:packets) {
        if(eligible_only && p.ready>s) continue;
        V d=x-p.center(s);
        R inv=1/sq(p.radius(s)),u=1-d.norm2()*inv;
        if(u<=0) continue;
        R a=p.gain(s)*sign,w=u*u*u;
        V dw=d*(-6*u*u*inv);
        for(auto& t:p.tones) {
            ++j.count;
            R phi=tau*p.phase(t,x,s),c=a*t.amp*cos(phi),b=a*t.amp*sin(phi);
            V k=p.dir*(tau/t.lambda);
            j.value+=w*c;
            j.g=j.g+dw*c-k*(w*b);
            j.scale+=abs(a*t.amp)*(w*k.norm2()+12*inv);
            for(int i=0;i<3;++i) for(int q=0;q<=i;++q) {
                R dd=24*u*d[i]*d[q]*inv*inv-(i==q?6*u*u*inv:R(0));
                j.neg[i][q]+=c*(w*k[i]*k[q]-dd)+b*(dw[i]*k[q]+k[i]*dw[q]);
            }
        }
    }
    return j;
}
struct Peak { V x; R magnitude{}; int sign=1; };
inline Peak refine(const std::vector<Packet>& packets,V x,R s,int sign) {
    Jet j=sample(packets,x,s,sign);
    for(int it=0;it<22 && j.count>=2;++it) {
        V dx;
        bool definite=j.newton(dx);
        if(!definite) dx=j.g*(1/j.scale);
        // Test in both envelope and phase units, even on microscopic carriers.
        if(definite && dx.norm2()<R("1e-30") && dx.norm2()*j.scale<R("1e-24"))
            return {x,j.value,sign};
        if(dx.norm2()==0) break;
        bool accepted=false;
        for(int back=0;back<12;++back) {
            Jet next=sample(packets,x+dx,s,sign);
            if(next.value>j.value) { x=x+dx; j=next; accepted=true; break; }
            dx=dx*R(0.5);
        }
        if(!accepted) break;
    }
    return {};
}
} // namespace wave
