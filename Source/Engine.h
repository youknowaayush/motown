#pragma once
#include <juce_core/juce_core.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <cmath>
#include <cstdint>

namespace motown
{
struct EP   // engine parameters, filled from the plugin parameters once per block
{
    float bell=.62f,bite=.5f,warm=.6f,chor=.55f,space=.35f,glue=.3f,vol=.7f,lb=.8f,lw=.8f,
          r1=14,r2=7,rb=1,td=.06f,bd=.5f,ad=2.2f,vc=1.6f,vfm=.5f,ks=.5f,det=.8f,th=.5f,att=.004f,
          wow=.35f,hiss=.25f,bias=.4f,comp=.3f,eql=0,eqa=0,cr=.7f,cd=.003f,sus=.25f,dmp=.5f;
    int model=0,feel=0; bool tape=false,ips30=false,mlb=false,mlw=false;
};

struct ModelDef { float bell,rel,tone,ch,th; };
constexpr ModelDef MD[3] = { {1.f,.28f,11000.f,1.f,1.f}, {.9f,.3f,9500.f,1.f,1.f}, {.55f,1.3f,2800.f,1.5f,1.8f} };
constexpr float FBell[3] = { 1.15f,1.f,.8f }, FTone[3] = { 18000.f,18000.f,9000.f };

struct SineTable
{
    static constexpr int N = 4096; float t[N+1];
    SineTable() { for (int i=0;i<=N;++i) t[i]=(float)std::sin(2.0*juce::MathConstants<double>::pi*i/N); }
    inline float operator()(float ph) const { ph-=std::floor(ph); const float x=ph*N; const int i=(int)x; const float f=x-(float)i; return t[i]+(t[i+1]-t[i])*f; }
};

struct Voice
{
    bool active=false, rel=false; int note=0; uint64_t ord=0;
    float f=440, gl=.7f, gr=.7f;
    float pB=0,pMB=0,p2=0,p4=0,pA=0,pA1=0,pA2=0;
    float rB=1,rMB=1,r2=2,r4=4,rA=1,rA1=14,rA2=7;
    float ampB=0,ampA=0,bloom=0,dB=0,d1=0,d2=0;
    float decB=1,decA=1,decBloom=1,decDB=1,decD1=1,decD2=1;
    float pkB=0,pkA=0,pkBloom=0,c2g=0;
    int n=0,attN=1,attAN=1,blN=1,maxAge=0;
    float relG=1, relDec=1;
};

class Engine
{
public:
    void prepare (double sampleRate, int maxBlock);
    void setParams (const EP& p) { ep = p; }
    void noteOn (int note, float vel);
    void noteOff (int note, bool quiet = false);
    void allNotesOff();
    void triggerZip() { zipPos = 0; }
    void render (float* outL, float* outR, int num);
    float rmsL=0, rmsR=0, bass=0;

private:
    static constexpr int NV = 96, MAXHELD = 24;
    struct Th { int rem=0; float lp=0,a=0,g=0; };
    struct Sm { float v=0,t=0; inline float step (float k) { v+=(t-v)*k; return v; } };

    float rnd() { rs ^= rs<<13; rs ^= rs>>17; rs ^= rs<<5; return (float)(rs & 0xFFFFFF)/16777216.f; }
    float frand() { return rnd()*2.f-1.f; }
    void thump (float gain, float freq);
    void startVoice (Voice& v, int note, float vel, float cents, float pan);
    void killNote (int note);
    int allocVoice();
    void updateFilters();
    void renderVoices (int num);

    EP ep;
    SineTable S;
    double sr = 48000.0; int maxBlock = 512;
    std::array<Voice,NV> voices;
    int heldA[128], heldB[128]; uint64_t heldOrd[128]; int heldCount = 0; uint64_t ordCounter = 0;
    std::array<Th,8> th;
    uint32_t rs = 2463534242u;

    juce::AudioBuffer<float> work, wet;
    juce::dsp::IIR::Filter<float> toneL, toneR, eqLL, eqLR, eqHL, eqHR, bumpL, bumpR, lpL, lpR, zipBp;
    juce::dsp::Convolution conv { juce::dsp::Convolution::NonUniform { 512 } };
    juce::dsp::Compressor<float> comp;
    juce::dsp::Limiter<float> limiter;
    std::vector<float> chD[2], wowD[2]; int chW = 0, wowW = 0; float chPh[2] = {0,0}, wowPh1 = 0, wowPh2 = 0;
    Sm smMaster, smRv, smCh, smPre, smPo, smDry, smWet, smTg, smHiss, smWow;
    float hissLp = 0, bassLp = 0, levelGate = 0;
    float lastTone=-1,lastEql=-999,lastEqa=-999,lastBump=-999,lastLp=-1,lastComp=-1;
    int zipPos = 1 << 30; float zipPh = 0;
    float kSm = .01f;
};
}
