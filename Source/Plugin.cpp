#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <cmath>
using namespace juce;
static const StringArray names {"MOTIVE","UZI","BLOK3","LVBEL C5","ATI242","WEGH","POIZI"};
static constexpr float profiles[7][8]={{85,-3,3,65,15,20,25,60},{75,-2,1.5,85,20,8,12,25},{80,-2,2.5,60,8,27,24,65},{100,-3,3,90,25,5,10,15},{75,-2,2,50,7,12,18,30},{80,-3,0,85,28,20,25,40},{90,-2.5,3,45,6,32,30,80}};
class Processor final: public AudioProcessor {
public:
 AudioProcessorValueTreeState state;
 std::atomic<float> meter{0};
 static AudioProcessorValueTreeState::ParameterLayout layout(){
  AudioProcessorValueTreeState::ParameterLayout p;
  p.add(std::make_unique<AudioParameterChoice>(ParameterID{"artist",1},"Artist",names,2));
  const char* ids[]={"comp","drive","space","echo","width","mix","output"};
  for(int i=0;i<7;++i) p.add(std::make_unique<AudioParameterFloat>(ParameterID{ids[i],1},ids[i],NormalisableRange<float>(i==6?-18.f:0.f,i==6?12.f:100.f,0.1f),i==6?0.f:(i==5?100.f:50.f)));
  return p;
 }
 Processor():AudioProcessor(BusesProperties().withInput("Input",AudioChannelSet::stereo(),true).withOutput("Output",AudioChannelSet::stereo(),true)),state(*this,nullptr,"VOCAL",layout()){}
 float v(const char* id){return state.getRawParameterValue(id)->load();}
 bool isBusesLayoutSupported(const BusesLayout& b) const override {auto o=b.getMainOutputChannelSet();return (o==AudioChannelSet::mono()||o==AudioChannelSet::stereo())&&b.getMainInputChannelSet()==o;}
 void prepareToPlay(double rate,int block) override {sr=rate; ring.setSize(2,(int)(rate*3)+8);ring.clear();pos=0; dry.setSize(2,block); reverb.setSampleRate(rate);reverb.reset(); for(auto& c:ch)c=Channel{};}
 void releaseResources() override{}
 void processBlock(AudioBuffer<float>& b,MidiBuffer&) override {
  ScopedNoDenormals guard; const int n=b.getNumSamples(), nc=b.getNumChannels(); if(n>dry.getNumSamples()||ring.getNumSamples()==0)return;
  int a=jlimit(0,6,(int)v("artist"));auto& p=profiles[a];
  float comp=jlimit(0.f,1.f,p[3]/100.f*v("comp")/50.f), drive=p[4]/100.f*v("drive")/50.f, wet=v("mix")/100.f, out=Decibels::decibelsToGain(v("output"));
  float echo=jlimit(0.f,.65f,p[6]/100.f*v("echo")/50.f), width=jlimit(0.f,1.f,p[7]/100.f*v("width")/50.f);
  float bpm=120; if(auto* ph=getPlayHead())if(auto pp=ph->getPosition())if(auto t=pp->getBpm())bpm=(float)*t;
  int len=ring.getNumSamples(), dt=jlimit(1,len-1,(int)(sr*60/jlimit(30.f,300.f,bpm)*(a==1||a==3?.5:1.0)));
  auto coef=[&](float hz){return 1.f-std::exp(-6.2831853f*hz/(float)sr);};
  float hp=coef(p[0]), mud=coef(320), air=coef(6500), atk=coef(25), rel=coef(2), de=coef(40);
  for(int c=0;c<nc;++c)dry.copyFrom(c,0,b,c,0,n);
  for(int i=0;i<n;++i){for(int c=0;c<nc;++c){auto& s=ch[(size_t)c];float x=b.getSample(c,i);s.low+=hp*(x-s.low);x-=s.low;s.mid+=mud*(x-s.mid);x+=s.mid*(Decibels::decibelsToGain(p[1])-1);s.high+=air*(x-s.high);float h=x-s.high;s.sib+=de*(std::abs(h)-s.sib);x-=h*jlimit(0.f,.7f,(s.sib-.035f)*7);x+=h*(Decibels::decibelsToGain(p[2])-1);float absx=std::abs(x);s.env+=(absx>s.env?atk:rel)*(absx-s.env);float threshold=.18f-comp*.10f;float gain=std::pow(jmax(1.f,s.env/threshold),-comp*.85f);x*=gain*(1+comp*.65f);float d=1+drive*4;x=std::tanh(x*d)/d*(1+drive);float delayed=ring.getSample(c,(pos+len-dt)%len);float dbl=ring.getSample(c,(pos+len-jlimit(1,len-1,(int)(sr*(c==0?.013:.021))))%len);ring.setSample(c,pos,x+delayed*echo*.55f);b.setSample(c,i,x+delayed*echo+dbl*width*.16f);}pos=(pos+1)%len;}
  Reverb::Parameters rp;rp.roomSize=.25f+p[5]/100.f;rp.damping=.65f;rp.wetLevel=jlimit(0.f,.5f,p[5]/100.f*v("space")/50.f);rp.dryLevel=1;rp.width=1;reverb.setParameters(rp);if(nc==2)reverb.processStereo(b.getWritePointer(0),b.getWritePointer(1),n);else reverb.processMono(b.getWritePointer(0),n);
  float peak=0;for(int c=0;c<nc;++c)for(int i=0;i<n;++i){float x=(dry.getSample(c,i)*(1-wet)+b.getSample(c,i)*wet)*out;b.setSample(c,i,x);peak=jmax(peak,std::abs(x));}meter.store(peak);
 }
 const String getName() const override{return "Vocal Studio";} bool acceptsMidi() const override{return false;} bool producesMidi() const override{return false;} bool isMidiEffect() const override{return false;} double getTailLengthSeconds() const override{return 4;} int getNumPrograms() override{return 1;} int getCurrentProgram() override{return 0;} void setCurrentProgram(int) override{} const String getProgramName(int) override{return {};} void changeProgramName(int,const String&) override{} bool hasEditor() const override{return true;} AudioProcessorEditor* createEditor() override;
 void getStateInformation(MemoryBlock& m) override{if(auto xml=state.copyState().createXml())copyXmlToBinary(*xml,m);} void setStateInformation(const void* d,int n) override{if(auto xml=getXmlFromBinary(d,n))if(xml->hasTagName(state.state.getType()))state.replaceState(ValueTree::fromXml(*xml));}
private: struct Channel{float low=0,mid=0,high=0,env=0,sib=0;};std::array<Channel,2> ch; double sr=44100;AudioBuffer<float> ring,dry;int pos=0;Reverb reverb;
};
class Editor final:public AudioProcessorEditor,private Timer{
 Processor& p; std::array<TextButton,7> buttons;std::array<Slider,7> knobs;std::array<Label,7> labels;std::array<std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment>,7> attachments;
public: Editor(Processor& x):AudioProcessorEditor(x),p(x){setSize(840,500);const char* ids[]={"comp","drive","space","echo","width","mix","output"};for(int i=0;i<7;++i){auto& b=buttons[i];b.setButtonText(names[i]);b.setColour(TextButton::buttonColourId,Colour(0xff24262e));b.setColour(TextButton::buttonOnColourId,Colour(0xffae8045));b.onClick=[this,i]{auto* q=p.state.getParameter("artist");q->beginChangeGesture();q->setValueNotifyingHost(i/6.f);q->endChangeGesture();};addAndMakeVisible(b);auto& s=knobs[i];s.setSliderStyle(Slider::RotaryHorizontalVerticalDrag);s.setTextBoxStyle(Slider::TextBoxBelow,false,80,24);s.setColour(Slider::rotarySliderFillColourId,Colour(0xffe2ae69));addAndMakeVisible(s);labels[i].setText(String(ids[i]).toUpperCase(),dontSendNotification);labels[i].setJustificationType(Justification::centred);addAndMakeVisible(labels[i]);attachments[i]=std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(p.state,ids[i],s);}startTimerHz(25);}
 void timerCallback() override{for(int i=0;i<7;++i)buttons[i].setToggleState(i==(int)p.v("artist"),dontSendNotification);repaint();}
 void paint(Graphics& g) override{g.fillAll(Colour(0xff101116));g.setColour(Colour(0xffe2ae69));g.setFont(FontOptions(30.f));g.drawText("VOCAL STUDIO",24,16,600,42,Justification::centredLeft);g.setFont(FontOptions(13.f));g.drawText("BEKIROMEN AUDIO  /  SIGNATURE COLLECTION",26,58,700,22,Justification::centredLeft);g.setColour(Colour(0xff20232a));g.fillRoundedRectangle(24,180,792,65,8);g.setColour(Colour(0xffe2ae69));g.setFont(FontOptions(22.f));g.drawText(names[jlimit(0,6,(int)p.v("artist"))]+"  /  ACTIVE PROFILE",40,190,750,35,Justification::centredLeft);g.setColour(Colour(0xff30343c));g.fillRoundedRectangle(24,455,792,12,5);g.setColour(Colour(0xffe2ae69));g.fillRoundedRectangle(24,455,792*jlimit(0.f,1.f,p.meter.load()),12,5);}
 void resized() override{for(int i=0;i<7;++i){buttons[i].setBounds(24+i*114,100,106,64);labels[i].setBounds(24+i*114,275,106,24);knobs[i].setBounds(24+i*114,300,106,125);}}
};
AudioProcessorEditor* Processor::createEditor(){return new Editor(*this);} AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new Processor();}
