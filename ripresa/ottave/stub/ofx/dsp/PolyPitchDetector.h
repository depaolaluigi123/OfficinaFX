#pragma once
#include <cstdint>
#include <memory>
namespace ofx::dsp { class PolyPitchDetector { public:
enum class Instrument{Guitar,Bass}; struct Config{Instrument instrument{};int maxNotes=6;double sensitivity=0.5,lookAheadSeconds=0.05;};
struct NoteEvent{bool on=false;int note=0;float velocity=0,cents=0;std::int64_t sample=0;}; struct ActiveNote{int note=0;float level=0,hz=0,confidence=0;};
struct Notes{const ActiveNote* first=nullptr;int count=0;const ActiveNote* begin()const{return first;}const ActiveNote* end()const{return first+count;}};
void prepare(double,const Config&){} void reset(){} void push(const float*,int){} bool popEvent(NoteEvent&){return false;} Notes notes()const{return {};} }; }
