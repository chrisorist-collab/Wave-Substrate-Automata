#pragma once
#include "field.hpp"
#include <optional>

namespace wave {
// Clock is light-travel distance, s = ct. All trajectories are evaluated
// from immutable birth records. The observer cannot set a spectral cutoff.
class World {
    Id serial=0;
    enum Kind { Hit, Expire, Arm, Probe, Nucleate, Horizon };
    struct Event {
        R at;
        Kind kind;
        int i=-1,j=-1;
        Peak peak{};
    };
    std::optional<Event> prediction;
    // First intersection of an expanding support with a stationary point.
    // Use the small quadratic root via the product of roots.
    R contact(const Packet& p,V x,R until) const {
        V d=p.center(now)-x;
        R r=p.radius(now),c=d.norm2()-r*r;
        if(c<=0) return now;
        R b=d.dot(p.dir)-r*spread,a=1-spread*spread;
        R disc=b*b-a*c;
        if(b>=0||disc<0) return until+1;
        return now+c/(-b+sqrt(disc));
    }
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
            if(p.ready>now) offer(p.ready,Arm,i);
            Box b=Box::ball(p.center(now),p.radius(now));
            b.add(Box::ball(p.center(end),p.radius(end)));
            swept.push_back(b);
            tree.each(b,[&](int j){offer(contact(p,cells[j].x,end),Hit,i,j);});
        }
        BVH pairs(swept);
        for(int i=0;i<int(active.size());++i) {
            auto& a=active[i];
            if(a.ready>now) continue;
            pairs.each(swept[i],[&](int j){
                if(j<=i||active[j].ready>now) return;
                auto& b=active[j];
                V d=a.center(now)-b.center(now),v=a.dir-b.dir;
                R r=a.radius(now)+b.radius(now);
                R speed=sqrt(v.norm2());
                // Lower bound on time to overlap, then envelope-scale probes.
                R gap=sqrt(d.norm2())-r;
                R dt=std::max(gap/(speed+2*spread),std::min(a.radius(now),b.radius(now))/(8*(speed+2*spread)));
                if(speed>0) {
                    R near=-d.dot(v)/v.norm2();
                    if(near>R("1e-25")) dt=std::min(dt,near);
                }
                offer(now+dt,Probe,i,j);
            });
        }
        return e;
    }
    Peak find_peak(R at) const {
        std::vector<Box> boxes;
        R total=0;
        for(auto& p:active) {
            boxes.push_back(Box::ball(p.center(at),p.radius(at)));
            if(p.ready<=at) total+=p.bound()*p.gain(at);
        }
        if(total<threshold) return {};
        BVH tree(boxes);
        Peak best;
        auto attempt=[&](V x) {
            Jet j=sample(active,x,at,1);
            if(j.count<2) return;
            int first=j.value<0?-1:1;
            for(int sign:{first,-first}) {
                Peak q=refine(active,x,at,sign);
                if(q.magnitude>best.magnitude) best=q;
                if(best.magnitude>=threshold) return;
            }
        };
        for(int i=0;i<int(active.size());++i) {
            auto& a=active[i];
            if(a.ready>at) continue;
            V x=a.center(at);
            if(a.tones.size()>1) attempt(x);
            tree.each(boxes[i],[&](int j){
                auto& b=active[j];
                if(j<=i||b.ready>at||best.magnitude>=threshold) return;
                V y=b.center(at);
                R ra=a.radius(at),rb=b.radius(at);
                R d2=(x-y).norm2();
                if(d2>=sq(ra+rb)) return;
                if(active.size()==2 && a.tones.size()==1 && b.tones.size()==1) {
                    // u^3 <= u in both supports. Maximise the two bounding
                    // parabolas analytically before doing any trigonometry.
                    R A=a.bound()*a.gain(at),B=b.bound()*b.gain(at);
                    if(A+B-A*B*d2/(A*rb*rb+B*ra*ra)<threshold) return;
                }
                V mid=x+(y-x)*(ra/(ra+rb));
                attempt(mid);
                if(best.magnitude>=threshold) return;
                attempt(x); attempt(y);
                // Project onto a nearby crest and trough in local cycle coordinates.
                for(auto p:{&a,&b}) for(auto& t:p->tones) {
                    R phase=p->phase(t,mid,at);
                    for(R target:{R(0),R(0.5)}) {
                        R shift=mod1(target-phase)*t.lambda;
                        if(abs(shift)<p->radius(at)) attempt(mid+p->dir*shift);
                        if(best.magnitude>=threshold) return;
                    }
                }
            });
            if(best.magnitude>=threshold) break;
        }
        return best;
    }
    Event predict() const {
        R limit=now;
        for(auto& p:active) limit=std::max(limit,p.expiry());
        Event e=next(limit);
        if(active.size()<2 || e.at==now) return e;
        Peak q=find_peak(e.at);
        if(q.magnitude<threshold) return e;
        R lo=now,hi=e.at;
        for(int n=0;n<36;++n) {
            R mid=lo+(hi-lo)/2;
            Peak trial=find_peak(mid);
            if(trial.magnitude>=threshold) { hi=mid; q=trial; }
            else lo=mid;
        }
        if(hi<e.at||e.kind==Probe) return {hi,Nucleate,-1,-1,q};
        return e;
    }
    void collapse(Peak q) {
        Cell c{++serial,q.x,q.sign,q.magnitude*q.sign,{}};
        std::erase_if(active,[&](const Packet& p) {
            if(p.ready>now||(q.x-p.center(now)).norm2()>=sq(p.radius(now))) return false;
            c.parents.push_back({p,now});
            return true;
        });
        if(c.parents.empty()) throw std::logic_error("Missing contributors");
        cells.push_back(std::move(c)); ++formed;
    }
    void stimulate(int i,int j) {
        Packet p=active[i];
        auto& c=cells[j];
        Packet out{++serial,c.x,p.dir,now,now+clearance,p.radius(now),{}};
        V net;
        // A thin phase screen from the compressed field acts on every
        // incident frequency, even if the stored parents are invisible.
        V d=p.center(now)-c.x;
        V transverse=d-p.dir*d.dot(p.dir);
        V impact=transverse*(core/(2*p.radius(now)));
        R screen=c.field(impact);
        R shift=screen/(8*(1+abs(screen)));
        auto transport=[&](const Packet& a,R s,R extra) {
            for(auto t:a.tones) {
                net=net+t.momentum;
                t.phase=mod1(a.phase(t,c.x,s)+extra);
                t.amp*=a.gain(s);
                out.tones.push_back(t);
            }
        };
        transport(p,now,shift);
        for(auto& parent:c.parents) transport(parent.packet,parent.frozen,0);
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
        R f=sample(active,x,now,1,false).value;
        for(auto& c:cells) f+=c.field(x-c.x);
        R k=f/(threshold+abs(f));
        return {f,k,1+k/4};
    }
    void inject(R lambda,V dir,R phase=0,V origin={},R width=R("0.42"),R amp=1) {
        if(lambda<=0||width<=0||amp<=0) throw std::invalid_argument("Nonpositive source parameter");
        dir=dir.unit();
        Id id=++serial;
        active.push_back({id,origin,dir,now,now,width,{{lambda,amp,mod1(phase),dir*(h/lambda),id}}});
        settle();
    }
    void settle() {
        prediction.reset();
        for(;;) {
            Event e=next(now);
            if(e.kind==Hit) { stimulate(e.i,e.j); continue; }
            if(e.kind==Expire) { active.erase(active.begin()+e.i); ++culled; continue; }
            Peak q=find_peak(now);
            if(q.magnitude<threshold) return;
            collapse(q);
        }
    }
    void advance(R travel) {
        if(travel<0) throw std::invalid_argument("Negative travel");
        R end=now+travel;
        while(now<end && !active.empty()) {
            // Keep predictions across display frames. Only input, contact,
            // arming, culling or a new overlap probe invalidates the plan.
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
