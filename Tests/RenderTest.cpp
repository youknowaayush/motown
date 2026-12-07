// Offline checks of the engine: finite output, headroom, clash and harshness metrics, WAV dumps.
#include "../Source/Engine.h"
#include <cstdio>
using namespace motown;
static void wav (const char* path, const std::vector<float>& L, const std::vector<float>& R, int sr)
{ FILE* f = fopen (path, "wb"); uint32_t n = (uint32_t) L.size(), dl = n * 4, v;
  fwrite ("RIFF",1,4,f); v = 36 + dl; fwrite (&v,4,1,f); fwrite ("WAVEfmt ",1,8,f); v = 16; fwrite (&v,4,1,f);
  uint16_t a = 1, c = 2, b = 16; fwrite (&a,2,1,f); fwrite (&c,2,1,f); v = (uint32_t) sr; fwrite (&v,4,1,f); v = sr * 4; fwrite (&v,4,1,f); a = 4; fwrite (&a,2,1,f); fwrite (&b,2,1,f);
  fwrite ("data",1,4,f); fwrite (&dl,4,1,f);
  for (uint32_t i = 0; i < n; ++i) { int16_t s[2] = { (int16_t) (juce::jlimit (-1.f, 1.f, L[i]) * 32000), (int16_t) (juce::jlimit (-1.f, 1.f, R[i]) * 32000) }; fwrite (s,2,2,f); } fclose (f); }
int main()
{
    int fails = 0; const int sr = 48000;
    struct Case { const char* name; int model, feel; bool tape; std::vector<int> notes; float vel; };
    const std::vector<Case> cases = {
        { "single_C4", 0, 0, false, { 60 }, .8f }, { "maj9_big", 0, 0, false, { 48,55,59,62,64,71 }, .95f },
        { "m11_double", 1, 1, false, { 45,52,55,60,62,67,72 }, .95f }, { "velvet_13", 2, 2, true, { 43,53,59,62,64,69,76 }, 1.f },
        { "cluster_hard", 0, 0, false, { 60,61,62,63,64,65,66,67,68,69 }, 1.f } };
    for (auto& cs : cases)
    {
        Engine e; e.prepare (sr, 512); EP p; p.model = cs.model; p.feel = cs.feel; p.tape = cs.tape; e.setParams (p);
        for (int n : cs.notes) e.noteOn (n, cs.vel);
        std::vector<float> L, R; std::vector<float> bl (512), br (512);
        for (int b = 0; b < sr * 4 / 512; ++b) { if (b == sr * 2 / 512) for (int n : cs.notes) e.noteOff (n); e.render (bl.data(), br.data(), 512); L.insert (L.end(), bl.begin(), bl.end()); R.insert (R.end(), br.begin(), br.end()); }
        double peak = 0, hf = 0, tot = 1e-12; bool bad = false; float prev = 0, prev2 = 0;
        for (size_t i = 0; i < L.size(); ++i) { const float x = L[i]; if (! std::isfinite (x)) bad = true; peak = std::max (peak, (double) std::abs (x)); const float hp = x - 2*prev + prev2; hf += hp*hp; tot += x*x; prev2 = prev; prev = x; }
        const double hfRatio = hf / tot; const double tailRms = [&] { double s = 0; for (size_t i = L.size() - 4800; i < L.size(); ++i) s += L[i]*L[i]; return std::sqrt (s / 4800); }();
        std::printf ("%-14s peak %.3f  hf/total %.4f  tail rms %.5f  %s\n", cs.name, peak, hfRatio, tailRms, bad ? "NAN" : "ok");
        if (bad || peak > .9) { ++fails; std::printf ("  FAIL: nan or no headroom\n"); }
        wav ((std::string ("/tmp/motown_") + cs.name + ".wav").c_str(), L, R, sr);
    }
    // polyphony: 40 held notes must neither crash nor exceed the limiter
    { Engine e; e.prepare (sr, 480); EP p; e.setParams (p); for (int n = 36; n < 76; ++n) e.noteOn (n, 1.f); std::vector<float> a (480), b (480); double pk = 0;
      for (int i = 0; i < 400; ++i) { e.render (a.data(), b.data(), 480); for (float x : a) pk = std::max (pk, (double) std::abs (x)); }
      std::printf ("40 notes held, peak %.3f %s\n", pk, pk <= .9 ? "ok" : "FAIL"); if (pk > .9) ++fails; }
    std::printf (fails ? "RESULT: FAIL\n" : "RESULT: PASS\n"); return fails;
}
