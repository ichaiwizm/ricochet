#import <AVFAudio/AVFAudio.h>
#import <CoreAudio/CoreAudio.h>
#include "Son.hpp"
#include "Sortie.hpp"
namespace sm {
static constexpr uint32_t TAMPON = 256;  // 5,3 ms
struct Sortie::Interne { Son& son; AVAudioEngine* moteur = nil; AVAudioSourceNode* source = nil; id veille = nil; };
Sortie::Sortie(Son& s) : in_(new Interne{s}) {}
Sortie::~Sortie() { fermer(); }
bool Sortie::ouverte() const { return in_->moteur.isRunning; }

bool Sortie::ouvrir() {
    if (in_->moteur) return ouverte();
    Son* son = &in_->son;
    AVAudioFormat* f = [[AVAudioFormat alloc] initStandardFormatWithSampleRate:Son::FREQUENCE channels:2];
    in_->source = [[AVAudioSourceNode alloc] initWithFormat:f renderBlock:^OSStatus(BOOL*, const AudioTimeStamp*, AVAudioFrameCount n, AudioBufferList* l) {
        son->rendre(static_cast<float*>(l->mBuffers[0].mData), static_cast<float*>(l->mBuffers[1].mData), int(n));
        return noErr;
    }];
    AVAudioEngine* m = in_->moteur = [AVAudioEngine new];
    [m attachNode:in_->source];
    [m connect:in_->source to:m.mainMixerNode format:f];
    UInt32 t = TAMPON;
    AudioUnitSetProperty(m.outputNode.audioUnit, kAudioDevicePropertyBufferFrameSize, kAudioUnitScope_Global, 0, &t, sizeof t);
    // Casque branché ou débranché : le système arrête tout, on repart sur le nouvel appareil.
    in_->veille = [NSNotificationCenter.defaultCenter addObserverForName:AVAudioEngineConfigurationChangeNotification object:m queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification*) { [m startAndReturnError:nil]; }];
    NSError* e = nil;
    if ([m startAndReturnError:&e]) return true;
    NSLog(@"son : %@", e.localizedDescription);
    fermer();
    return false;
}
void Sortie::fermer() {
    if (!in_->moteur) return;
    [NSNotificationCenter.defaultCenter removeObserver:in_->veille];
    [in_->moteur stop];
    in_->moteur = nil; in_->source = nil; in_->veille = nil;
}
Sortie::Latence Sortie::latence() {
    Latence r;
    AudioObjectID d = 0; UInt32 n = sizeof d;
    auto lire = [&](AudioObjectID o, AudioObjectPropertySelector s, AudioObjectPropertyScope p, auto& v) { AudioObjectPropertyAddress a{s, p, kAudioObjectPropertyElementMain}; UInt32 t = sizeof v; return AudioObjectGetPropertyData(o, &a, 0, nullptr, &t, &v) == noErr; };
    AudioObjectPropertyAddress a{kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain};
    if (AudioObjectGetPropertyData(kAudioObjectSystemObject, &a, 0, nullptr, &n, &d) != noErr || !d) return r;
    UInt32 appareil = 0, marge = 0, flux = 0; Float64 f = 48000; AudioStreamID s[8] = {};
    lire(d, kAudioDevicePropertyLatency, kAudioObjectPropertyScopeOutput, appareil);
    lire(d, kAudioDevicePropertySafetyOffset, kAudioObjectPropertyScopeOutput, marge);
    lire(d, kAudioDevicePropertyNominalSampleRate, kAudioObjectPropertyScopeGlobal, f);
    if (lire(d, kAudioDevicePropertyStreams, kAudioObjectPropertyScopeOutput, s) && s[0]) lire(s[0], kAudioStreamPropertyLatency, kAudioObjectPropertyScopeGlobal, flux);
    r.tampon = TAMPON * 1000. / Son::FREQUENCE; r.appareil = (appareil + marge + flux) * 1000. / f;
    r.traitement = Son::retardInterne() * 1000. / Son::FREQUENCE; r.image = Son::RETARD_S * 1000;
    return r;
}
}  // namespace sm
