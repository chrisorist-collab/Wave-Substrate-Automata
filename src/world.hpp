#pragma once
#include "recoil.hpp"
#include "pair_search.hpp"
#include <optional>
#include <cmath>
#include <limits>

namespace wave {
class World {
    Id serial=0;
    enum Kind { Hit, MetricHit, Expire, MetricExpire, Downstream, Probe, Nucleate, Horizon };
    std::vector<Encounter> encounters;
    bool one_release() const {
        return !active.empty() && active[0].release &&
            std::all_of(active.begin(),active.end(),[&](auto& p){return p.release==active[0].release;});
    }
    static bool is_released(const Packet& p) { return p.release!=0; }
    struct Event {
        R at;
        Kind kind;
        int i=-1,j=-1;
        Peak peak{};
    };
    std::optional<Event> prediction;
    // Conservative next time any complete trailing edge can clear the
    // current detector and all point targets. Never use the detector band.
    std::optional<R> next_retirement;
    V retirement_eye;
    void invalidate() {
        prediction.reset();
        next_retirement.reset();
    }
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
        for(int k=0;k<int(encounters.size());++k) offer(encounters[k].at,Downstream,k);
        const bool need_pairs=!contacts_only && end!=now;
        std::vector<Box> points,swept;
        points.reserve(cells.size());
        if(need_pairs) swept.reserve(active.size());
        for(auto& c:cells) points.push_back(Box::ball(c.x,0));
        BVH tree(points);
        for(int i=0;i<int(recoils.size());++i) {
            auto& p=recoils[i];
            offer(std::max(now,p.expiry()),MetricExpire,i);
            if(cells.empty()) continue;
            tree.each(bounds(p,end),[&](int j){
                auto& c=cells[j];
                if(!c.external(p)) return;
                R at=p.born+sqrt((p.start-c.x).norm2());
                if(at==c.parents.front().frozen && p.id<c.id) return;
                offer(at,MetricHit,i,j);
            });
        }
        for(int i=0;i<int(active.size());++i) {
            auto& p=active[i];
            offer(std::max(now,p.expiry()),Expire,i);
            if(cells.empty() && !need_pairs) continue;
            Box b=bounds(p,end);
            if(need_pairs) swept.push_back(b);
            tree.each(b,[&](int j){
                const auto& c=cells[j];
                // Exactly one incident leading edge per packet/point pair.
                // A point created inside a passing tail cannot catch it.
                R arrival=p.born+sqrt((p.start-c.x).norm2());
                if(arrival<now || (arrival==c.parents.front().frozen && p.id<c.id)) return;
                if(c.external(p)) offer(arrival,Hit,i,j);
            });
        }
        if(!need_pairs) return e;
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
                if(a.release && a.release==b.release) return;
                R d=sqrt((a.start-b.start).norm2());
                if(abs(a.peak(now)-b.peak(now))>=d+a.width+b.width) return;
                R t0=(d+a.born+b.born)/2;
                if(t0>now) { offer(t0,Probe,i,j); return; }
                offer(now+std::min(a.width,b.width)/6,Probe,i,j);
            });
        }
        return e;
    }
    // Bound two overlapping wavefronts in their continuous distance
    // coordinates. The triangle inequality and law of cosines bound each
    // directional gain without evaluating a single carrier cycle.
    bool pair_below(R at) const {
        const auto& a=active[0]; const auto& b=active[1];
        V baseline=b.start-a.start;
        R separation=sqrt(baseline.norm2());
        double d=double(separation);
        if(!(d>1e-5 && d<1e4)) return false;
        struct Shell { double peak,width,amplitude,axis; };
        auto shell=[&](const Packet& p,int sense) {
            return Shell{double(p.peak(at)),double(p.width),double(p.bound()),
                         double(sense*p.dir.dot(baseline)/separation)};
        };
        auto A=shell(a,1),B=shell(b,-1);
        if(std::min(A.width,B.width)<1e-6 || std::max(A.peak,B.peak)>1000.) return false;
        auto upper=[&](const Shell& s,double lo,double hi,double other_lo,double other_hi){
            double u=(std::clamp(s.peak,lo,hi)-s.peak)/s.width;
            double v=std::max(0.,1-u*u);
            double x0=(d*d+lo*lo-other_hi*other_hi)/(2*d);
            double x1=(d*d+hi*hi-other_lo*other_lo)/(2*d);
            double x=std::clamp(0.,x0,x1);
            double side=std::sqrt(std::max(0.,hi*hi-x*x));
            double projection=std::max(x0*s.axis,x1*s.axis)+side*std::sqrt(std::max(0.,1-s.axis*s.axis));
            double back=std::max(0.,lo-projection);
            return s.amplitude*v*v*v*std::exp(-4.5*u*u)*0.42/std::sqrt(0.42*0.42+lo*lo+3*back*back);
        };
        auto reject=[&](auto&& self,double l,double h,double m,double n,int depth)->bool {
            if(h+n<d-1e-11||l>n+d+1e-11||m>h+d+1e-11) return true;
            if(upper(A,l,h,m,n)+upper(B,m,n,l,h)<double(threshold)-1e-6) return true;
            if(depth==0) return false;
            if(h-l>=n-m) {
                double mid=(h+l)/2;
                return self(self,l,mid,m,n,depth-1)&&self(self,mid,h,m,n,depth-1);
            }
            double mid=(m+n)/2;
            return self(self,l,h,m,mid,depth-1)&&self(self,l,h,mid,n,depth-1);
        };
        return reject(reject,std::max(0.,A.peak-A.width),double(a.radius(at)),
                      std::max(0.,B.peak-B.width),double(b.radius(at)),16);
    }
    Peak find_peak(R at) const {
        if(active.size()<2) return {};
        if(active.size()==2 && pair_below(at)) return {};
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
        std::vector<V> attempted;
        auto attempt=[&](V x) {
            if(best.magnitude>=threshold) return;
            for(auto& seed:attempted) if(same_point(seed,x)) return;
            if(attempted.size()<32) attempted.push_back(x);
            for(auto& p:active) if(!p.eligible(x)&&p.contains(x,at)) return;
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
                if(q.magnitude>best.magnitude && std::none_of(active.begin(),active.end(),
                    [&](auto& p){return !p.eligible(q.x)&&p.contains(q.x,at);})) best=q;
                if(best.magnitude>=threshold) break;
            }
        };
        for(int i=0;i<int(active.size())&&best.magnitude<threshold;++i) {
            auto& a=active[i];
            tree.each(boxes[i],[&](int j){
                if(j<=i||best.magnitude>=threshold) return;
                auto& b=active[j];
                if(a.release && a.release==b.release) return;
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
    // Two spherical supports can meet only if their launch-time gap fits
    // the baseline and both leading edges can reach it before either expires.
    // Join ambiguous pairs too. The guard covers conversions and cancellation
    // in these local coordinates. The scheduler still checks all cell hits.
    std::vector<size_t> causal_groups() const {
        const auto n=active.size();
        struct Cone { double x,y,z,birth,width,until; };
        std::vector<Cone> cones;
        cones.reserve(n);
        double scale=1;
        for(auto& p:active) {
            auto x=p.start-active.front().start;
            Cone c{double(x.x),double(x.y),double(x.z),double(p.born-active.front().born),
                   double(p.width),double(p.expiry()-active.front().born)};
            scale=std::max({scale,std::abs(c.x),std::abs(c.y),std::abs(c.z),
                            std::abs(c.birth),c.width,std::abs(c.until)});
            cones.push_back(c);
        }
        if(!(scale<1e140)) return {};
        double guard=scale*1e-12;
        std::vector<size_t> root(n);
        std::iota(root.begin(),root.end(),0);
        auto find=[&](size_t i) {
            while(root[i]!=i) { root[i]=root[root[i]]; i=root[i]; }
            return i;
        };
        size_t groups=n;
        for(size_t i=0;i<n;++i) for(size_t j=i+1;j<n;++j) {
            size_t a=find(i),b=find(j);
            if(a==b) continue;
            auto& p=cones[i]; auto& q=cones[j];
            double gap=std::max(p.birth-q.birth-2*q.width,q.birth-p.birth-2*p.width)-guard;
            double reach=2*std::min(p.until,q.until)-p.birth-q.birth+guard;
            double x=p.x-q.x,y=p.y-q.y,z=p.z-q.z,d2=x*x+y*y+z*z;
            if(reach<0 || d2>reach*reach || (gap>0 && d2<gap*gap)) continue;
            root[b]=a;
            if(--groups==1) return {};
        }
        for(size_t i=0;i<n;++i) root[i]=find(i);
        return root;
    }
    std::optional<Event> spatial_groups() const {
        auto roots=causal_groups();
        if(roots.empty()) return {};
        std::vector<std::vector<size_t>> members(active.size());
        for(size_t i=0;i<roots.size();++i) members[roots[i]].push_back(i);
        Event e=next(active.front().expiry(),true);
        for(auto& ids:members) {
            if(ids.size()<2) continue;
            World group;
            group.now=now;
            group.active.reserve(ids.size());
            for(auto id:ids) group.active.push_back(active[id]);
            auto local=group.predict();
            if((local.kind==Nucleate||local.kind==Probe) && local.at<e.at) e=local;
        }
        return e;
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
            if(!same_point(p.start,active[0].start)||p.born<active[i-1].born) return spatial_groups();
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
        if(active.empty()) return next(recoils.front().expiry(),true);
        bool no_overlap=one_release()||separated();
        bool has_release=std::any_of(active.begin(),active.end(),is_released);
        bool burst=!no_overlap && !has_release && coherent_burst();
        bool pair=!no_overlap && !has_release && matching();
        bool skip=no_overlap || (!burst && below_threshold());
        R end=active.front().expiry();
        if(!skip && !pair && !burst) {
            if(auto result=independent()) return *result;
            for(auto& p:active) end=std::max(end,p.expiry());
        }
        Event e=next(end,skip||burst||pair);
        if(skip || e.at==now) return e;
        if(burst) {
            R sum=0;
            for(auto& p:active) sum+=p.tones[0].amp;
            return sum<threshold?e:common_front(e,sum);
        }
        if(pair) return common_front(e);
        if(active.size()<2 || one_release()) return e;
        if(active.size()==2) {
            if(pair_below(e.at)) return e;
            if(auto proposal=PairSearch::predict(active,now,e.at)) {
                if(proposal->at<e.at || e.kind==Probe)
                    return {proposal->at,Nucleate,-1,-1,proposal->peak};
                return e;
            }
        }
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
    bool allowed(V x) const {
        int count=0;
        for(auto& p:active) if(p.contains(x,now)) {
            if(!p.eligible(x)) return false;
            ++count;
        }
        return count>=2;
    }
    void collapse(Peak q) {
        if(!allowed(q.x)) throw std::logic_error("Invalid collapse support");
        Cell c{++serial,q.x,q.sign,q.magnitude*q.sign,{}};
        std::erase_if(active,[&](const Packet& p) {
            if(!p.contains(q.x,now)) return false;
            c.parents.push_back(compress(p,now));
            return true;
        });
        auto wave=snap_back(c,++serial,now);
        if(wave.energy!=0) recoils.push_back(std::move(wave));
        cells.push_back(std::move(c)); ++formed;
        std::erase_if(encounters,[&](const Encounter& e){
            return std::none_of(active.begin(),active.end(),[&](auto& p){return p.release==e.group;});
        });
    }
    void stimulate(int i,int j,bool metric=false) {
        Cell c=std::move(cells[j]);
        cells.erase(cells.begin()+j);
        // The incoming metric shell transmits through the point. It retains
        // its energy and can stimulate a different point on its next crossing.
        // An ordinary trigger scatters once as an independent outgoing packet.
        const Id group=++serial;
        if(!metric) {
            auto& trigger=active[i];
            trigger.start=c.x;
            trigger.born=now;
            trigger.release=group;
        }
        // Use a common retarded-time reference. Equal paths retain their
        // original launch phases. Unequal paths retain the differential lag.
        const auto& ref=c.parents.front();
        R reference=ref.packet.lag(c.x,ref.frozen);
        for(auto& parent:c.parents) {
            R delay=parent.packet.lag(c.x,parent.frozen)-reference;
            Packet p=std::move(parent.packet);
            p.start=c.x;
            p.born=now;
            p.release=group;
            p.energy=parent.retained;
            for(auto& tone:p.tones) {
                tone.phase=mod1(tone.phase+delay/tone.lambda);
                tone.amp*=parent.amplitude_scale;
            }
            active.push_back(std::move(p));
        }
        ++released;
        if(auto e=downstream(active,group,now)) encounters.push_back(*e);
    }
    void expire(int index,bool metric) {
        auto& packets=metric?recoils:active;
        escaped+=packets[index].energy;
        packets.erase(packets.begin()+index);
        ++culled;
    }
    void check_front(int index) {
        auto e=encounters[index];
        encounters.erase(encounters.begin()+index);
        int members=0;
        for(auto& p:active) if(p.release==e.group && p.contains(e.x,now)) ++members;
        if(members<2 || !allowed(e.x)) return;
        R f=field_value(active,e.x,now);
        if(abs(f)>=threshold) collapse({e.x,abs(f),f<0?-1:1});
    }
public:
    R now{};
    std::vector<Packet> active,recoils;
    std::vector<Cell> cells;
    Id formed=0,released=0,culled=0;
    Energy injected{},escaped{};
    Energy accounted() const {
        Energy e=escaped;
        for(auto& p:active) e+=p.energy;
        for(auto& p:recoils) e+=p.energy;
        for(auto& c:cells) e+=c.stored;
        return e;
    }
    struct Metric { R field,curvature,stretch; };
    Metric metric(V x) const {
        R f=field_value(active,x,now)+field_value(recoils,x,now);
        for(auto& c:cells) f+=c.field(x-c.x);
        R k=f/(threshold+abs(f));
        return {f,k,1+k/4};
    }
    void inject(R lambda,V dir,R phase=0,V origin={},R width=half_width,R amp=1) {
        if(lambda<=0||width<=0||amp<=0) throw std::invalid_argument("Nonpositive source parameter");
        dir=dir.unit();
        Id id=++serial;
        Energy energy=units(amp*amp);
        if(energy<=0) throw std::invalid_argument("Energy below accounting precision");
        active.push_back({id,origin,dir,now,width,{{lambda,amp,mod1(phase),dir*(h/lambda),id}},energy});
        injected+=energy;
        // The newly born shell has exactly zero field now. It can only
        // cause an immediate event if a cell is located at this source.
        invalidate();
        for(int j=0;j<int(cells.size());++j) if(same_point(origin,cells[j].x)) {
            stimulate(int(active.size())-1,j);
            settle();
            break;
        }
    }
    void settle() {
        invalidate();
        for(;;) {
            Event e=next(now);
            if(e.kind==Hit) { stimulate(e.i,e.j); continue; }
            if(e.kind==MetricHit) { stimulate(e.i,e.j,true); continue; }
            if(e.kind==Expire || e.kind==MetricExpire) { expire(e.i,e.kind==MetricExpire); continue; }
            if(e.kind==Downstream) { check_front(e.i); continue; }
            if(one_release() || separated() || below_threshold()) return;
            auto q=find_peak(now);
            if(q.magnitude<threshold) return;
            collapse(q);
        }
    }
private:
    // At speed c a new disturbance behind a trailing edge cannot catch up.
    // Keep all fronts capable of a later contact, including metric arrivals.
    void retire_passed(const V& eye) {
        if(active.empty() && recoils.empty()) return;
        if(next_retirement && now<*next_retirement) {
            // Moving the eye by d can bring clearance forward by at most d.
            if(same_point(eye,retirement_eye) ||
               (eye-retirement_eye).norm2()<sq(*next_retirement-now)) return;
        }
        retirement_eye=eye;
        next_retirement.reset();
        const R guard=sensor_margin(cells.size());
        auto postpone=[&](const R& s) {
            if(!next_retirement || s<*next_retirement) next_retirement=s;
        };
        std::optional<bool> quiet;
        auto no_future_peaks=[&](){
            if(!quiet.has_value()) {
                // Directional gain is <= this monotone radial envelope.
                double ceiling=0.;
                for(auto& p:active) {
                    double r=std::max(0.,double(p.radius(now)-2*p.width));
                    ceiling+=double(p.bound())*0.42/std::hypot(0.42,r);
                }
                quiet=encounters.empty() && (one_release() || separated() ||
                      ceiling+1e-12*active.size()<double(threshold) || below_threshold());
                if(!*quiet && encounters.empty() && active.size()>1) {
                    auto components=causal_groups();
                    if(!components.empty()) {
                        quiet=true;
                        for(size_t i=0;i<components.size();++i)
                            if(components[i]!=i) { quiet=false; break; }
                    }
                }
            }
            return *quiet;
        };
        V anchor{};
        R last_pass{};
        bool have_anchor=false;
        auto done=[&](const Packet& p) {
            if(!have_anchor || !same_point(anchor,p.start)) {
                anchor=p.start;
                have_anchor=true;
                last_pass=sqrt((eye-anchor).norm2())+guard;
                for(auto& cell:cells)
                    last_pass=std::max(last_pass,sqrt((cell.x-anchor).norm2())+core);
            }
            R pass=p.born+2*p.width+last_pass;
            if(now<pass) { postpone(pass); return false; }
            if(no_future_peaks()) return true;
            // Existing sources can still form new cells. Require their
            // entire future light cones to lie inside this shell's wake.
            for(auto& other:active) {
                if(other.id==p.id) continue;
                R gap=other.born-p.born-2*p.width;
                if(gap<0 || (other.start-p.start).norm2()>gap*gap) {
                    postpone(now+p.width);
                    return false;
                }
            }
            return true;
        };
        // Classify against the unmodified world before compacting either list.
        std::vector<unsigned char> remove;
        remove.reserve(active.size()+recoils.size());
        for(auto& p:active) remove.push_back(done(p));
        for(auto& p:recoils) remove.push_back(done(p));
        size_t index=0;
        auto retire=[&](const Packet& p) {
            if(!remove[index++]) return false;
            escaped+=p.energy;
            ++culled;
            return true;
        };
        size_t count=std::erase_if(active,retire);
        count+=std::erase_if(recoils,retire);
        if(count) {
            invalidate(); // cached vector indices no longer apply
            std::erase_if(encounters,[&](const Encounter& e){
                return std::none_of(active.begin(),active.end(),[&](auto& p){return p.release==e.group;});
            });
        }
    }
public:
    void advance(R travel,const V& eye=V{0,0,R("3.048")}) {
        if(travel<0) throw std::invalid_argument("Negative travel");
        R end=now+travel;
        while(now<end && (!active.empty() || !recoils.empty())) {
            if(!prediction) prediction=predict();
            if(prediction->at>end) break;
            Event e=*prediction;
            invalidate();
            now=e.at;
            if(e.kind==Probe) continue;
            if(e.kind==Hit) stimulate(e.i,e.j);
            if(e.kind==MetricHit) stimulate(e.i,e.j,true);
            if(e.kind==Expire || e.kind==MetricExpire) expire(e.i,e.kind==MetricExpire);
            if(e.kind==Downstream) check_front(e.i);
            if(e.kind==Nucleate) collapse(e.peak);
            settle();
        }
        now=end;
        retire_passed(eye);
    }
};
} // namespace wave
