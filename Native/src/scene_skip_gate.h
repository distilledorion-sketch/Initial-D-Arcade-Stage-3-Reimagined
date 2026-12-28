#pragma once
#include <algorithm>

namespace idas3 {
// Not the arcade's: Start skips a scene only once the scene has been open for a second, so a second press on the
// menu, or one meant for the scene before, does not skip it too.
class SceneSkipGate{
public:
    static constexpr double wait=1.;
    void begin(){open_=0;armed_=false;}
    // A slow frame while loading counts for little, so it cannot use up the second.
    void advance(double seconds){open_+=std::clamp(seconds,0.,.1);}
    bool ready()const{return open_>=wait;}
    // For scenes that read Start as held: it must have been let go after the second is over.
    bool held(double seconds,bool down){advance(seconds);if(ready()&&!down)armed_=true;return down&&armed_;}
private:
    double open_=0;bool armed_=false;
};
}
