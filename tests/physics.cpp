#include "world.hpp"
#include <cassert>
#include <iostream>
using namespace wave;
const V z{0,0,1};
const R tiny("1.616e-35"),huge("8.8e26"),green("550e-9");
int main() {
    for(R lambda:{tiny,green,huge}) for(int sign:{1,-1}) {
        World w;
        R phase=sign>0?R(0):R(0.5);
        w.inject(lambda,z,phase); w.inject(lambda,z,phase);
        assert(w.cells.size()==1&&w.active.empty());
        auto c=w.cells.front();
        assert(c.sign==sign&&c.parents.size()==2);
        assert(w.metric({}).curvature*sign>0&&w.metric(z).stretch==1);
        assert(abs(c.field({})-2*sign)<R("1e-80"));
        w.advance(10);
        assert(w.cells.size()==1);
        w.inject(green,z,0,{0,0,-2});
        w.advance(R("1.45"));
        assert(w.cells.empty()&&w.released==1&&w.active.size()==1);
        auto p=w.active.front();
        assert(p.tones.size()==3&&p.tones[1].lambda==lambda&&p.tones[0].phase!=0);
        V momentum;
        for(auto& t:p.tones) momentum=momentum+t.momentum;
        assert(abs(momentum.z-(2*h/lambda+h/green))<abs(momentum.z)*R("1e-95"));
        w.advance(1);
        assert(w.formed>=2&&w.cells.front().x.z>0);
    }
    World w;
    V far{huge,huge,huge};
    w.inject(tiny,z,0,far);
    assert(abs(w.active[0].phase(w.active[0].tones[0],far+z*(tiny/4),0)-R("0.25"))<R("1e-46"));
    w.inject(huge,z,0,far);
    assert(w.cells.size()==1&&w.cells[0].parents[0].packet.tones[0].lambda==tiny);
    World cancel;
    cancel.inject(green,z);
    cancel.inject(green,z,R("0.5"));
    assert(cancel.cells.empty()&&abs(sample(cancel.active,{},0,1).value)<R("1e-80"));
    World escape;
    escape.inject(huge,z); escape.advance(1000);
    assert(escape.active.empty()&&escape.culled==1);
    World oblique;
    V v=V{1,2,3}.unit();
    oblique.inject(tiny,v); oblique.inject(tiny,v);
    assert(oblique.cells.size()==1);
    World probe;
    probe.inject(green,z,R("0.17"));
    probe.inject(green,z,R("0.17"));
    assert(probe.cells.size()==1&&probe.cells.front().x.norm2()>0);
    World transverse;
    transverse.inject(tiny,v,R("0.13"));
    transverse.inject(tiny,v,R("0.13"));
    assert(transverse.cells.size()==1);
    World triple;
    triple.inject(green,z,0,{},R("0.42"),R("0.5"));
    triple.inject(huge,z,0,{},R("0.42"),R("0.5"));
    triple.inject(tiny,z,0,{},R("0.42"),R("0.5"));
    assert(triple.cells.size()==1&&triple.cells[0].parents.size()==3&&triple.active.empty());
    World scatter;
    scatter.inject(huge,z); scatter.inject(huge,z);
    scatter.inject(green,{1,0,0});
    assert(scatter.released==1 && scatter.active.front().dir.x>R("0.999"));
    assert(scatter.active.front().dir.z>0 && scatter.active.front().tones.size()==3);
    World crossing;
    crossing.inject(huge,z,0,z*R("-0.45"));
    crossing.inject(huge,z*(-1),0,z*R("0.45"));
    World sliced=crossing;
    crossing.advance(1);
    for(int i=0;i<100;++i) sliced.advance(R("0.01"));
    assert(crossing.formed==1&&sliced.formed==1);
    assert(crossing.cells.front().parents.front().frozen==sliced.cells.front().parents.front().frozen);
    std::cout<<"PASS: endpoints, signed extrema, swept contacts, cascade, momentum, phase, BVH, culling, crossing\n";
}
