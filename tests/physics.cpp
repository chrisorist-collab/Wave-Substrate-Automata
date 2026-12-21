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
        assert(c.parents.size()==2&&c.field({})*c.sign>0);
        assert(w.recoils.size()==1&&w.recoils[0].emitter==c.id);
        assert(w.accounted()==w.injected && c.stored+w.recoils[0].energy==w.injected);
        assert(!c.external(w.recoils[0]) && c.action>0);
        auto recoil=w.recoils.front();
        assert(abs(recoil.tones[0].lambda-green)<R("1e-90"));
        assert(recoil.gain(z)==recoil.gain(z*(-1)));
        assert(!c.external(c.parents[0].packet));
        w.advance(10);
        assert(w.cells.size()==1&&w.released==0);
        w.inject(lambda,z,0,c.x-z*2);
        w.advance(R("1.999"));
        assert(w.cells.size()==1&&w.released==0);
        w.advance(R("0.01"));
        assert(w.cells.empty()&&w.released==1&&w.active.size()==3);
        V momentum;
        for(auto& p:w.active) {
            assert(p.tones.size()==1&&p.tones[0].lambda==lambda);
            momentum=momentum+p.tones[0].momentum;
        }
        assert(abs(momentum.z-3*h/lambda)<abs(momentum.z)*R("1e-95"));
        assert(w.accounted()==w.injected);
        for(int i=0;i<200;++i) w.advance(R("0.05"));
        assert(w.formed==2&&w.released==1&&w.cells.size()==1);
        assert(w.cells[0].x.z>=2*core && w.accounted()==w.injected);
        assert(w.metric(c.x).field==0);
        w.advance(1000);
        assert(w.active.empty()&&w.recoils.empty()&&w.released==1);
        assert(w.escaped>0&&w.accounted()==w.injected);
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
    assert(aimed.active.size()==3&&aimed.released==1);
    assert(aimed.active[1].dir.z==1&&aimed.active[2].dir.x==1);
    assert(aimed.active[1].id!=aimed.active[2].id);
    assert(aimed.active[1].tones[0].phase==0);
    V axis=V{1,0,2}.unit();
    aimed.advance(1);
    assert(aimed.cells.size()==1&&aimed.cells[0].parents.size()==3);
    assert((aimed.cells[0].x.unit()-axis).norm2()<R("1e-80"));
    assert(aimed.injected==aimed.accounted());
    auto& base=aimed.recoils.front().tones.front();
    auto& larger=aimed.recoils.back().tones.front();
    assert(larger.lambda>base.lambda&&larger.amp>base.amp);
    assert(abs(larger.lambda/base.lambda-larger.amp/base.amp)<R("1e-100"));

    World chain;
    chain.inject(green,z); chain.inject(green,z); chain.advance(2);
    V other{1,0,0};
    chain.inject(green,z,0,other); chain.inject(green,z,0,other);
    chain.advance(R("0.6"));
    assert(chain.cells.size()==2&&chain.released==0);
    chain.advance(R("0.65"));
    assert(chain.released==1&&chain.formed==2&&chain.active.size()==2);
    chain.advance(R("0.4"));
    assert(chain.formed==3&&chain.released==1&&chain.cells.size()==2);
    assert(chain.accounted()==chain.injected);
    chain.advance(1000);
    assert(chain.recoils.empty()&&chain.active.empty()&&chain.accounted()==chain.injected);
    // A displaced third packet hits the relocated cell. Its preserved
    // directions and the new trigger determine the next displacement.
    auto previous=aimed.cells[0].x;
    aimed.inject(green,z,0,previous-z);
    aimed.advance(R("1.4"));
    assert(aimed.formed==3&&aimed.released==2&&aimed.accounted()==aimed.injected);
    assert(aimed.cells.size()==1&&aimed.cells[0].x.z>previous.z);
    assert(aimed.cells[0].parents.size()==4);
    World weak;
    weak.inject(green,z,0,{},half_width,R("0.4"));
    weak.inject(green,z,0,{},half_width,R("0.4"));
    weak.advance(1);
    assert(weak.formed==0&&weak.recoils.empty());
    World spatial;
    spatial.inject(green,z,0,{R("-0.10"),0,0});
    spatial.inject(green,z,0,{R("0.10"),0,0});
    spatial.advance(1);
    assert(spatial.cells.size()==1&&spatial.cells[0].parents.size()==2);
    assert(spatial.accounted()==spatial.injected);
    World stale;
    stale.inject(green,z);
    stale.advance(R("0.1"));
    Cell late{42,{},1,2,{{w.active.front(),stale.now}}};
    stale.cells.push_back(late);
    stale.cells[0].parents[0].packet.tones[0].source=999;
    stale.settle(); stale.advance(2);
    assert(stale.released==0&&stale.cells.size()==1);
    std::cout<<"PASS: finite shells, signed collapse, oriented release, recoil transport, chained cells and energy accounting\n";
}
