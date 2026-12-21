#pragma once
#include "field.hpp"
#include <cmath>
#include <optional>

namespace wave {
// Local binary64 predictions for the common two-source, one-tone case.
// No predicted point is consumed by the automaton without native refinement.
class PairSearch {
    struct Vec {
        double x{},y{},z{};
        double operator[](int i) const { return i==0?x:i==1?y:z; }
        Vec operator+(Vec v) const { return {x+v.x,y+v.y,z+v.z}; }
        Vec operator-(Vec v) const { return {x-v.x,y-v.y,z-v.z}; }
        Vec operator*(double s) const { return {x*s,y*s,z*s}; }
        double dot(Vec v) const { return x*v.x+y*v.y+z*v.z; }
        double norm() const { return std::sqrt(dot(*this)); }
    };
    struct Ray {
        Vec source,axis;
        double peak,width,lambda,k,phase,amplitude;
    };
    struct LocalJet {
        double f=0,scale=0;
        Vec g;
        double m[3][3]{};
        int count=0;
        bool step(Vec& dx) const {
            double a=m[0][0];
            if(!(a>0)) return false;
            double l=m[1][0]/a,b=m[1][1]-l*l*a;
            if(!(b>0)) return false;
            double u=m[2][0]/a,v=(m[2][1]-u*l*a)/b;
            double c=m[2][2]-u*u*a-v*v*b;
            if(!(c>0)) return false;
            double h=g.y-l*g.x;
            dx.z=(g.z-u*g.x-v*h)/c;
            dx.y=h/b-v*dx.z;
            dx.x=g.x/a-l*dx.y-u*dx.z;
            return true;
        }
    };
    static constexpr double turn=6.2831853071795864769;
    Ray rays[2]{};
    double length=0,distance=0;
    // Keep the high precision world anchor outside this per-probe object.
    Vec axis;

    static Vec local(V p) { return {double(p.x),double(p.y),double(p.z)}; }
    LocalJet evaluate(Vec x,int sign) const {
        LocalJet j;
        for(auto& p:rays) {
            Vec d=x-p.source;
            double r=d.norm(),q=r-p.peak,u=q/p.width,v=1-u*u;
            if(!(v>0 && r>1e-15)) continue;
            ++j.count;
            Vec n=d*(1/r),db=n-p.axis;
            double b=r-p.axis.dot(d),D=length*length+r*r+3*b*b;
            Vec g=(d+db*(3*b))*(-1/D);
            double w=sign*p.amplitude*length/std::sqrt(D)*v*v*v*std::exp(-4.5*u*u);
            double l=(-9*u-6*u/v)/p.width;
            double dl=(-9-6*(1+u*u)/(v*v))/(p.width*p.width);
            double phi=turn*std::remainder(p.phase+q/p.lambda,1.);
            double f=w*std::cos(phi),s=w*std::sin(phi);
            double fr=l*f-p.k*s,frr=(l*l+dl-p.k*p.k)*f-2*l*p.k*s;
            j.f+=f;
            j.scale+=std::abs(w)*(p.k*p.k+l*l+40/(p.width*p.width));
            j.g=j.g+n*fr+g*f;
            for(int i=0;i<3;++i) for(int k=0;k<=i;++k) {
                double eye=i==k?1.:0.,hr=(eye-n[i]*n[k])/r;
                double hg=3*g[i]*g[k]-(eye+3*(db[i]*db[k]+b*hr))/D;
                j.m[i][k]-=frr*n[i]*n[k]+fr*(hr+g[i]*n[k]+n[i]*g[k])+f*hg;
            }
        }
        return j;
    }
    bool propose(Vec seed,Vec& result,int& polarity) const {
        auto first=evaluate(seed,1);
        if(first.count!=2) return false;
        int preferred=first.f<0?-1:1;
        for(int sign:{preferred,-preferred}) {
            Vec x=seed;
            auto j=sign==1?first:evaluate(seed,sign);
            for(int it=0;it<22 && j.count==2 && j.scale>0;++it) {
                Vec dx;
                bool definite=j.step(dx);
                if(!definite) dx=j.g*(1/j.scale);
                if(definite && dx.dot(dx)*j.scale<1e-11) {
                    if(j.f>=double(threshold)) { result=x; polarity=sign; return true; }
                    break;
                }
                bool accepted=false;
                for(int back=0;back<12;++back) {
                    auto trial=evaluate(x+dx,sign);
                    if(trial.f>j.f) { x=x+dx; j=trial; accepted=true; break; }
                    dx=dx*0.5;
                }
                if(!accepted) break;
            }
        }
        return false;
    }
    bool candidate(double elapsed,Vec& point,int& sign) const {
        auto& a=rays[0]; auto& b=rays[1];
        double ra=a.peak+elapsed,rb=b.peak+elapsed;
        if(distance>=ra+a.width+rb+b.width) return false;
        Vec seed=axis*std::max(0.,(distance+ra-rb)/2);
        if(ra>0 && rb>0 && std::abs(ra-rb)<distance && distance<ra+rb) {
            double along=(ra*ra-rb*rb+distance*distance)/(2*distance);
            Vec side=a.axis-axis*a.axis.dot(axis);
            if(side.norm()<1e-12) {
                Vec basis=std::abs(axis.x)<.8?Vec{1,0,0}:Vec{0,1,0};
                side=basis-axis*basis.dot(axis);
            }
            seed=axis*along+side*(std::sqrt(std::max(0.,ra*ra-along*along))/side.norm());
        }
        // Positions are relative to the first source, time to this bracket.
        PairSearch step=*this;
        for(auto& p:step.rays) p.peak+=elapsed;
        if(step.propose(seed,point,sign)) return true;
        for(auto& p:step.rays) {
            Vec v=seed-p.source;
            double r=v.norm();
            if(r<1e-15) continue;
            for(double target:{0.,0.5}) {
                double offset=std::remainder(target-p.phase-(r-p.peak)/p.lambda,1.)*p.lambda;
                if(std::abs(offset)<p.width && step.propose(seed+v*(offset/r),point,sign)) return true;
            }
        }
        return false;
    }
public:
    struct Result { R at; Peak peak; };
    static std::optional<Result> predict(const std::vector<Packet>& packets,R lo,R hi) {
        if(packets.size()!=2 || hi<=lo) return {};
        PairSearch search;
        const V& anchor=packets[0].start;
        search.length=double(length_scale);
        for(int i=0;i<2;++i) {
            const auto& p=packets[i];
            if(p.release||p.tones.size()!=1) return {};
            const auto& t=p.tones[0];
            auto& a=search.rays[i];
            a.source=local(p.start-anchor);
            a.axis=local(p.dir);
            a.peak=double(p.peak(lo)); a.width=double(p.width);
            a.lambda=double(t.lambda); a.phase=double(t.phase);
            a.amplitude=double(t.amp); a.k=turn/a.lambda;
            double extent=a.source.norm()+std::abs(a.peak)+double(hi-lo)+a.width;
            if(!(extent<1e8*a.lambda && extent<1e7*a.width && extent<1e5 &&
                 a.lambda>1e-10 && a.lambda<1e4 && a.amplitude<=1000)) return {};
        }
        search.distance=search.rays[1].source.norm();
        if(search.distance<1e-8) return {};
        search.axis=search.rays[1].source*(1/search.distance);
        Vec point; int sign=1;
        double span=double(hi-lo);
        if(!search.candidate(span,point,sign)) return {};
        // Use the same dyadic subdivision as the native event search.
        constexpr unsigned steps=1u<<28;
        unsigned left=0,right=steps;
        while(right-left>1) {
            unsigned mid=left+(right-left)/2;
            Vec proposal; int polarity=1;
            if(search.candidate(span*mid/steps,proposal,polarity)) {
                right=mid; point=proposal; sign=polarity;
            } else left=mid;
        }
        R at=lo+(hi-lo)*right/steps;
        V x=anchor+V{point.x,point.y,point.z};
        Peak peak=refine(packets,x,at,sign);
        if(peak.magnitude<threshold) return {};
        return Result{at,peak};
    }
};
} // namespace wave
