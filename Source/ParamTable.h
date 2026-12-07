#pragma once
#include <array>
namespace motown
{
struct PDef { const char* id; const char* name; float mn, mx, df; };
inline const std::array<PDef, 35>& paramTable()
{
    static const std::array<PDef, 35> t = {{
        {"bell","Bell Chime",0,1,.62f},{"bite","Glass Bite",0,1,.5f},{"warm","Body Warmth",0,1,.6f},{"chor","Stereo Chorus",0,1,.55f},{"space","Westlake Space",0,1,.35f},
        {"glue","Tape Glue",0,1,.3f},{"vol","Master",0,1,.7f},{"lb","Bell Layer",0,1,.8f},{"lw","Body Layer",0,1,.8f},{"r1","Tine Ratio A",2,16,14},{"r2","Tine Ratio B",2,16,7},
        {"rb","Body Ratio",.5f,4,1},{"td","Tine Decay",.02f,.2f,.06f},{"bd","Body Decay",.2f,2,.5f},{"ad","Piano Decay",.6f,6,2.2f},{"vc","Velocity Curve",1,2.4f,1.6f},
        {"vfm","Velocity to FM",0,1,.5f},{"ks","Key Scaling",0,1,.5f},{"det","Micro-Detune",0,3,.8f},{"th","Key Thump",0,1,.5f},{"att","Attack",.001f,.05f,.004f},
        {"wow","Wow and Flutter",0,1,.35f},{"hiss","Tape Hiss",0,1,.25f},{"bias","Bias Trim",0,1,.4f},{"comp","1176 Comp",0,1,.3f},{"eql","Pultec Low",-8,8,0},{"eqa","Pultec Air",-8,8,0},
        {"cr","Chorus Rate",.2f,2,.7f},{"cd","Chorus Depth",.001f,.006f,.003f},{"sus","Sustain Bloom",0,1,.25f},{"dmp","Damper Tail",0,1,.5f},
        {"stm","Chord Strum",0,40,12},{"hum","Humanise",0,30,14},{"swa","Swing Amount",0,1,.5f},{"den","Melody Density",0,1,.6f} }};
    return t;
}
}
