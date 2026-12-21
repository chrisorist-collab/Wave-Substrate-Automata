#pragma once
#include "field.hpp"
#include <optional>

namespace wave {
class World {
    Id serial=0;
    enum Kind { Hit, Expire, Probe, Nucleate, Horizon };
    struct Event {
        R at;
        Kind kind;
        int i=-1,j=-1;
        Peak peak{};
    };
    std::optional<Event> prediction;
    static Box bounds(const Packet& p,R at) { return Box::ball(p.start,p.radius(at)); }

    Event next(R end) const {
        Event e{end,Horizon};
        auto offer=[&](R at,Kind k,int i,int j=-1) {
            if(at>=now && (at<e.at||(at==e.at&&k<e.kind))) e={at,k,i,j};
        };
        std::vector<Box> points,swept;
        for(auto& c:cells) points.push_back(Box::ball(c.x,0));
        BVH tree(points);
        for(int i=0;i<int(active.size());++i) {
            auto& p=active[i];
            offer(std::max(now,p.expiry()),Expire,i);
            Box b=bounds(p,end);
            swept.push_back(b);
            tree.each(b,[&](int j){
                const auto& c=cells[j];
                // Exactly one incident leading edge per packet/point pair.
                // A point created inside a passing tail cannot catch it.
                R arrival=p.born+sqrt((p.start-c.x).norm2());
                if(arrival<now || (arrival==c.parents.front().frozen && p.id<c.id)) return;
                if(c.external(p)) offer(arrival,Hit,i,j);
            });
        }
        if(matching()) return e;
        BVH pairs(swept);
        for(int i=0;i<int(active.size());++i) {
            auto& a=active[i];
            pairs.each(swept[i],[&](int j){
                if(j<=i) return;
                auto& b=active[j];
                R d=sqrt((a.start-b.start).norm2());
                if(abs(a.peak(now)-b.peak(now))>=d+a.width+b.width) return;
                R t0=(d+a.born+b.born)/2;
                if(t0>now) { offer(t0,Probe,i,j); return; }
                R B=0;
                for(auto& p:active) {
                    R inner=std::max(R(0),p.radius(now)-2*p.width);
                    B+=p.bound()*length_scale/sqrt(sq(length_scale)+sq(inner));
                }
                if(B<threshold) return;
                offer(now+std::min(a.width,b.width)/6,Probe,i,j);
            });
        }
        return e;
    }
    Peak find_peak(R at) const {
        if(active.size()<2) return {};
        std::vector<Box> boxes;
        for(auto& p:active) boxes.push_back(bounds(p,at));
        BVH tree(boxes);
        Peak best;
        auto attempt=[&](V x) {
            if(best.magnitude>=threshold) return;
            auto jet=sample(active,x,at,1);
            if(jet.count<2) return;
            int sign=jet.value<0?-1:1;
            // At a common launch point the radial norm has a one-sided
            // derivative. A decreasing radial profile is a cusp maximum.
            if(abs(jet.value)>=threshold) {
                bool common=true;
                R slope=0;
                for(auto& p:active) if(p.contains(x,at)) {
                    if((x-p.start).norm2()!=0) {common=false;break;}
                    R u=p.lag(x,at)/p.width;
                    for(auto& t:p.tones) {
                        R q=tau*p.phase(t,x,at);
                        slope+=sign*p.envelope(x,at)*t.amp*((-9*u-6*u/(1-u*u))/p.width*cos(q)-tau/t.lambda*sin(q));
                    }
                }
                if(common && slope<=0) {best={x,abs(jet.value),sign};return;}
            }
            for(int direction:{sign,-sign}) {
                auto q=refine(active,x,at,direction);
                if(q.magnitude>best.magnitude) best=q;
                if(best.magnitude>=threshold) break;
            }
        };
        for(int i=0;i<int(active.size())&&best.magnitude<threshold;++i) {
            auto& a=active[i];
            tree.each(boxes[i],[&](int j){
                if(j<=i||best.magnitude>=threshold) return;
                auto& b=active[j];
                V delta=b.start-a.start;
                R d=sqrt(delta.norm2()),ra=a.peak(at),rb=b.peak(at);
                if(d>=a.radius(at)+b.radius(at)||abs(ra-rb)>=d+a.width+b.width) return;
                V axis=d==0?a.dir:delta*(1/d);
                R r=std::max(R(0),d==0?(ra+rb)/2:(d+ra-rb)/2);
                V seed=a.start+axis*r;
                if(d>0 && ra>0 && rb>0 && abs(ra-rb)<d && d<ra+rb) {
                    R along=(ra*ra-rb*rb+d*d)/(2*d);
                    V side=a.dir-axis*a.dir.dot(axis);
                    if(side.norm2()<R("1e-60")) {
                        V basis=abs(axis.x)<R(0.8)?V{1,0,0}:V{0,1,0};
                        side=basis-axis*basis.dot(axis);
                    }
                    seed=a.start+axis*along+side.unit()*sqrt(std::max(R(0),ra*ra-along*along));
                }
                R upper=0;
                for(auto& p:active) upper+=p.bound()*p.envelope(seed,at);
                if(upper<threshold && d==0 && a.born==b.born && active.size()==2 && ra<=0) return;
                attempt(seed);
                if(best.magnitude>=threshold) return;
                attempt(a.start); attempt(b.start);
                for(auto p:{&a,&b}) {
                    V v=seed-p->start;
                    V n=v.norm2()==0?p->dir:v.unit();
                    for(auto& t:p->tones) for(R target:{R(0),R(0.5)}) {
                        R shift=mod1(target-p->phase(t,seed,at))*t.lambda;
                        if(abs(shift)<p->width) attempt(seed+n*shift);
                        if(best.magnitude>=threshold) return;
                    }
                }
            });
        }
        return best;
    }
    // For two subthreshold source terms F,G, the maximum of |aF+bG| on
    // [0,1]^2 is max(|F|,|G|,|F+G|). Thus a qualifying off-source value
    // requires the same or an earlier crossing at the common launch point.
    Event common_front(Event external) const {
        const auto& a=active[0]; const auto& b=active[1];
        const auto& ta=a.tones[0]; const auto& tb=b.tones[0];
        R lambda=ta.lambda;
        R shift=mod1(tb.phase-ta.phase+((b.born-a.born)+(b.width-a.width))/lambda);
        R c=cos(tau*shift),sn=sin(tau*shift);
        R first=std::max(now,std::max(a.born,b.born));
        R last=std::min(external.at,std::min(a.born+2*a.width,b.born+2*b.width));
        if(last<=first) return external;
        auto amp=[](const Packet& p,R at) {
            R u=(at-p.born)/p.width-1,v=1-u*u;
            if(v<=0) return R(0);
            return p.tones[0].amp*v*v*v*exp(-R(4.5)*u*u);
        };
        auto phase=[&](R at){ return mod1(ta.phase+((a.born-at)+a.width)/lambda); };
        auto evaluate=[&](R at) {
            R theta=tau*phase(at);
            return (amp(a,at)+amp(b,at)*c)*cos(theta)-amp(b,at)*sn*sin(theta);
        };
        auto search=[&](auto&& self,R lo,R hi,int depth)->bool {
            auto range=[&](const Packet& p) {
                R x=amp(p,lo),y=amp(p,hi);
                R max_value=std::max(x,y);
                if(lo<=p.born+p.width && hi>=p.born+p.width) max_value=p.tones[0].amp;
                return std::pair<R,R>{std::min(x,y),max_value};
            };
            auto A=range(a),B=range(b);
            if(A.second+B.second<threshold) return false;
            R bound=0;
            for(R x:{A.first,A.second}) for(R y:{B.first,B.second})
                bound=std::max(bound,x*x+y*y+2*x*y*c);
            if(bound<sq(threshold)) return false;
            R mid=lo+(hi-lo)/2;
            if(hi-lo<lambda/4) {
                R change=A.second-A.first+B.second-B.first+tau*(hi-lo)*(A.second+B.second)/2/lambda;
                if(abs(evaluate(mid))+change<threshold) return false;
            }
            if(depth<31) return self(self,lo,mid,depth+1)||self(self,mid,hi,depth+1);
            R re=amp(a,mid)+amp(b,mid)*c,im=amp(b,mid)*sn;
            R angle=(re==0 && im==0)?R(0):atan2(im,re)/tau;
            R near=mid+mod1(2*(phase(mid)+angle))*lambda/2;
            for(R at:{lo,mid,hi,near}) {
                if(at<lo||at>hi) continue;
                R f=evaluate(at);
                if(abs(f)>=threshold) {
                    external={at,Nucleate,-1,-1,{a.start,abs(f),f<0?-1:1}};
                    return true;
                }
            }
            return false;
        };
        search(search,first,last,0);
        return external;
    }
    bool matching() const {
        if(active.size()!=2) return false;
        auto& a=active[0]; auto& b=active[1];
        return a.tones.size()==1 && b.tones.size()==1 &&
            (a.start-b.start).norm2()==0 && a.bound()<threshold && b.bound()<threshold &&
            a.tones[0].lambda==b.tones[0].lambda;
    }
    Event predict() const {
        R end=now;
        for(auto& p:active) end=std::max(end,p.expiry());
        Event e=next(end);
        if(matching()) return common_front(e);
        if(active.size()<2||e.at==now) return e;
        auto q=find_peak(e.at);
        if(q.magnitude<threshold) return e;
        R lo=now,hi=e.at;
        for(int n=0;n<28;++n) {
            R mid=lo+(hi-lo)/2;
            auto trial=find_peak(mid);
            if(trial.magnitude>=threshold) { hi=mid; q=trial; }
            else lo=mid;
        }
        if(hi<e.at||e.kind==Probe) return {hi,Nucleate,-1,-1,q};
        return e;
    }
    void collapse(Peak q) {
        Cell c{++serial,q.x,q.sign,q.magnitude*q.sign,{}};
        std::erase_if(active,[&](const Packet& p) {
            if(!p.contains(q.x,now)) return false;
            c.parents.push_back({p,now});
            return true;
        });
        if(c.parents.size()<2) throw std::logic_error("Collapse requires distinct packets");
        cells.push_back(std::move(c)); ++formed;
    }
    void stimulate(int i,int j) {
        auto& p=active[i];
        auto& c=cells[j];
        Packet out{++serial,c.x,p.dir,now,p.width,{}};
        V net;
        R screen=c.field({});
        R shift=screen/(8*(1+abs(screen)));
        auto transport=[&](const Packet& a,R extra) {
            for(auto t:a.tones) {
                net=net+t.momentum;
                t.phase=mod1(t.phase+extra);
                t.amp*=a.gain(c.x);
                out.tones.push_back(t);
            }
        };
        transport(p,shift);
        for(auto& parent:c.parents) transport(parent.packet,0);
        if(net.norm2()>0) out.dir=net.unit();
        active[i]=std::move(out);
        cells.erase(cells.begin()+j);
        ++released;
    }
public:
    R now{};
    std::vector<Packet> active;
    std::vector<Cell> cells;
    Id formed=0,released=0,culled=0;
    struct Metric { R field,curvature,stretch; };
    Metric metric(V x) const {
        R f=sample(active,x,now,1).value;
        for(auto& c:cells) f+=c.field(x-c.x);
        R k=f/(threshold+abs(f));
        return {f,k,1+k/4};
    }
    void inject(R lambda,V dir,R phase=0,V origin={},R width=half_width,R amp=1) {
        if(lambda<=0||width<=0||amp<=0) throw std::invalid_argument("Nonpositive source parameter");
        dir=dir.unit();
        Id id=++serial;
        active.push_back({id,origin,dir,now,width,{{lambda,amp,mod1(phase),dir*(h/lambda),id}}});
        settle();
    }
    void settle() {
        prediction.reset();
        for(;;) {
            Event e=next(now);
            if(e.kind==Hit) { stimulate(e.i,e.j); continue; }
            if(e.kind==Expire) { active.erase(active.begin()+e.i); ++culled; continue; }
            auto q=find_peak(now);
            if(q.magnitude<threshold) return;
            collapse(q);
        }
    }
    void advance(R travel) {
        if(travel<0) throw std::invalid_argument("Negative travel");
        R end=now+travel;
        while(now<end && !active.empty()) {
            if(!prediction) prediction=predict();
            if(prediction->at>end) break;
            Event e=*prediction;
            prediction.reset();
            now=e.at;
            if(e.kind==Probe) continue;
            if(e.kind==Hit) stimulate(e.i,e.j);
            if(e.kind==Expire) { active.erase(active.begin()+e.i); ++culled; }
            if(e.kind==Nucleate) collapse(e.peak);
            settle();
        }
        now=end;
    }
};
} // namespace wave
