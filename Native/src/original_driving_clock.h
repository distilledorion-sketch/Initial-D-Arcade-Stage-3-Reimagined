#pragma once
#include <algorithm>

namespace idas3 {
// GDS-0033's captured SPG_LOAD=0x02110353, SPG_CONTROL=0 and
// FB_R_CTRL=0x00800005 specify 852 pixels x 530 scanlines at 27 MHz.
// The live original advances one driving frame per vblank. Use the nominal
// pixel-clock period, not a rounded 60 Hz or Flycast's integer-cycle truncation
// (59.793771 Hz). This is a wall-clock scheduler only: original numerical
// frame units, race timer increments and recorded frame indices stay intact.
class OriginalDrivingClock {
public:
    static constexpr unsigned pixelsPerFrame=852*530, pixelClockHz=27000000;
    static constexpr double step=double(pixelsPerFrame)/pixelClockHz;
    static constexpr double frequency=1.0/step;
    double accumulator=0;
    bool steppedSinceReset=false;
    double displayOffset=0;
    unsigned displayRate=0;
    template<class F> int advance(double elapsed,F&& f){
        accumulator+=std::clamp(elapsed,0.0,0.1);
        int steps=0;
        while(accumulator+1e-12>=step&&steps<6){
            steppedSinceReset=true;
            f();accumulator=std::max(0.0,accumulator-step);++steps;
        }
        return steps;
    }
    float alpha()const{return float(std::clamp(accumulator/step,0.0,1.0));}
    // A VSync refresh can be timestamped early on the CPU and the next
    // one late. Filter only that short-term phase error, never elapsed
    // time. Missed refreshes, focus changes and large gaps resync at once.
    void timePresentation(double elapsed,unsigned rateHundredths){
        if(rateHundredths!=displayRate||rateHundredths<8000||rateHundredths>60000||!steppedSinceReset){
            displayRate=rateHundredths;
            displayOffset=0;
            return;
        }
        const double interval=100./rateHundredths;
        if(elapsed<interval*.65||elapsed>interval*1.35){displayOffset=0;return;}
        // Bound the phase to a fraction of one refresh. The two completed
        // simulation poses are always the hard limits for presentation.
        const double bound=interval*.2;
        displayOffset=std::clamp(.85*(displayOffset+elapsed-interval),-bound,bound);
    }
    // A reset or a rejected online step leaves the previous pair of poses
    // intact. A fresh fraction over that stale pair would move back in time.
    float presentationAlpha(bool holding)const{
        return holding||!steppedSinceReset?1.f:float(std::clamp((accumulator-displayOffset)/step,0.,1.));
    }
    void reset(){accumulator=0;steppedSinceReset=false;displayOffset=0;displayRate=0;}
};
}
