#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif
#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/gui/iplugview.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "pluginterfaces/vst/ivstevents.h"
#include "pluginterfaces/vst/ivstparameterchanges.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>
using namespace Steinberg;
using namespace Steinberg::Vst;
asm(".data\n.balign 16\nhmale:\n.incbin \"male.raw\"\nhpika:\n.incbin "
    "\"pika.raw\"\nhskin:\n.incbin \"skin.raw\"\n.text");
extern "C" {
extern short hmale[], hpika[];
extern unsigned char hskin[];
}
const TUID cid = INLINE_UID(0x5E875B31, 0xF9A14952, 0x9FE78D24, 0x882BCA55);
#define IS(T) (!memcmp(iid, T##_iid, 16))
#define LIFE                                                                   \
  std::atomic<unsigned> refs{1};                                               \
  uint32 addRef() override { return ++refs; }                                  \
  uint32 release() override {                                                  \
    auto r = --refs;                                                           \
    if (!r)                                                                    \
      delete this;                                                             \
    return r;                                                                  \
  }
using R = tresult;
const char *names[] = {"Dread", "Voices", "Blend",  "Breath",
                       "Decay", "Space",  "Volume", "Speed",
                       "Pulse", "Debth",  "Bank",   "Preset"};
const char *banks[] = {"Mosquito", "Pikachu choir", "Tev ir auzas Laidarai",
                       "Male A to O"};
const char *patches[] = {"Male humming", "Female hum", "Soft choir",
                         "Old tape",     "Deep space", "Lost signal",
                         "Eksorcisms"};
int patchesV[][6] = {{6, 6, 0, 10, 0, 22},     {4, 5, 100, 18, 0, 30},
                     {10, 24, 52, 22, 5, 48},  {22, 9, 38, 28, 68, 18},
                     {88, 40, 47, 19, 8, 86},  {55, 16, 75, 43, 97, 32},
                     {100, 64, 23, 9, 14, 68}, {24, 12, 0, 4, 0, 55}};
double defaults[] = {.24, 11. / 63, 0, .04, 0, .55, .65, .5, 0, .94, 1, .5};
int steps(int i) { return i == 10 ? 3 : i == 11 ? 6 : i == 1 ? 63 : 100; }
void txt(char16 *dst, const char *s) {
  while (*s)
    *dst++ = (unsigned char)*s++;
  *dst = 0;
}
constexpr double tau = 6.28318530718;
struct Note {
  bool active = false, down = false;
  int id, key;
  double velocity, env, pos[64];
};
struct Plug final : IComponent,
                    IAudioProcessor,
                    IEditController,
                    IProcessContextRequirements {
  LIFE IComponentHandler *handler = nullptr;
  std::atomic<double> ui[12];
  double p[12], sr = 44100, bpm = 120, phase = 0, beat = 0, mod = 0, lp = 0,
                form = 0;
  Note notes[16]{};
  float delay[2][32768]{};
  int head = 0;
  unsigned seed = 14;
  Plug() {
    for (int i = 0; i < 12; i++)
      ui[i] = p[i] = defaults[i];
  }
  ~Plug() { setComponentHandler(nullptr); }
  R queryInterface(const TUID iid, void **o) override {
    *o = nullptr;
    if (IS(FUnknown) || IS(IPluginBase) || IS(IComponent))
      *o = (IComponent *)this;
    else if (IS(IAudioProcessor))
      *o = (IAudioProcessor *)this;
    else if (IS(IEditController))
      *o = (IEditController *)this;
    else if (IS(IProcessContextRequirements))
      *o = (IProcessContextRequirements *)this;
    else
      return kNoInterface;
    addRef();
    return kResultOk;
  }
  R initialize(FUnknown *) override { return kResultOk; }
  R terminate() override { return setComponentHandler(nullptr); }
  R getControllerClassId(TUID) override { return kResultFalse; }
  R setIoMode(IoMode) override { return kResultOk; }
  int32 getBusCount(MediaType t, BusDirection d) override {
    return (t == kAudio && d == kOutput) || (t == kEvent && d == kInput);
  }
  R getBusInfo(MediaType t, BusDirection d, int32 i, BusInfo &b) override {
    if (i || !getBusCount(t, d))
      return kInvalidArgument;
    b = {};
    b.mediaType = t;
    b.direction = d;
    b.channelCount = t == kAudio ? 2 : 16;
    b.busType = kMain;
    b.flags = BusInfo::kDefaultActive;
    txt(b.name, t == kAudio ? "Stereo" : "MIDI");
    return kResultOk;
  }
  R getRoutingInfo(RoutingInfo &, RoutingInfo &) override {
    return kNotImplemented;
  }
  R activateBus(MediaType t, BusDirection d, int32 i, TBool) override {
    return !i && getBusCount(t, d) ? kResultOk : kInvalidArgument;
  }
  R setActive(TBool) override {
    for (auto &n : notes)
      n = {};
    memset(delay, 0, sizeof delay);
    lp = form = 0;
    return kResultOk;
  }
  R setState(IBStream *s) override {
    double a[12];
    int32 n = 0;
    if (!s || s->read(a, sizeof a, &n) || n != sizeof a)
      return kResultFalse;
    for (auto v : a)
      if (!(v >= 0 && v <= 1))
        return kResultFalse;
    for (int i = 0; i < 12; i++)
      ui[i] = a[i];
    return kResultOk;
  }
  R getState(IBStream *s) override {
    double a[12];
    for (int i = 0; i < 12; i++)
      a[i] = ui[i];
    return s ? s->write(a, sizeof a, nullptr) : kInvalidArgument;
  }
  R setComponentState(IBStream *s) override { return setState(s); }
  R setBusArrangements(SpeakerArrangement *, int32 ni, SpeakerArrangement *out,
                       int32 no) override {
    return !ni && no == 1 && out[0] == SpeakerArr::kStereo ? kResultOk
                                                           : kResultFalse;
  }
  R getBusArrangement(BusDirection d, int32 i, SpeakerArrangement &a) override {
    if (i || d != kOutput)
      return kInvalidArgument;
    a = SpeakerArr::kStereo;
    return kResultOk;
  }
  R canProcessSampleSize(int32 s) override {
    return s == kSample32 ? kResultOk : kResultFalse;
  }
  uint32 getLatencySamples() override { return 0; }
  uint32 getTailSamples() override { return uint32(sr * 3); }
  uint32 getProcessContextRequirements() override { return kNeedTempo; }
  R setupProcessing(ProcessSetup &s) override {
    sr = s.sampleRate;
    return sr > 0 ? canProcessSampleSize(s.symbolicSampleSize)
                  : kInvalidArgument;
  }
  R setProcessing(TBool on) override {
    if (!on)
      setActive(false);
    return kResultOk;
  }
  int32 getParameterCount() override { return 12; }
  R getParameterInfo(int32 i, ParameterInfo &a) override {
    if (i < 0 || i >= 12)
      return kInvalidArgument;
    a = {};
    a.id = i;
    txt(a.title, names[i]);
    txt(a.shortTitle, names[i]);
    a.stepCount = steps(i);
    a.defaultNormalizedValue = defaults[i];
    a.flags =
        ParameterInfo::kCanAutomate | (i >= 10 ? ParameterInfo::kIsList : 0);
    return kResultOk;
  }
  R getParamStringByValue(ParamID i, double x, String128 s) override {
    if (i >= 12)
      return kInvalidArgument;
    char buf[32];
    int n = round(std::clamp(x, 0., 1.) * steps(i));
    sprintf(buf, "%d", n + (i == 1));
    txt(s, i == 10   ? banks[n]
           : i == 11 ? (n == 3 && ui[10] > .83 ? "Dead Space 2" : patches[n])
                     : buf);
    return kResultOk;
  }
  R getParamValueByString(ParamID, TChar *, double &) override {
    return kResultFalse;
  }
  double normalizedParamToPlain(ParamID i, double x) override {
    return x * steps(i) + (i == 1);
  }
  double plainParamToNormalized(ParamID i, double x) override {
    return (x - (i == 1)) / steps(i);
  }
  double getParamNormalized(ParamID i) override {
    return i < 12 ? ui[i].load() : 0;
  }
  R setParamNormalized(ParamID i, double x) override {
    if (i >= 12 || !std::isfinite(x))
      return kInvalidArgument;
    ui[i] = std::clamp(x, 0., 1.);
    return kResultOk;
  }
  R setComponentHandler(IComponentHandler *h) override {
    if (h)
      h->addRef();
    if (handler)
      handler->release();
    handler = h;
    return kResultOk;
  }
  IPlugView *createView(FIDString) override;
  void event(Event &e) {
    if (e.type == Event::kNoteOnEvent && e.noteOn.velocity > 0) {
      auto &a = e.noteOn;
      Note *v = notes;
      for (auto &n : notes) {
        if (!n.active) {
          v = &n;
          break;
        }
        if (n.env < v->env)
          v = &n;
      }
      *v = {true, true, a.noteId, a.pitch, a.velocity, 0, {}};
      for (int i = 0; i < 64; i++)
        v->pos[i] = p[10] > .83 ? fmod(i * 122229., 320000.) : 0;
    } else if (e.type == Event::kNoteOffEvent ||
               e.type == Event::kNoteOnEvent) {
      int id =
          e.type == Event::kNoteOffEvent ? e.noteOff.noteId : e.noteOn.noteId;
      int key =
          e.type == Event::kNoteOffEvent ? e.noteOff.pitch : e.noteOn.pitch;
      for (auto &n : notes)
        if (id >= 0 ? n.id == id : n.key == key)
          n.down = false;
    }
  }
  R process(ProcessData &d) override;
};
R Plug::process(ProcessData &d) {
  for (int i = 0; i < 12; i++)
    p[i] = ui[i].load();
  if (d.inputParameterChanges)
    for (int j = 0; j < d.inputParameterChanges->getParameterCount(); j++) {
      auto q = d.inputParameterChanges->getParameterData(j);
      if (!q || !q->getPointCount())
        continue;
      int32 off;
      double x;
      auto i = q->getParameterId();
      if (i >= 12 || q->getPoint(q->getPointCount() - 1, off, x) ||
          !std::isfinite(x))
        continue;
      p[i] = std::clamp(x, 0., 1.);
      ui[i] = p[i];
    }
  if (d.processContext &&
      (d.processContext->state & ProcessContext::kTempoValid))
    bpm = d.processContext->tempo;
  if (!d.numOutputs || !d.numSamples || d.symbolicSampleSize != kSample32 ||
      d.outputs[0].numChannels != 2)
    return kResultOk;
  auto &out = d.outputs[0];
  out.silenceFlags = 0;
  int bank = round(p[10] * 3), count = 1 + round(p[1] * 63);
  double speed = exp2(4 * p[7] - 2), depth = p[8] ? p[9] * .5 : 0;
  double det[64], pan[64], pitch[128];
  for (int i = 0; i < 128; i++)
    pitch[i] = 440 * exp2((i - 69) / 12.);
  for (int i = 0; i < count; i++) {
    det[i] = exp2((sin(i * 8.) * (8 + 135 * p[0] * p[0]) +
                   sin(mod * (1 + i % 7) + i) * (3 + 70 * p[0] * p[0])) /
                  1200.);
    pan[i] = sin(i * 2.4) * .68;
  }
  mod += d.numSamples * .7 * speed / sr;
  double gain = .34 * p[6] / sqrt(count),
         cut = 1 - exp(-tau * (350 + 6000 * pow(1 - p[4], 3)) / sr);
  int j = 0, ne = d.inputEvents ? d.inputEvents->getEventCount() : 0;
  Event e{};
  if (ne)
    d.inputEvents->getEvent(0, e);
  for (int k = 0; k < d.numSamples; k++) {
    while (j < ne && e.sampleOffset <= k) {
      event(e);
      if (++j < ne)
        d.inputEvents->getEvent(j, e);
    }
    double l = 0, r = 0, env = 0;
    for (auto &n : notes)
      if (n.active) {
        n.env += ((n.down ? 1. : 0.) - n.env) /
                 (sr * (n.down ? (bank == 1 ? .003 : .035) : .07));
        if (!n.down && n.env < .0001) {
          n.active = false;
          continue;
        }
        double a = n.velocity * n.env;
        env += a;
        double hz = pitch[std::clamp(n.key, 0, 127)];
        double step = hz / sr *
                      (bank == 3   ? 32000 / 146.83
                       : bank == 1 ? 32000 / 285 * speed * exp2(2 * p[2] - 1)
                                   : 1);
        for (int i = 0; i < count; i++) {
          double &x = n.pos[i];
          double y;
          if (bank == 3 || bank == 1) {
            auto data = bank == 3 ? hmale : hpika;
            int size = bank == 3 ? 320000 : 62001;
            if (x >= size)
              x = fmod(x, size);
            int ix = int(x);
            y = (data[ix] + (x - ix) * (data[(ix + 1) % size] - data[ix])) /
                16384.;
            if (bank == 1)
              y *= std::min(1., std::min(x, size - x) / 100.);
          } else {
            x -= floor(x);
            double s = sin(tau * x), c = cos(tau * x);
            y = .55 * s *
                (1 + (bank == 0 ? .96 : 1.3) * c +
                 (bank == 0 ? .22 : .25) * (4 * c * c - 1));
          }
          x += step * det[i] *
               ((bank == 3 || bank == 1)    ? 1
                : fmod(i * .618, 1.) < p[2] ? 2
                                            : 1);
          l += y * a * (1 - pan[i]);
          r += y * a * (1 + pan[i]);
        }
      }
    if (bank == 3) {
      double o = p[2] + (1 - p[2]) * (.5 + .5 * sin(phase));
      double c = 1 - exp(-tau * (3600 - 2900 * o) / sr);
      lp += c * (l - lp);
      form += c * (r - form);
      l = lp;
      r = form;
    }
    phase += tau * .095 * speed / sr;
    if (p[8])
      beat += tau * bpm / 60 * exp2(4 * p[8] - 2) / sr;
    else
      beat = 0;
    seed = 1664525 * seed + 1013904223;
    double hiss = (seed / 2147483648. - 1) * .07 * (p[3] + p[4]) * env;
    double g = gain * (1 - depth + depth * sin(beat));
    for (int ch = 0; ch < 2; ch++) {
      auto line = delay[ch];
      double echo = line[(head - int(sr * (ch ? .113 : .079))) & 32767];
      double y = ((ch ? r : l) + hiss) * g + echo * .62 * p[5];
      line[head] =
          line[(head - 1) & 32767] + cut * (y - line[(head - 1) & 32767]);
      out.channelBuffers32[ch][k] = tanh(line[head] + echo * p[5] * .55);
    }
    head = (head + 1) & 32767;
  }
  return kResultOk;
}
#ifdef _WIN32
#include "editor.h"
#define API extern "C" __declspec(dllexport)
API bool InitDll() { return true; }
API bool ExitDll() { return true; }
#else
IPlugView *Plug::createView(FIDString) { return nullptr; }
#define API extern "C" __attribute__((visibility("default")))
API bool ModuleEntry(void *) { return true; }
API bool ModuleExit() { return true; }
#endif
struct Factory final : IPluginFactory2 {
  LIFE R queryInterface(const TUID iid, void **o) override {
    *o = nullptr;
    if (!IS(FUnknown) && !IS(IPluginFactory) && !IS(IPluginFactory2))
      return kNoInterface;
    *o = this;
    addRef();
    return kResultOk;
  }
  R getFactoryInfo(PFactoryInfo *i) override {
    *i = PFactoryInfo("Gap4456", "https://github.com/Gap4456", "", 0);
    return kResultOk;
  }
  int32 countClasses() override { return 1; }
  R getClassInfo(int32 i, PClassInfo *a) override {
    if (i)
      return kInvalidArgument;
    *a = PClassInfo(cid, PClassInfo::kManyInstances, kVstAudioEffectClass,
                    "Humming");
    return kResultOk;
  }
  R getClassInfo2(int32 i, PClassInfo2 *a) override {
    if (i)
      return kInvalidArgument;
    *a = PClassInfo2(cid, PClassInfo::kManyInstances, kVstAudioEffectClass,
                     "Humming", 0, "Instrument|Synth", "Gap4456", "0.1.0",
                     kVstVersionString);
    return kResultOk;
  }
  R createInstance(FIDString id, FIDString iid, void **o) override {
    *o = nullptr;
    if (memcmp(id, cid, 16))
      return kNoInterface;
    auto p = new Plug;
    auto r = p->queryInterface(iid, o);
    p->release();
    return r;
  }
};
API IPluginFactory *GetPluginFactory() { return new Factory; }
