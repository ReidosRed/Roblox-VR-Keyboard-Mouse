#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include "openvr_driver.h"
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <cwchar>
#include <mutex>
#include <thread>
using namespace vr;
using Clock = std::chrono::steady_clock;

// World coordinates in metres. Negative Z is forward.
struct Hand {
    double x, y=1.25, z=-0.42, yaw=0, pitch=0, roll=0;
    bool grab=false;
};
struct Controls {
    double x=0, y=1.64, z=0, yaw=0, pitch=0;
    double pendingYaw=0, pendingPitch=0;
    Hand hands[2]={{-0.26},{0.26}};
    unsigned selected=2;
    unsigned quickGrab=0;
    bool crouched=false;
} state;
bool down(int key){ return (GetAsyncKeyState(key)&0x8000)!=0; }

struct Press {
    bool held=false;
    bool update(bool downNow){
        bool pressed=downNow && !held;
        held=downNow;
        return pressed;
    }
};

struct MoveDirection {
    double side, forward;
};

MoveDirection movementKeys(){
    double side=down('D')-down('A'), forward=down('W')-down('S');
    constexpr double diagonalScale=.7071067811865476;
    if(side && forward){side*=diagonalScale;forward*=diagonalScale;}
    return {side,forward};
}

bool robloxFocused=false;
bool gameFocused(){
    static HWND last=nullptr;
    static DWORD lastPid=0;
    static bool match=false;
    HWND win=GetForegroundWindow();
    DWORD pid=0;
    GetWindowThreadProcessId(win,&pid);
    if(win==last && pid==lastPid) return match;
    last=win; lastPid=pid; match=false; robloxFocused=false;
    HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
    if(process){
        wchar_t path[1024]; DWORD size=1024;
        if(QueryFullProcessImageNameW(process,0,path,&size)){
            auto name=wcsrchr(path,L'\\');
            robloxFocused=name && _wcsicmp(name+1,L"RobloxPlayerBeta.exe")==0;
            match=robloxFocused || (name && _wcsicmp(name+1,L"JobSimulator.exe")==0);
        }
        CloseHandle(process);
    }
    return match;
}
void turnHead(double angle){
    state.yaw+=angle;
    if(!robloxFocused || angle==0)return;
    double c=cos(angle), s=sin(angle);
    for(auto &hand:state.hands){
        double x=hand.x-state.x, z=hand.z-state.z;
        hand.x=state.x+c*x+s*z;
        hand.z=state.z-s*x+c*z;
        hand.yaw+=angle;
    }
}
void advanceLook(double fraction){
    auto take=[fraction](double& pending){
        double delta=std::abs(pending)<.00001 ? pending : pending*fraction;
        pending-=delta;
        return delta;
    };
    turnHead(take(state.pendingYaw));
    state.pitch+=take(state.pendingPitch);
}

void moveMouse(long dx,long dy,double wheel,unsigned mask,bool rotate,bool precise){
    double scale=precise ? .40 : 1.;
    if(!mask){
        state.pendingYaw-=dx*.0025*scale;
        double requestedPitch=state.pitch+state.pendingPitch-dy*.0025*scale;
        state.pendingPitch=std::clamp(requestedPitch,-1.48,1.48)-state.pitch;
        return;
    }
    advanceLook(1.);
    state.selected=mask;
    double c=cos(state.yaw),s=sin(state.yaw);
    for(int i=0;i<2;i++) if(mask&(1<<i)){
        auto &h=state.hands[i];
        if(rotate){
            h.yaw-=dx*.006*scale;
            h.pitch-=dy*.006*scale;
            h.roll+=wheel*.174533*scale; // Ten degrees per wheel notch at normal speed.
        }
        else{
            h.x=std::clamp(h.x+(c*dx*.002-s*wheel*.08)*scale,state.x-1.6,state.x+1.6);
            h.z=std::clamp(h.z-(s*dx*.002+c*wheel*.08)*scale,state.z-1.6,state.z+1.6);
            double standingOffset=1.64-state.y;
            h.y=std::clamp(h.y-dy*.002*scale,0.03+standingOffset,2.6+standingOffset);
        }
    }
}

void recallHands(){
    double c=cos(state.yaw),s=sin(state.yaw);
    const Controls resting{};
    for(int i=0;i<2;i++)if(state.selected&(1<<i)){
        auto &hand=state.hands[i];
        bool grabbed=hand.grab;
        hand=resting.hands[i];
        hand.x=state.x+c*resting.hands[i].x+s*resting.hands[i].z;
        hand.z=state.z-s*resting.hands[i].x+c*resting.hands[i].z;
        hand.yaw=state.yaw;
        hand.grab=grabbed;
    }
}
DriverPose_t makePose(int device){
    DriverPose_t p{};
    p.qWorldFromDriverRotation.w=p.qDriverFromHeadRotation.w=1;
    p.result=TrackingResult_Running_OK;
    p.poseIsValid=p.deviceIsConnected=true;
    double yaw=state.yaw,pitch=state.pitch,roll=0;
    p.vecPosition[0]=state.x; p.vecPosition[1]=state.y; p.vecPosition[2]=state.z;
    if(device){
        const auto &h=state.hands[device-1];
        yaw=h.yaw; pitch=h.pitch; roll=h.roll;
        p.vecPosition[0]=h.x; p.vecPosition[1]=std::max(.03,h.y+state.y-1.64); p.vecPosition[2]=h.z;
    }
    double cy=cos(yaw/2),sy=sin(yaw/2),cp=cos(pitch/2),sp=sin(pitch/2);
    double cr=cos(roll/2),sr=sin(roll/2);
    p.qRotation={cy*cp*cr+sy*sp*sr, cy*sp*cr+sy*cp*sr,
                 sy*cp*cr-cy*sp*sr, cy*cp*sr-sy*sp*cr};
    return p;
}

class Display final: public IVRDisplayComponent, public IVRVirtualDisplay {
    static constexpr uint32_t eyeSize=1440;
    Clock::time_point start=Clock::now();
    double elapsed() const {return std::chrono::duration<double>(Clock::now()-start).count();}
public:
    void GetWindowBounds(int32_t*x,int32_t*y,uint32_t*w,uint32_t*h) override {*x=*y=0;*w=2*eyeSize;*h=eyeSize;}
    bool IsDisplayOnDesktop() override {return false;}
    bool IsDisplayRealDisplay() override {return false;}
    void GetRecommendedRenderTargetSize(uint32_t*w,uint32_t*h) override {*w=*h=eyeSize;}
    void GetEyeOutputViewport(EVREye eye,uint32_t*x,uint32_t*y,uint32_t*w,uint32_t*h) override {*x=eye==Eye_Left?0:eyeSize;*y=0;*w=*h=eyeSize;}
    void GetProjectionRaw(EVREye,float*l,float*r,float*t,float*b) override {*l=*t=-1;*r=*b=1;}
    DistortionCoordinates_t ComputeDistortion(EVREye,float u,float v) override {return {{u,v},{u,v},{u,v}};}
    bool ComputeInverseDistortion(HmdVector2_t*p,EVREye,uint32_t,float u,float v) override {*p={{u,v}};return true;}
    // The game renders its own monitor view. Supply virtual scanout timing.
    void Present(const PresentInfo_t*,uint32_t) override {}
    void WaitForPresent() override {
        double next=(floor(elapsed()*60)+1)/60;
        std::this_thread::sleep_until(start+std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(next)));
    }
    bool GetTimeSinceLastVsync(float*seconds,uint64_t*frame) override {
        double t=elapsed(); *frame=static_cast<uint64_t>(t*60); *seconds=float(t-double(*frame)/60);return true;
    }
};
const char room[]=R"({"jsonid":"chaperone_info","version":5,"time":"2026-12-06T00:00:00Z","universes":[{
  "universeID":"448280","play_area":[2.5,2.5],
  "collision_bounds":[
    [[-1.25,0,-1.25],[-1.25,2,-1.25],[1.25,2,-1.25],[1.25,0,-1.25]],
    [[1.25,0,-1.25],[1.25,2,-1.25],[1.25,2,1.25],[1.25,0,1.25]],
    [[1.25,0,1.25],[1.25,2,1.25],[-1.25,2,1.25],[-1.25,0,1.25]],
    [[-1.25,0,1.25],[-1.25,2,1.25],[-1.25,2,-1.25],[-1.25,0,-1.25]]
  ],
  "standing":{"yaw":0,"translation":[0,0,0]},"seated":{"yaw":0,"translation":[0,1.64,0]}
}]})";
class Device final: public ITrackedDeviceServerDriver {
    int slot;
    TrackedDeviceIndex_t index=k_unTrackedDeviceIndexInvalid;
    Display display;
    VRInputComponentHandle_t trigger{},click{},use{},menu{},haptic{},presence{},padX{},padY{},padTouch{},padClick{};
    std::mutex lock;
    DriverPose_t pose;
public:
    explicit Device(int n):slot(n),pose(makePose(n)){}
    EVRInitError Activate(uint32_t id) override {
        index=id;
        auto p=VRProperties();
        auto c=p->TrackedDeviceToPropertyContainer(id);
        p->SetStringProperty(c,Prop_TrackingSystemName_String,"jobmouse");
        p->SetStringProperty(c,Prop_ModelNumber_String,slot?"Vive Controller MV":"JobMouse Monitor");
        p->SetUint64Property(c,Prop_CurrentUniverseId_Uint64,448280);
        if(!slot){
            p->SetStringProperty(c,Prop_ControllerType_String,"vive");
            p->SetStringProperty(c,Prop_DriverProvidedChaperoneJson_String,room);
            p->SetFloatProperty(c,Prop_UserIpdMeters_Float,.064f);
            p->SetFloatProperty(c,Prop_DisplayFrequency_Float,60);
            p->SetFloatProperty(c,Prop_SecondsFromVsyncToPhotons_Float,.011f);
            p->SetBoolProperty(c,Prop_IsOnDesktop_Bool,false);
            p->SetBoolProperty(c,Prop_HasDisplayComponent_Bool,true);
            p->SetBoolProperty(c,Prop_HasVirtualDisplayComponent_Bool,true);
            p->SetBoolProperty(c,Prop_ReportsTimeSinceVSync_Bool,true);
            p->SetBoolProperty(c,Prop_ContainsProximitySensor_Bool,true);
            VRDriverInput()->CreateBooleanComponent(c,"/proximity",&presence);
            VRDriverInput()->UpdateBooleanComponent(presence,true,0);
        } else {
            p->SetStringProperty(c,Prop_ControllerType_String,"vive_controller");
            p->SetStringProperty(c,Prop_InputProfilePath_String,"{htc}/input/vive_controller_profile.json");
            p->SetStringProperty(c,Prop_RenderModelName_String,"vr_controller_vive_1_5");
            p->SetInt32Property(c,Prop_ControllerRoleHint_Int32,slot==1?TrackedControllerRole_LeftHand:TrackedControllerRole_RightHand);
            auto input=VRDriverInput();
            input->CreateScalarComponent(c,"/input/trigger/value",&trigger,VRScalarType_Absolute,VRScalarUnits_NormalizedOneSided);
            input->CreateBooleanComponent(c,"/input/trigger/click",&click);
            input->CreateBooleanComponent(c,"/input/grip/click",&use);
            input->CreateBooleanComponent(c,"/input/application_menu/click",&menu);
            input->CreateScalarComponent(c,"/input/trackpad/x",&padX,VRScalarType_Absolute,VRScalarUnits_NormalizedTwoSided);
            input->CreateScalarComponent(c,"/input/trackpad/y",&padY,VRScalarType_Absolute,VRScalarUnits_NormalizedTwoSided);
            input->CreateBooleanComponent(c,"/input/trackpad/touch",&padTouch);
            input->CreateBooleanComponent(c,"/input/trackpad/click",&padClick);
            input->CreateHapticComponent(c,"/output/haptic",&haptic);
        }
        return VRInitError_None;
    }
    void Deactivate() override {index=k_unTrackedDeviceIndexInvalid;}
    void EnterStandby() override {}
    void* GetComponent(const char* name) override {
        if(!slot && !strcmp(name,IVRDisplayComponent_Version)) return static_cast<IVRDisplayComponent*>(&display);
        if(!slot && !strcmp(name,IVRVirtualDisplay_Version)) return static_cast<IVRVirtualDisplay*>(&display);
        return nullptr;
    }
    void DebugRequest(const char*,char*out,uint32_t len) override {if(len)*out=0;}
    DriverPose_t GetPose() override {std::lock_guard<std::mutex> guard(lock);return pose;}
    void frame(bool active,double dt,MoveDirection movement){
        if(index==k_unTrackedDeviceIndexInvalid)return;
        auto next=makePose(slot);
        {std::lock_guard<std::mutex> guard(lock);
            if(dt>.0001 && dt<.1) for(int k=0;k<3;k++)
                next.vecVelocity[k]=std::clamp((next.vecPosition[k]-pose.vecPosition[k])/dt,-8.,8.);
            pose=next;
        }
        VRServerDriverHost()->TrackedDevicePoseUpdated(index,next,sizeof(next));
        if(slot){
            unsigned hand=1u<<(slot-1);
            bool selected=active && (state.selected&hand);
            bool held=state.hands[slot-1].grab || (state.quickGrab&hand);
            auto input=VRDriverInput();
            bool locomotion=active && robloxFocused && slot==1;
            float x=locomotion ? float(movement.side) : 0.f;
            float y=locomotion ? float(movement.forward) : 0.f;
            bool padPressed=x || y || (active && robloxFocused && slot==2 && down(VK_SPACE));
            input->UpdateScalarComponent(padX,x,0);
            input->UpdateScalarComponent(padY,y,0);
            input->UpdateBooleanComponent(padTouch,padPressed,0);
            input->UpdateBooleanComponent(padClick,padPressed,0);
            input->UpdateScalarComponent(trigger,held?1.f:0.f,0);
            input->UpdateBooleanComponent(click,held,0);
            input->UpdateBooleanComponent(use,selected && down('F'),0);
            input->UpdateBooleanComponent(menu,selected && down('M'),0);
        }
    }
};

class Provider final: public IServerTrackedDeviceProvider {
    Device head{0},left{1},right{2};
    HWND mouseWindow=nullptr;
    Press pauseKey,precisionKey,crouchKey,turnKey,recenterKey,grabKey,quickGrabKey,recallKey;
    bool paused=false,precise=false,wasActive=false;
    unsigned mask=0;
    Clock::time_point previous=Clock::now();
    void readMouse(bool active){
        if(!mouseWindow){
            mouseWindow=CreateWindowExW(0,L"STATIC",L"JobMouseVR",0,0,0,0,0,HWND_MESSAGE,nullptr,GetModuleHandleW(nullptr),nullptr);
            RAWINPUTDEVICE device{1,2,RIDEV_INPUTSINK,mouseWindow};
            if(!mouseWindow || !RegisterRawInputDevices(&device,1,sizeof(device))){
                VRDriverLog()->Log("JobMouse: raw mouse registration failed");
                if(mouseWindow) DestroyWindow(mouseWindow);
                mouseWindow=nullptr;return;
            }
        }
        MSG msg;
        while(PeekMessageW(&msg,mouseWindow,WM_INPUT,WM_INPUT,PM_REMOVE)){
            RAWINPUT raw{}; UINT bytes=sizeof(raw);
            if(active && GetRawInputData(reinterpret_cast<HRAWINPUT>(msg.lParam),RID_INPUT,&raw,&bytes,sizeof(RAWINPUTHEADER))==sizeof(raw)
                    && raw.header.dwType==RIM_TYPEMOUSE){
                auto &m=raw.data.mouse;
                if(m.usButtonFlags&RI_MOUSE_LEFT_BUTTON_DOWN)mask|=1;
                if(m.usButtonFlags&RI_MOUSE_RIGHT_BUTTON_DOWN)mask|=2;
                if(m.usButtonFlags&RI_MOUSE_LEFT_BUTTON_UP)mask&=~1u;
                if(m.usButtonFlags&RI_MOUSE_RIGHT_BUTTON_UP)mask&=~2u;
                double wheel=(m.usButtonFlags&RI_MOUSE_WHEEL)?static_cast<SHORT>(m.usButtonData)/120.:0;
                if(!(m.usFlags&MOUSE_MOVE_ABSOLUTE))moveMouse(m.lLastX,m.lLastY,wheel,mask,down(VK_SHIFT),precise);
            }
            DispatchMessageW(&msg);
        }
        if(!active)mask=0;
        else if(mask)state.selected=mask;
    }
public:
    EVRInitError Init(IVRDriverContext*context) override {
        VR_INIT_SERVER_DRIVER_CONTEXT(context);
        auto host=VRServerDriverHost();
        if(!host->TrackedDeviceAdded("JobMouse-HMD",TrackedDeviceClass_HMD,&head) ||
           !host->TrackedDeviceAdded("JobMouse-Left",TrackedDeviceClass_Controller,&left) ||
           !host->TrackedDeviceAdded("JobMouse-Right",TrackedDeviceClass_Controller,&right)) return VRInitError_Driver_Failed;
        return VRInitError_None;
    }
    const char*const* GetInterfaceVersions() override {return k_InterfaceVersions;}
    void Cleanup() override {
        if(mouseWindow){RAWINPUTDEVICE d{1,2,RIDEV_REMOVE,nullptr};RegisterRawInputDevices(&d,1,sizeof(d));DestroyWindow(mouseWindow);mouseWindow=nullptr;}
        VR_CLEANUP_SERVER_DRIVER_CONTEXT();
    }
    void RunFrame() override {
        auto now=Clock::now(); double dt=std::chrono::duration<double>(now-previous).count();previous=now;
        bool focused=gameFocused();
        if(pauseKey.update(down(VK_F8)) && focused)paused=!paused;
        bool active=focused && !paused;
        if(precisionKey.update(down(VK_F6)) && active)precise=!precise;
        if(active && !wasActive)mask=(down(VK_LBUTTON)?1u:0u)|(down(VK_RBUTTON)?2u:0u);
        wasActive=active;
        readMouse(active);
        bool crouch=crouchKey.update(down('C'));
        bool turn=turnKey.update(down('R'));
        bool recenter=recenterKey.update(down('T'));
        bool grab=grabKey.update(down('E'));
        bool quickGrab=quickGrabKey.update(down('Q'));
        bool recall=recallKey.update(down(VK_END));
        bool discontinuity=false;
        MoveDirection movement{};
        if(active){
            if(!mask){
                if(down('1'))state.selected=1;
                if(down('2'))state.selected=2;
            }
            double elapsed=std::min(dt,.05);
            // Let the camera settle quickly between raw mouse events.
            advanceLook(-std::expm1(-elapsed/.012));
            if(crouch)state.crouched=!state.crouched;
            if(grab)for(int i=0;i<2;i++)if(state.selected&(1<<i))state.hands[i].grab=!state.hands[i].grab;
            if(quickGrab)state.quickGrab=state.selected;
            if(turn && robloxFocused){
                advanceLook(1.);
                turnHead(3.141592653589793);
                discontinuity=true;
            }
            if(robloxFocused ? recenter : turn){
                state=Controls{};
                discontinuity=true;
            }
            if(recall){
                recallHands();
                discontinuity=true;
            }
            bool lower=state.crouched || down(VK_CONTROL);
            double targetHeight=lower?.90:1.64;
            state.y+=std::clamp(targetHeight-state.y,-elapsed*2.8,elapsed*2.8);
            double twist=(down('X')-down('Z'))*elapsed*(precise?.88:2.2);
            for(int i=0;i<2;i++)if(state.selected&(1<<i)){
                auto &hand=state.hands[i];
                hand.roll+=twist;
                if(down(VK_HOME)){hand.yaw=state.yaw;hand.pitch=hand.roll=0;}
            }
            double step=robloxFocused ? 0. : elapsed*(lower?.55:.9);
            movement=movementKeys();
            auto [side,forward]=movement;
            double dx=std::clamp(state.x+step*(side*cos(state.yaw)-forward*sin(state.yaw)),-1.2,1.2)-state.x;
            double dz=std::clamp(state.z-step*(side*sin(state.yaw)+forward*cos(state.yaw)),-1.2,1.2)-state.z;
            state.x+=dx;state.z+=dz;
            for(auto &h:state.hands){h.x+=dx;h.z+=dz;}
        } else {
            state.pendingYaw=state.pendingPitch=0;
        }
        if(!active || !quickGrabKey.held)state.quickGrab=0;
        double velocityInterval=discontinuity?0.:dt;
        head.frame(active,velocityInterval,movement);
        left.frame(active,velocityInterval,movement);
        right.frame(active,velocityInterval,movement);
    }
    bool ShouldBlockStandbyMode() override{return false;}
    void EnterStandby() override{}
    void LeaveStandby() override{}
};
extern "C" __declspec(dllexport) void* HmdDriverFactory(const char* name,int* error){
    if(!strcmp(name,IServerTrackedDeviceProvider_Version)){static Provider provider;return &provider;}
    if(error)*error=VRInitError_Init_InterfaceNotFound;
    return nullptr;
}
