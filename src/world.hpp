#pragma once
#include "field.hpp"
#include <optional>
#include <cmath>
#include <limits>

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

    static bool same_point(const V& a,const V& b) {
        return a.x==b.x && a.y==b.y && a.z==b.z;
    }
    // Shells sharing a launch point share the same retarded time s-r.
    // Half-open emission intervals cannot start overlapping as they age.
    bool separated() const {
        if(active.size()<2) return true;
        R until=active.front().born;
        for(auto& p:active) {
            if(!same_point(p.start,active.front().start)||p.born<until) return false;
            until=p.born+2*p.width;
        }
        return true;
    }
    bool coherent_burst() const {
        if(active.size()<2) return false;
        auto& a=active.front();
        for(auto& p:active) {
            if(p.tones.size()!=1 || !same_point(p.start,a.start) ||
               p.width!=a.width || p.born!=a.born ||
               p.tones[0].lambda!=a.tones[0].lambda ||
               p.tones[0].phase!=a.tones[0].phase) return false;
        }
        return true;
    }
    // Bound the sum of envelopes in common retarded time. Split only at
    // actual support events and refine ambiguous intervals analytically.
    // This is independent of carrier frequency, detector and frame rate.
    bool below_threshold() const {
        if(active.size()<2) return true;
        R sum=0;
        for(auto& p:active) sum+=p.bound();
        if(sum<threshold) return true;
        if(active.size()<3) return false;
        const auto& base=active.front();
        struct Envelope { double peak,width,amp; };
        std::vector<Envelope> profiles;
        std::vector<double> cuts;
        profiles.reserve(active.size());
        cuts.reserve(3*active.size());
        double max_scale=0, min_width=std::numeric_limits<double>::max();
        for(auto& p:active) {
            if(!same_point(p.start,base.start)) return false;
            double t=double(p.born-base.born),w=double(p.width),a=double(p.bound());
            if(!(w>0) || !std::isfinite(t+2*w+a)) return false;
            max_scale=std::max(max_scale,std::abs(t)+2*w);
            min_width=std::min(min_width,w);
            profiles.push_back({t+w,w,a});
            cuts.insert(cuts.end(),{t,t+w,t+2*w});
        }
        // The absolute derivative of the window is below 4 in u.
        // Budget for endpoint conversion, arithmetic and accumulation.
        double guard=1e-13*double(sum)*(max_scale/min_width+profiles.size());
        if(!(guard<0.01)) return false;
        double limit=double(threshold)-guard;
        std::sort(cuts.begin(),cuts.end());
        auto end=std::unique(cuts.begin(),cuts.end());
        auto bound=[&](auto&& self,double lo,double hi,int depth)->bool {
            double left=0,right=0,ceiling=0,error=0;
            for(auto& p:profiles) {
                if(p.peak+p.width<=lo || p.peak-p.width>=hi) continue;
                auto value=[&](double x) {
                    double u=(x-p.peak)/p.width,v=1.-u*u;
                    return v<=0?0.:p.amp*v*v*v*std::exp(-4.5*u*u);
                };
                double a=value(lo),b=value(hi);
                left+=a; right+=b;
                if(std::max(left,right)>=limit) return false;
                ceiling+=std::max(a,b);
                double span=(hi-lo)/p.width;
                // |W''| < 24, hence linear interpolation error <= 3 span².
                error+=3*p.amp*span*span;
            }
            if(std::min(ceiling,std::max(left,right)+error)<limit) return true;
            if(depth==0) return false;
            double mid=lo+(hi-lo)*.5;
            return self(self,lo,mid,depth-1)&&self(self,mid,hi,depth-1);
        };
        for(auto i=cuts.begin()+1;i<end;++i)
            if(!bound(bound,i[-1],*i,9)) return false;
        return true;
    }
    Event next(R end,bool contacts_only=false) const {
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
            if(cells.empty() && contacts_only) continue;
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
        if(contacts_only || end==now) return e;
        R B=0;
        for(auto& p:active) {
            R inner=std::max(R(0),p.radius(now)-2*p.width);
            B+=p.bound()*length_scale/sqrt(sq(length_scale)+sq(inner));
        }
        if(B<threshold) return e;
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
                offer(now+std::min(a.width,b.width)/6,Probe,i,j);
            });
        }
        return e;
    }
    Peak find_peak(R at) const {
        if(active.size()<2) return {};
        // While a wave's peak has not yet left its source, the value
        // there bounds its envelope everywhere. Reject once per event.
        double ceiling=0.;
        for(auto& p:active) {
            double u=std::max(0.,double(-p.peak(at)/p.width));
            double v=std::max(0.,1.-u*u);
            ceiling+=double(p.bound())*v*v*v*std::exp(-4.5*u*u);
            if(ceiling>=double(threshold)) break;
        }
        if(ceiling+1.e-12*active.size()<double(threshold)) return {};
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
                if(d==0 && a.born==b.born && active.size()==2 && ra<=0 &&
                   a.bound()*a.envelope(seed,at)+b.bound()*b.envelope(seed,at)<threshold) return;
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
    Event common_front(Event external,R combined=0) const {
        const auto& a=active[0]; const auto& b=active[1];
        const auto& ta=a.tones[0]; const auto& tb=b.tones[0];
        R lambda=ta.lambda;
        R shift=mod1(tb.phase-ta.phase+((b.born-a.born)+(b.width-a.width))/lambda);
        R c=cos(tau*shift),sn=sin(tau*shift);
        R first=std::max(now,std::max(a.born,b.born));
        R last=std::min(external.at,std::min(a.born+2*a.width,b.born+2*b.width));
        if(last<=first) return external;
        // Combine identical carriers for prediction only. Actual parent
        // packets stay intact, including all separate momentum records.
        auto amp=[&](const Packet& p,R at) {
            R u=(at-p.born)/p.width-1,v=1-u*u;
            if(v<=0) return R(0);
            R weight=combined!=0?combined/2:p.tones[0].amp;
            return weight*v*v*v*exp(-R(4.5)*u*u);
        };
        auto phase=[&](R at){ return mod1(ta.phase+((a.born-at)+a.width)/lambda); };
        auto evaluate=[&](R at) {
            R theta=tau*phase(at);
            return (amp(a,at)+amp(b,at)*c)*cos(theta)-amp(b,at)*sn*sin(theta);
        };
        // Keep absolute phases and times in R. The normalized support
        // and trigonometric bounds only prune intervals far from threshold.
        // Re-evaluate qualifying leaves at full native precision.
        auto estimate=[&](const Packet& p,R at) {
            double u=double((at-p.born)/p.width-1),v=1-u*u;
            double a=combined!=0?double(combined)*.5:double(p.tones[0].amp);
            return v<=0?0.:a*v*v*v*std::exp(-4.5*u*u);
        };
        const double cosine=double(c),sine=double(sn),turn=double(tau);
        const double limit=double(threshold)-1e-12*(1+double(combined));
        auto search=[&](auto&& self,R lo,R hi,int depth)->bool {
            auto range=[&](const Packet& p) {
                double x=estimate(p,lo),y=estimate(p,hi);
                double m=std::max(x,y);
                if(lo<=p.born+p.width && hi>=p.born+p.width)
                    m=combined!=0?double(combined)*.5:double(p.tones[0].amp);
                return std::pair<double,double>{std::min(x,y),m};
            };
            auto A=range(a),B=combined!=0?A:range(b);
            if(A.second+B.second<limit) return false;
            double bound=0;
            for(double x:{A.first,A.second}) for(double y:{B.first,B.second})
                bound=std::max(bound,x*x+y*y+2*x*y*cosine);
            if(bound<limit*limit) return false;
            R mid=lo+(hi-lo)/2;
            if(hi-lo<lambda/4) {
                double change=A.second-A.first+B.second-B.first+
                    turn*double((hi-lo)/lambda)*(A.second+B.second)/2;
                double theta=turn*double(phase(mid));
                double value=estimate(a,mid)*std::cos(theta)+
                    estimate(b,mid)*(cosine*std::cos(theta)-sine*std::sin(theta));
                if(std::abs(value)+change<limit) return false;
            }
            if(depth<31) return self(self,lo,mid,depth+1)||self(self,mid,hi,depth+1);
            double re=estimate(a,mid)+estimate(b,mid)*cosine,im=estimate(b,mid)*sine;
            R angle=std::atan2(im,re)/turn;
            R near=mid+mod1(2*(phase(mid)+angle))*lambda/2;
            for(R at:{lo,mid,hi,near}) {
                if(at<lo||at>hi) continue;
                double theta=turn*double(phase(at));
                double value=estimate(a,at)*std::cos(theta)+
                    estimate(b,at)*(cosine*std::cos(theta)-sine*std::sin(theta));
                if(std::abs(value)<limit) continue;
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
    // Disconnected retarded-time intervals at a shared origin cannot
    // exchange energy. Solve each overlapping component independently.
    // Contacts and expiry always refer to the original world indices.
    std::optional<Event> independent() const {
        if(active.size()<3) return {};
        std::vector<size_t> boundaries{0};
        R end=active[0].born+2*active[0].width;
        for(size_t i=1;i<active.size();++i) {
            const auto& p=active[i];
            if(!same_point(p.start,active[0].start)||p.born<active[i-1].born) return {};
            if(p.born>=end) boundaries.push_back(i);
            end=std::max(end,p.born+2*p.width);
        }
        if(boundaries.size()==1) return {};
        boundaries.push_back(active.size());
        Event e=next(active.front().expiry(),true);
        for(size_t k=1;k<boundaries.size();++k) {
            size_t i=boundaries[k-1],j=boundaries[k];
            if(j-i<2) continue;
            World group;
            group.now=now;
            group.active.assign(active.begin()+i,active.begin()+j);
            auto local=group.predict();
            if((local.kind==Nucleate||local.kind==Probe) && local.at<e.at) e=local;
        }
        return e;
    }
    Event predict() const {
        bool no_overlap=separated();
        bool burst=!no_overlap && coherent_burst();
        bool pair=!no_overlap && matching();
        bool skip=no_overlap || (!burst && below_threshold());
        R end=active.front().expiry();
        if(!skip && !pair && !burst) {
            if(auto result=independent()) return *result;
            for(auto& p:active) end=std::max(end,p.expiry());
        }
        Event e=next(end,skip||burst||pair);
        if(skip) return e;
        if(burst) {
            R sum=0;
            for(auto& p:active) sum+=p.tones[0].amp;
            return sum<threshold?e:common_front(e,sum);
        }
        if(pair) return common_front(e);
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
        // The newly born shell has exactly zero field now. It can only
        // cause an immediate event if a cell is located at this source.
        prediction.reset();
        for(int j=0;j<int(cells.size());++j) if(same_point(origin,cells[j].x)) {
            stimulate(int(active.size())-1,j);
            settle();
            break;
        }
    }
    void settle() {
        prediction.reset();
        for(;;) {
            Event e=next(now);
            if(e.kind==Hit) { stimulate(e.i,e.j); continue; }
            if(e.kind==Expire) { active.erase(active.begin()+e.i); ++culled; continue; }
            if(separated() || below_threshold()) return;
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
