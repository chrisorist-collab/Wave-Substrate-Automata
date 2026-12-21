#include "world.hpp"
#include <chrono>
#include <iostream>
using namespace wave;
using Clock=std::chrono::steady_clock;
static double ms(Clock::time_point begin) {
    return std::chrono::duration<double,std::milli>(Clock::now()-begin).count();
}
int main(){
    const V aim{0,0,1};
    const R wavelength("5.5e-7");
    const V distant{0,0,60}; // Keep the full train in causal range.
    World stream;
    auto start=Clock::now();
    for(int i=0;i<100;++i) {
        stream.inject(wavelength,aim);
        stream.advance(R("0.30"),distant);
    }
    double fill=ms(start);
    if(stream.active.size()!=100) return 1;
    start=Clock::now();
    for(int i=0;i<120;++i) stream.advance(R("0.011666666666666667"),distant);
    std::cout<<"100 staggered injections + advances: "<<fill<<" ms, 120 cached advances: "<<ms(start)<<" ms"<<std::endl;
    World mixed=stream;
    mixed.active.resize(98);
    mixed.settle();
    start=Clock::now();
    mixed.inject(wavelength,aim);
    mixed.inject(wavelength,aim);
    mixed.advance(1,distant);
    if(mixed.active.size()!=98 || mixed.cells.size()!=1 || mixed.cells[0].parents.size()!=2) return 3;
    std::cout<<"98 in flight plus a new colliding pair: "<<ms(start)<<" ms"<<std::endl;
    World train;
    start=Clock::now();
    for(int i=0;i<100;++i) {
        train.inject(wavelength,aim);
        train.advance(R("0.07"),distant);
    }
    if(train.active.size()!=100||train.formed!=0) return 4;
    std::cout<<"100 overlapping default pulses, 10 injections/sec: "<<ms(start)<<" ms"<<std::endl;
    World burst;
    start=Clock::now();
    for(int i=0;i<100;++i) burst.inject(wavelength,aim);
    std::cout<<"100 simultaneous injections: "<<ms(start)<<" ms"<<std::endl;
    start=Clock::now();
    burst.advance(R("0.01"));
    std::cout<<"first burst prediction: "<<ms(start)<<" ms"<<std::endl;
    burst.advance(1);
    if(burst.active.size()!=0||burst.cells.size()!=1||burst.cells[0].parents.size()!=100) return 2;
    std::cout<<"one cell, 100 parents"<<std::endl;
}
