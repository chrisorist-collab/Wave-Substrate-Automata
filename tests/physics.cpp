#include "world.hpp"
#include <cassert>
#include <iostream>
using namespace wave;
const V z{0,0,1};
const R tiny("1.616e-35"),huge("8.8e26"),green("550e-9");
int main() {
    for(R lambda:{tiny,green,huge}) {
        World pulse;
        pulse.inject(lambda,z);
        auto p=pulse.active[0];
        const R distance("3.048");
        V eye=z*distance;
        assert(p.envelope(eye,3)==0);
        pulse.advance(distance+half_width);
        assert(abs(pulse.metric(eye).field-p.gain(eye))<R("1e-95"));
        assert(p.envelope(eye,pulse.now)>p.envelope(eye*(-1),pulse.now));
        pulse.advance(half_width+1);
        assert(pulse.metric(eye).field==0&&pulse.metric(eye).stretch==1);
        pulse.advance(1000);
        assert(pulse.active.empty()&&pulse.culled==1&&pulse.released==0);
        World w;
        w.inject(lambda,z); w.inject(lambda,z);
        w.advance(1);
        assert(w.cells.size()==1&&w.active.empty());
        auto c=w.cells.front();
        assert(c.parents.size()==2&&abs(c.field({})-c.peak)<R("1e-80"));
        assert(!c.external(c.parents[0].packet));
        w.advance(10);
        assert(w.cells.size()==1&&w.released==0);
        w.inject(green,z,0,c.x-z*2);
        w.advance(R("1.999"));
        assert(w.cells.size()==1&&w.released==0);
        w.advance(R("0.01"));
        assert(w.cells.empty()&&w.released==1&&w.active.size()==1);
        auto out=w.active.front();
        assert(out.tones.size()==3&&out.tones[1].lambda==lambda&&out.tones[0].phase!=0);
        V momentum;
        for(auto& t:out.tones) momentum=momentum+t.momentum;
        assert(abs(momentum.z-(2*h/lambda+h/green))<abs(momentum.z)*R("1e-95"));
        for(int i=0;i<200;++i) w.advance(R("0.05"));
        assert(w.formed==1&&w.released==1&&w.cells.empty()&&w.active.size()==1);
        assert(w.metric(c.x).field==0);
        w.advance(1000);
        assert(w.active.empty()&&w.released==1);
    }
    World w;
    V far{huge,huge,huge};
    w.inject(tiny,z,0,far);
    assert(abs(w.active[0].phase(w.active[0].tones[0],far+z*(tiny/4),half_width)-R("0.25"))<R("1e-46"));
    for(int sign:{1,-1}) {
        World aligned;
        R phase=sign>0?R(0):R(0.5);
        aligned.inject(huge,z,phase); aligned.inject(huge,z,phase);
        World sliced=aligned;
        aligned.advance(1);
        for(int i=0;i<100;++i) sliced.advance(R("0.01"));
        assert(aligned.cells.at(0).sign==sign&&aligned.formed==1);
        assert(aligned.cells[0].parents[0].frozen==sliced.cells.at(0).parents[0].frozen);
    }
    World opposite;
    opposite.inject(green,z);
    opposite.inject(green,z,R("0.5"));
    assert(abs(sample(opposite.active,z,R(1)+half_width,1).value)<R("1e-80"));
    opposite.advance(2);
    assert(opposite.formed==0&&opposite.active.size()==2);
    World aimed;
    aimed.inject(green,z); aimed.inject(green,{1,0,0}); aimed.advance(1);
    assert(aimed.formed==1&&aimed.active.empty());
    aimed.inject(green,z);
    assert(aimed.active.size()==1&&aimed.released==1);
    V axis=V{1,0,2}.unit();
    assert((aimed.active.front().dir-axis).norm2()<R("1e-80"));
    World stale;
    stale.inject(green,z);
    stale.advance(R("0.1"));
    Cell late{42,{},1,2,{{w.active.front(),stale.now}}};
    stale.cells.push_back(late);
    stale.cells[0].parents[0].packet.tones[0].source=999;
    stale.settle(); stale.advance(2);
    assert(stale.released==0&&stale.cells.size()==1);
    std::cout<<"PASS: causal Gaussian shells, signed collapse, swept contact, no tail retrigger, momentum and expiry\n";
}
