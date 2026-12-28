    // Included inside the host, from story_host.inl.
    // How Nakazato and Shingo end. On the disc a beaten Nakazato talks himself up once more and then shouts "Whoa!"
    // (race_nakazato_other_004, the last of his lines), and Shingo only screams (race_singo_special_000); his Civic is
    // a wreck in the scene after it. Both run wide and meet the rail, Shingo harder. The arcade's rival only
    // follows a recorded line and cannot leave it, so from that shout on his car is moved here instead, and watched
    // from behind while the story's own driver minds the player's car. Ours: the path, the spin and the camera.
    struct StoryCrash{
        static constexpr int length=225;                    // Frames from the shout to FINISH.
        int frame=-1;bool hit=false,hard=false;float velocityX=0,velocityZ=0,yaw=0,spin=0,side=0,lean=0,jolt=0,heading=0,startY=0;
        Vec3 position{},eye{},previousEye{};float watch=0;int hits=0,quiet=0;std::size_t segment=0;
        std::array<std::uint32_t,42> actor{};
        bool active()const{return frame>=0;}
        bool showing()const{return frame>=0&&frame<length;}
    } storyCrash;
    original::OriginalCollisionQuery storyCrashQuery{};
    static constexpr int storyLastPlace=3850;               // Road point after which too little road is left for his words.
    static constexpr float storyCrashPitch=-1,storyCrashRoll=-1; // Which way the arcade counts a slope.
    static constexpr int storyNakazato=10,storyShingo=2;    // Of the arcade's rivals.
    bool storyCrashShown()const{return storyCrash.showing()&&race.phase==RacePhase::Running;}
    bool storyMayCrash()const{return storyRace()&&battle&&rivalVisible&&(storyNow().enemy==storyNakazato||storyNow().enemy==storyShingo)&&storyNow().earlyLead>0;}
    bool storyShouting()const{
        if(!audio.storyLinePlaying()||storySaid<0||std::size_t(storySaid)>=storyNow().clips.size())return false;
        const auto& clip=storyNow().clips[std::size_t(storySaid)].sound;
        return clip.find("nakazato_other_004")!=std::string::npos||clip.find("singo_special_000")!=std::string::npos;
    }
    // The arcade's rival publishes where he is, not how fast: metres a second from his last step.
    float storyRivalSpeed()const{return length(rivalVehicle.position-previousRival.position)*60;}
    float storyRoadHeight(Vec3 p,float fallback){
        original::OriginalTriangleSearchTrace trace;original::OriginalSurfaceScratch scratch;auto& q=storyCrashQuery;
        q.setf(32,p.x);q.setf(36,fallback);q.setf(40,p.z);
        if(original::queryOriginalCollisionSurface(presentedSession().collision(),q,trace,scratch)&&q.f(4)>.2f&&std::abs(q.f(16)-fallback)<1.5f)return q.f(16);
        return fallback;
    }
    // From the middle of the road to the wall the player's own wheels would meet that way.
    float storyWall(Vec3 from,Vec3 to,float most){
        original::OriginalTriangleSearchTrace trace;original::OriginalSurfaceScratch scratch;original::OriginalCollisionQuery q{};
        const auto& ground=presentedSession().collision();const Vec3 end=from+to*most;
        q.setf(32,from.x);q.setf(36,from.y);q.setf(40,from.z);
        if(!original::queryOriginalCollisionSurface(ground,q,trace,scratch))return most;
        q.setf(44,from.x);q.setf(48,from.y);q.setf(52,from.z);q.setf(32,end.x);q.setf(36,end.y);q.setf(40,end.z);
        original::queryOriginalCollisionSwept(ground,q,trace,scratch);
        const float facing=std::abs(q.f(0)*to.x+q.f(8)*to.z);
        if(!(q.u(28)&0x8000u)||!(q.f(24)>0)||facing<.2f)return most;
        return std::clamp(most-q.f(24)/facing,2.5f,most);
    }
    void beginStoryCrash(){
        auto& c=storyCrash;c={};storyCrashQuery={};
        const auto here=course.project(rivalVehicle.position);const auto& road=here.sample;
        c.frame=0;c.hard=storyNow().enemy==storyShingo;c.segment=here.segment;c.position=rivalVehicle.position;c.yaw=rivalVehicle.yaw;c.heading=std::atan2(road.tangent.x,road.tangent.z);
        const float speed=std::clamp(storyRivalSpeed(),c.hard?25.f:20.f,c.hard?34.f:31.f);
        c.velocityX=std::sin(c.heading)*speed;c.velocityZ=std::cos(c.heading)*speed;
        // Wide is away from the bend he is in or comes to; on a straight, the side he is on already.
        const auto a=sampleRaceDistance(road.distance+4).tangent,b=sampleRaceDistance(road.distance+34).tangent;
        const float bend=wrapAngle(std::atan2(b.x,b.z)-std::atan2(a.x,a.z)),off=dot(c.position-road.center,right(c.heading));
        c.side=std::abs(bend)>.12f?(bend>0?-1.f:1.f):off<0?-1.f:1.f;
        c.watch=road.distance-8.5f;const auto from=sampleRaceDistance(c.watch);
        c.eye=c.previousEye=from.center+Vec3{0,2.1f,0};
        c.actor=presentedSession().publishedActors().secondary0C8FF430;
        storyYaw=vehicle.yaw;storySteer=0;
#if defined(IDAS3_STORY_TEST)
        std::cout<<"  crash at "<<race.elapsed6000/6000.<<" place "<<originalRace.state().progress.index<<" kmh "<<storyRivalSpeed()*3.6f<<" bend "<<bend<<" side "<<c.side<<" gap "<<storyGap()<<" road "<<road.width<<" of "<<course.points.size()<<" pitch "<<rivalPitch<<" roll "<<rivalRoll<<std::endl;
#endif
    }
    // One 60th of a second, in place of the pose the arcade's rival has just published.
    void stepStoryCrash(){
        auto& c=storyCrash;if(!c.active())return;
        constexpr float dt=1/60.f,halfWide=.88f,halfLong=2.05f;
        const auto here=course.project(c.position,c.segment);c.segment=here.segment;const auto& road=here.sample;
        const float along=std::atan2(road.tangent.x,road.tangent.z);const Vec3 out=right(along)*c.side;
        float speed=std::hypot(c.velocityX,c.velocityZ);
        if(!c.hit){ // The front tyres let go: the nose still points into the bend, the car goes the other way.
            const float going=std::atan2(c.velocityX,c.velocityZ),want=along+c.side*std::min(c.hard?.42f:.30f,.05f+c.frame*(c.hard?.018f:.012f));
            const float now=going+std::clamp(wrapAngle(want-going),-1.3f*dt,1.3f*dt);
            speed=std::max(16.f,speed-(c.hard?2.f:5.f)*dt);c.velocityX=std::sin(now)*speed;c.velocityZ=std::cos(now)*speed;
            c.yaw=wrapAngle(c.yaw+std::clamp(wrapAngle(along-c.side*.12f-c.yaw),-.9f*dt,.9f*dt));
            c.lean+=(c.side*.035f-c.lean)*.12f;
        }else{ // Sliding on four locked wheels until it stands.
            const float kept=speed>0?std::max(0.f,speed-8.5f*dt)/speed:0.f;c.velocityX*=kept;c.velocityZ*=kept;speed*=kept;
            if(speed>2){c.velocityX+=out.x*2.4f*dt;c.velocityZ+=out.z*2.4f*dt;} // He stays on the rail.
            c.yaw=wrapAngle(c.yaw+c.spin*dt);c.spin*=speed>1.f?.975f:.88f;c.lean*=.94f;
        }
        c.position=c.position+Vec3{c.velocityX*dt,0,c.velocityZ*dt};if(c.quiet>0)--c.quiet;
        // The rails run along both edges of the road.
        for(const float wall:{1.f,-1.f}){
            const Vec3 to=right(along)*wall;const float turn=wrapAngle(c.yaw-along);
            const float reach=std::abs(std::cos(turn))*halfWide+std::abs(std::sin(turn))*halfLong;
            const float edge=storyWall(road.center,to,road.width*.5f),over=dot(c.position-road.center,to)+reach-edge;
            if(over<=0)continue;
            c.position=c.position-to*over;
            const float into=c.velocityX*to.x+c.velocityZ*to.z;if(into<=0)continue;
            const float back=into*(c.hard?1.22f:1.15f);c.velocityX-=to.x*back;c.velocityZ-=to.z*back;
            const float scrape=c.hit?.9f:.74f;c.velocityX*=scrape;c.velocityZ*=scrape;
#if defined(IDAS3_STORY_TEST)
            if(!c.hit)std::cout<<"  crash wall "<<edge<<" into "<<into<<" at frame "<<c.frame<<std::endl;
#endif
            if(!c.hit||(into>1.5f&&c.quiet==0)){
                audio.playRaceCue(2,c.hit?1:2);if(!c.hit)audio.playRaceCue(2,4);
                c.jolt=c.hit?.6f:1.f;c.quiet=20;++c.hits;
                // The rail throws the nose back across the road, and the tail comes round.
                if(!c.hit)c.spin=-c.side*(c.hard?4.4f:2.9f);else c.spin*=.55f;
            }
            c.hit=true;
        }
        c.position.y=storyRoadHeight(c.position,c.position.y);
        const auto height=[&](Vec3 at){return storyRoadHeight(c.position+at,c.position.y);};
        const Vec3 ahead=forward(c.yaw)*1.25f,beside=right(c.yaw)*.72f;
        const float slope=std::atan2(height(ahead)-height(ahead*-1.f),2.5f),tilt=std::atan2(height(beside)-height(beside*-1.f),1.44f);
        c.jolt*=.93f;const float shake=c.jolt*std::sin(float(c.frame)*.55f);
        rivalVehicle.position=c.position;rivalVehicle.yaw=c.yaw;rivalVehicle.speed=speed;rivalVehicle.brake=1;
        rivalPitch=storyCrashPitch*slope+shake*.02f;rivalRoll=storyCrashRoll*tilt+c.lean+shake*.05f;
        rivalWheels.steeringRadians=c.hit?.35f*c.side:-.5f*c.side;
        rivalBodyWorld=rivalBody.update(presentedSession().collision(),unsigned(loadedRivalCar),rivalVehicle.position);
        // Lamps, smoke and shadows read the published car.
        c.actor=presentedSession().publishedActors().secondary0C8FF430;
        const auto put=[&](unsigned offset,float value){c.actor.at(offset/4)=std::bit_cast<std::uint32_t>(value);};
        put(0,c.position.x);put(4,c.position.y);put(8,c.position.z);put(24,-rivalPitch);put(28,wrapAngle(c.yaw-pi));put(32,-rivalRoll);c.actor[92/4]|=1u;
        // The camera follows along the middle of the road and closes in as he stops.
        c.previousEye=c.eye;c.watch+=std::clamp(road.distance-(c.hit?6.f:8.5f)-c.watch,0.f,.55f);
        const auto from=sampleRaceDistance(c.watch);const Vec3 eye=from.center-right(std::atan2(from.tangent.x,from.tangent.z))*(c.side*1.1f)+Vec3{0,2.1f,0};
        c.eye=c.frame==0?eye:c.eye+(eye-c.eye)*.25f;if(c.frame==0)c.previousEye=c.eye;
#if defined(IDAS3_STORY_TEST)
        if(c.frame%6==0&&c.frame<=StoryCrash::length)std::cout<<"  crash "<<c.frame<<" kmh "<<speed*3.6f<<" off "<<dot(c.position-road.center,out)<<" half "<<road.width*.5f<<" turn "<<wrapAngle(c.yaw-along)*180/pi<<" hits "<<c.hits<<" slope "<<slope<<" tilt "<<tilt<<" y "<<c.position.y-road.center.y<<" eye "<<length(c.eye-c.position)<<std::endl;
#endif
        ++c.frame;
    }
    void placeStoryCrashCamera(Vec3& camera,Vec3& target,float at){
        camera=lerp(storyCrash.previousEye,storyCrash.eye,at);
        target=lerp(previousRival.position,rivalVehicle.position,at)+Vec3{0,.6f,0};
        renderer.cameraUp={0,1,0};renderer.projectionAspect=0;renderer.nearClip=.15f;renderer.verticalFieldOfView=ChaseCamera::verticalFieldOfView;
    }
