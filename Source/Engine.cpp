#include "Engine.h"
using namespace motown;
using juce::jlimit;


void Engine::prepare (double sampleRate, int mb)
{
    sr = sampleRate; maxBlock = juce::jmax (64, mb);
    for (auto& v : voices) v = Voice();
    for (int i=0;i<128;++i) { heldA[i]=heldB[i]=-1; heldOrd[i]=0; }
    heldCount = 0; for (auto& t : th) t = Th();
    work.setSize (2, maxBlock); wet.setSize (2, maxBlock);
    juce::dsp::ProcessSpec spec { sr, (juce::uint32) maxBlock, 2 };
    conv.prepare (spec); comp.prepare (spec); limiter.prepare (spec);
    limiter.setThreshold (-3.f); limiter.setRelease (120.f);
    for (auto* f : { &toneL,&toneR,&eqLL,&eqLR,&eqHL,&eqHR,&bumpL,&bumpR,&lpL,&lpR,&zipBp }) { f->prepare ({ sr, (juce::uint32) maxBlock, 1 }); f->reset(); }
    zipBp.coefficients = juce::dsp::IIR::Coefficients<float>::makePeakFilter (sr, 1800.0, .8f, 1.f);
    // procedural chamber: decorrelated, darkening noise tail, the same recipe as the browser build
    {
        const int n = (int) (sr * 1.9); juce::AudioBuffer<float> ir (2, n);
        for (int c=0;c<2;++c) { auto* d = ir.getWritePointer (c); float lp = 0;
            for (int i=0;i<n;++i) { const float t = (float) i / (float) n; lp += (frand() - lp) * (.15f + .8f * (1.f - t));
                d[i] = lp * std::pow (1.f - t, 3.2f) * (i < 400 ? (float) i / 400.f : 1.f); } }
        conv.loadImpulseResponse (std::move (ir), sr, juce::dsp::Convolution::Stereo::yes, juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::no);
    }
    const int dl = (int) (sr * .06) + 8; for (int c=0;c<2;++c) { chD[c].assign ((size_t) dl, 0.f); wowD[c].assign ((size_t) dl, 0.f); }
    chW = wowW = 0; kSm = 1.f - std::exp (-1.f / (.05f * (float) sr));
    for (auto* s : { &smMaster,&smRv,&smCh,&smPre,&smPo,&smDry,&smWet,&smTg,&smHiss,&smWow }) *s = Sm();
    smPre.v = 1; smPo.v = 1; smDry.v = 1; smTg.v = 1; hissLp = bassLp = 0; levelGate = 0;
    lastTone=lastEql=lastEqa=lastBump=lastLp=lastComp=-999.f;
}

void Engine::thump (float gain, float freq)
{
    for (auto& t : th) if (t.rem <= 0) { t.rem = (int) (.04 * sr); t.g = gain; t.lp = 0; t.a = 1.f - std::exp (-2.f * juce::MathConstants<float>::pi * freq / (float) sr); return; }
}

int Engine::allocVoice()
{
    for (int i=0;i<NV;++i) if (! voices[(size_t) i].active) return i;
    int best = -1; uint64_t o = ~0ull;
    for (int i=0;i<NV;++i) if (voices[(size_t) i].rel && voices[(size_t) i].ord < o) { o = voices[(size_t) i].ord; best = i; }
    if (best < 0) for (int i=0;i<NV;++i) if (voices[(size_t) i].ord < o) { o = voices[(size_t) i].ord; best = i; }
    return best;
}

void Engine::startVoice (Voice& v, int n, float vel, float cents, float pan)
{
    const float f = 440.f * std::pow (2.f, (float) (n - 69) / 12.f);
    const float vc = std::pow (vel, ep.vc), tv = 1.f + (rnd() - .5f) * .16f;
    const float bs = 1.f + (jlimit (.25f, 1.f, (float) (n - 30) / 42.f) - 1.f) * ep.ks * 2.f;
    const float ws2 = jlimit (.5f, 1.f, 1.1f - (float) (n - 36) / 80.f);
    const auto& m = MD[ep.model];
    const float lw = ep.mlw ? 0.f : ep.lw, lb = ep.mlb ? 0.f : ep.lb;
    const float poly = jlimit (.45f, 1.f, 1.f / std::sqrt (1.f + (float) heldCount * .35f));
    auto det = [&] (float extra = 0.f) { return std::pow (2.f, (cents + (rnd() - .5f) * 2.f * ep.det + extra) / 1200.f); };
    auto dec = [&] (float tc) { return std::exp (-1.f / (juce::jmax (1e-4f, tc) * (float) sr)); };

    v = Voice(); v.active = true; v.note = n; v.f = f; v.ord = ++ordCounter;
    const float x = (pan + 1.f) * .5f; v.gl = std::cos (x * juce::MathConstants<float>::halfPi); v.gr = std::sin (x * juce::MathConstants<float>::halfPi);
    v.rB = det(); v.rMB = ep.rb * det(); v.r2 = 2.f * det(); v.r4 = 4.f * det();
    v.rA = det(); v.rA1 = ep.r1 * det(); v.rA2 = ep.r2 * det();
    // body: soft sine with a gentle FM index that decays quickly
    v.pkB = .5f * (.5f + .6f * vc) * lw; v.attN = juce::jmax (1, (int) (ep.att * (float) sr)); v.decB = dec (ep.ad * tv);
    v.dB = .6f * (.3f + .9f * vc) * (.5f + ep.vfm) * (.3f + ep.warm * .9f) * ws2 * f; v.decDB = dec (ep.bd * tv);
    v.c2g = .1f * ep.warm * lw;
    v.pkBloom = ep.sus * .08f * lw; v.blN = (int) (1.2 * sr); v.decBloom = dec (3.f);
    // tine: bell transient, band limited so high notes cannot alias
    const float lim = juce::jmin (1.f, 5500.f / (f * ep.r1));
    const float bi = .7f * vc * (.5f + ep.vfm) * (.2f + ep.bite * 1.6f) * bs * m.bell * FBell[ep.feel] * lim * poly;
    v.pkA = .5f * ep.bell * (.3f + vc) * lb * poly; v.attAN = juce::jmax (1, (int) (.003 * sr)); v.decA = dec (.3f * tv);
    v.d1 = bi * f * ep.r1 * .35f; v.decD1 = dec (ep.td * tv);
    v.d2 = bi * f * ep.r2 * .3f;  v.decD2 = dec (ep.td * 1.25f * tv);
    v.maxAge = (int) (14.0 * sr);
}

void Engine::noteOn (int n, float vel)
{
    if (n < 0 || n > 127) return;
    if (heldA[n] >= 0) noteOff (n, true);
    const bool dbl = ep.model == 1;
    const int a = allocVoice(); startVoice (voices[(size_t) a], n, vel, dbl ? -4.5f : 0.f, dbl ? -.55f : (float) (n - 65) / 60.f);
    int b = -1; if (dbl) { b = allocVoice(); startVoice (voices[(size_t) b], n, vel, 4.5f, .55f); }
    heldA[n] = a; heldB[n] = b; heldOrd[n] = ++ordCounter; ++heldCount;
    while (heldCount > MAXHELD) { int oldest = -1; uint64_t o = ~0ull; for (int i=0;i<128;++i) if (heldA[i] >= 0 && heldOrd[i] < o && i != n) { o = heldOrd[i]; oldest = i; } if (oldest < 0) break; killNote (oldest); }
    thump (.06f * ep.th * vel * MD[ep.model].th, 500.f);
}

void Engine::killNote (int n)
{
    for (int idx : { heldA[n], heldB[n] }) if (idx >= 0) { auto& v = voices[(size_t) idx]; v.rel = true; v.relDec = std::exp (-1.f / (.005f * (float) sr)); v.maxAge = v.n + (int) (.06 * sr); }
    heldA[n] = heldB[n] = -1; --heldCount;
}

void Engine::noteOff (int n, bool quiet)
{
    if (n < 0 || n > 127 || heldA[n] < 0) return;
    const float r = MD[ep.model].rel * (.4f + ep.dmp * 1.2f);
    for (int idx : { heldA[n], heldB[n] }) if (idx >= 0) { auto& v = voices[(size_t) idx]; v.rel = true; v.relDec = std::exp (-1.f / ((r * .25f) * (float) sr)); v.maxAge = v.n + (int) ((r + .2f) * (float) sr); }
    heldA[n] = heldB[n] = -1; --heldCount;
    if (! quiet) thump (.036f * ep.th, 900.f);
}

void Engine::allNotesOff() { for (int i=0;i<128;++i) noteOff (i, true); }

void Engine::updateFilters()
{
    using C = juce::dsp::IIR::Coefficients<float>;
    auto cap = [&] (double f) { return juce::jmin (f, sr * .45); };
    const float tone = juce::jmin (MD[ep.model].tone, FTone[ep.feel]);
    if (tone != lastTone) { lastTone = tone; auto c = C::makeLowPass (sr, cap (tone), .8f); toneL.coefficients = c; toneR.coefficients = c; }
    if (ep.eql != lastEql) { lastEql = ep.eql; auto c = C::makeLowShelf (sr, 80.0, .707f, juce::Decibels::decibelsToGain (ep.eql)); eqLL.coefficients = c; eqLR.coefficients = c; }
    if (ep.eqa != lastEqa) { lastEqa = ep.eqa; auto c = C::makeHighShelf (sr, cap (12000.f), .707f, juce::Decibels::decibelsToGain (ep.eqa)); eqHL.coefficients = c; eqHR.coefficients = c; }
    const float bump = ep.ips30 ? .3f : 2.5f; if (bump != lastBump) { lastBump = bump; auto c = C::makePeakFilter (sr, 75.0, .9f, juce::Decibels::decibelsToGain (bump)); bumpL.coefficients = c; bumpR.coefficients = c; }
    const float lp = ep.ips30 ? 18000.f : 12000.f; if (lp != lastLp) { lastLp = lp; auto c = C::makeLowPass (sr, cap (lp), .707f); lpL.coefficients = c; lpR.coefficients = c; }
    if (ep.comp != lastComp) { lastComp = ep.comp; comp.setThreshold (-10.f - ep.comp * 32.f); comp.setRatio (1.f + ep.comp * 7.f); comp.setAttack (3.f); comp.setRelease (120.f); }
}

void Engine::renderVoices (int num)
{
    auto* L = work.getWritePointer (0); auto* R = work.getWritePointer (1);
    juce::FloatVectorOperations::clear (L, num); juce::FloatVectorOperations::clear (R, num);
    const float isr = 1.f / (float) sr;
    for (auto& v : voices)
    {
        if (! v.active) continue;
        for (int i = 0; i < num; ++i)
        {
            if (v.n < v.attN) v.ampB = v.pkB * (float) v.n / (float) v.attN; else if (v.n == v.attN) v.ampB = v.pkB; else v.ampB *= v.decB;
            if (v.n < v.attAN) v.ampA = v.pkA * (float) v.n / (float) v.attAN; else if (v.n == v.attAN) v.ampA = v.pkA; else v.ampA *= v.decA;
            if (v.n < v.blN) v.bloom = v.pkBloom * (float) v.n / (float) v.blN; else if (v.n == v.blN) v.bloom = v.pkBloom; else v.bloom *= v.decBloom;
            if (v.n > 0) { v.dB *= v.decDB; v.d1 *= v.decD1; v.d2 *= v.decD2; }
            if (v.rel) { v.relG *= v.relDec; if (v.relG < 1e-4f || v.n >= v.maxAge) { v.active = false; break; } }
            else if (v.n >= v.maxAge) { v.active = false; break; }

            const float body = v.ampB * S (v.pB), o2 = v.c2g * S (v.p2), o4 = v.bloom * S (v.p4), tine = v.ampA * S (v.pA);
            const float sMB = S (v.pMB), s1 = S (v.pA1), s2 = S (v.pA2);
            v.pB += (v.f * v.rB + v.dB * sMB) * isr;   v.pB  -= std::floor (v.pB);
            v.pMB += v.f * v.rMB * isr;                v.pMB -= std::floor (v.pMB);
            v.p2 += v.f * v.r2 * isr;                  v.p2  -= std::floor (v.p2);
            v.p4 += v.f * v.r4 * isr;                  v.p4  -= std::floor (v.p4);
            v.pA += (v.f * v.rA + v.d1 * s1 + v.d2 * s2) * isr; v.pA -= std::floor (v.pA);
            v.pA1 += v.f * v.rA1 * isr;                v.pA1 -= std::floor (v.pA1);
            v.pA2 += v.f * v.rA2 * isr;                v.pA2 -= std::floor (v.pA2);
            const float o = (body + o2 + o4 + tine) * .12f * v.relG;
            L[i] += o * v.gl; R[i] += o * v.gr; ++v.n;
        }
    }
}

void Engine::render (float* outL, float* outR, int total)
{
    updateFilters();
    smMaster.t = ep.vol * ep.vol * 1.1f; smRv.t = ep.space * .9f; smCh.t = jlimit (0.f, 1.f, ep.chor * .7f * MD[ep.model].ch);
    smPre.t = 1.f + ep.glue * 3.f; smPo.t = 1.f / (1.f + ep.glue * 1.3f); smDry.t = ep.tape ? 0.f : 1.f; smWet.t = ep.tape ? 1.f : 0.f;
    smTg.t = 1.f + ep.comp * .5f; smHiss.t = (ep.tape && levelGate > .01f) ? ep.hiss * .02f : 0.f; smWow.t = ep.wow + (ep.feel == 2 ? .25f : 0.f);
    const float twoPi = juce::MathConstants<float>::twoPi, bt = .05f + ep.bias * .3f, tb = std::tanh (bt);
    const int dsz = (int) chD[0].size();

    for (int off = 0; off < total; off += maxBlock)
    {
        const int num = juce::jmin (maxBlock, total - off);
        renderVoices (num);
        auto* L = work.getWritePointer (0); auto* R = work.getWritePointer (1);
        auto* WL = wet.getWritePointer (0); auto* WR = wet.getWritePointer (1);
        for (auto& t : th) for (int i = 0; i < num && t.rem > 0; ++i, --t.rem) { t.lp += (frand() - t.lp) * t.a; const float o = t.lp * t.g; L[i] += o; R[i] += o; }

        for (int i = 0; i < num; ++i)   // tone, BBD style chorus, reverb send
        {
            float l = toneL.processSample (L[i]), r = toneR.processSample (R[i]);
            const float mono = .5f * (l + r); chD[0][(size_t) chW] = mono; chD[1][(size_t) chW] = mono;
            float w[2];
            for (int c = 0; c < 2; ++c)
            {
                chPh[c] += twoPi * (ep.cr + (float) c * .07f) * (float) (1.0 / sr); if (chPh[c] > twoPi) chPh[c] -= twoPi;
                const float d = (.014f + ep.cd * (c ? -1.f : 1.f) * std::sin (chPh[c])) * (float) sr;
                float rp = (float) chW - d; while (rp < 0) rp += (float) dsz; const int i0 = (int) rp; const float fr = rp - (float) i0;
                w[c] = chD[c][(size_t) (i0 % dsz)] * (1.f - fr) + chD[c][(size_t) ((i0 + 1) % dsz)] * fr;
            }
            chW = (chW + 1) % dsz;
            const float cw = smCh.step (kSm); l += w[0] * cw; r += w[1] * cw;
            L[i] = l; R[i] = r; const float rv = smRv.step (kSm); WL[i] = l * rv; WR[i] = r * rv;
        }
        { juce::dsp::AudioBlock<float> wb (wet); auto sub = wb.getSubBlock (0, (size_t) num); conv.process (juce::dsp::ProcessContextReplacing<float> (sub)); }
        for (int i = 0; i < num; ++i)   // outboard EQ
        {
            L[i] = eqHL.processSample (eqLL.processSample (L[i] + WL[i]));
            R[i] = eqHR.processSample (eqLR.processSample (R[i] + WR[i]));
        }
        { juce::dsp::AudioBlock<float> b (work); auto sub = b.getSubBlock (0, (size_t) num); comp.process (juce::dsp::ProcessContextReplacing<float> (sub)); }

        for (int i = 0; i < num; ++i)   // tape pass, master, zip
        {
            const float tg = smTg.step (kSm); float l = L[i] * tg, r = R[i] * tg;
            const float dry = smDry.step (kSm), wg = smWet.step (kSm);
            float ol = l * dry, orr = r * dry;
            if (wg > 1e-4f || ep.tape)
            {
                const float pre = smPre.step (kSm), po = smPo.step (kSm), fw = smWow.step (kSm), hg = smHiss.step (kSm);
                float tl = (std::tanh (1.4f * l * pre + bt) - tb) / 1.3f * po, tr = (std::tanh (1.4f * r * pre + bt) - tb) / 1.3f * po;
                tl = lpL.processSample (bumpL.processSample (tl)); tr = lpR.processSample (bumpR.processSample (tr));
                wowPh1 += twoPi * .6f * (float) (1.0 / sr); wowPh2 += twoPi * 5.5f * (float) (1.0 / sr); if (wowPh1 > twoPi) wowPh1 -= twoPi; if (wowPh2 > twoPi) wowPh2 -= twoPi;
                wowD[0][(size_t) wowW] = tl; wowD[1][(size_t) wowW] = tr;
                const float d = (.006f + .0012f * fw * std::sin (wowPh1) + .0004f * fw * std::sin (wowPh2)) * (float) sr;
                float rp = (float) wowW - d; while (rp < 0) rp += (float) dsz; const int i0 = (int) rp; const float fr = rp - (float) i0;
                const float dl = wowD[0][(size_t) (i0 % dsz)] * (1.f - fr) + wowD[0][(size_t) ((i0 + 1) % dsz)] * fr;
                const float dr = wowD[1][(size_t) (i0 % dsz)] * (1.f - fr) + wowD[1][(size_t) ((i0 + 1) % dsz)] * fr;
                wowW = (wowW + 1) % dsz;
                const float nz = frand(); hissLp += (nz - hissLp) * .32f; const float hs = (nz - hissLp) * hg;
                ol += (dl + hs) * wg; orr += (dr + hs) * wg;
            }
            const float mg = smMaster.step (kSm); ol *= mg; orr *= mg;
            if (zipPos < (int) (.85 * sr))
            {
                const float t = (float) zipPos / (float) sr, fz = 90.f * std::pow (2600.f / 90.f, juce::jmin (t, .8f) / .8f);
                zipPh += fz / (float) sr; zipPh -= std::floor (zipPh);
                const float z = zipBp.processSample (2.f * zipPh - 1.f) * .05f * juce::jmax (0.f, 1.f - t / .85f); ol += z; orr += z; ++zipPos;
            }
            L[i] = ol; R[i] = orr;
        }
        { juce::dsp::AudioBlock<float> b (work); auto sub = b.getSubBlock (0, (size_t) num); limiter.process (juce::dsp::ProcessContextReplacing<float> (sub)); }

        double sl = 0, sr2 = 0, sb = 0, ga = 0; const float la = 1.f - std::exp (-twoPi * 200.f / (float) sr);
        for (int i = 0; i < num; ++i) { outL[off + i] = L[i]; outR[off + i] = R[i]; sl += L[i]*L[i]; sr2 += R[i]*R[i]; bassLp += (.5f*(L[i]+R[i]) - bassLp) * la; sb += bassLp*bassLp; ga += std::abs (L[i]); }
        rmsL = jlimit (0.f, 1.f, (float) std::sqrt (sl / num) * 4.f); rmsR = jlimit (0.f, 1.f, (float) std::sqrt (sr2 / num) * 4.f);
        bass = jlimit (0.f, 1.f, (20.f * std::log10 ((float) std::sqrt (sb / num) + 1e-9f) + 100.f) / 70.f); levelGate = (float) (ga / num);
    }
}
