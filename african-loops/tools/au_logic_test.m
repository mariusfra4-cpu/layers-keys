// « Faux Logic » : charge l'Audio Unit African Loops Pro comme le fait Logic Pro et vérifie ce qu'auval ne vérifie pas
// (même principe que le test de Layers Keys) :
//   - transport de l'hôte (Play, tempo, position) donné par les « HostCallbacks », comme Logic,
//   - une vraie loop chargée par l'état du plugin (comme à l'ouverture d'un projet), le son doit sortir, puis s'arrêter au Stop,
//   - blocs de tailles variées (1024, 256, 137), tampons fournis ou non, notes MIDI décalées (pads du Set Live),
//   - sauvegarde puis rechargement de l'état (projet Logic),
//   - fenêtre du plugin : ouverture, fermeture, réouverture, et la même vue remise dans une nouvelle fenêtre (Logic 13),
//   - deuxième instance après la première.
// --gardien : imite la surveillance de Logic Pro 13 (aucun signal ne doit arriver pendant le jeu).
// Construction (sur Mac) : clang -fobjc-arc -arch arm64 -arch x86_64 tools/au_logic_test.m -o au_logic_test \
//                           -framework AudioToolbox -framework AppKit -framework CoreAudioKit -framework CoreMIDI
// Utilisation : au_logic_test <loop.wav|mp3> [--gardien]   (plugin installé). Code de sortie 0 = tout va bien.

#import <AppKit/AppKit.h>
#import <AudioToolbox/AudioToolbox.h>
#import <AudioUnit/AUCocoaUIView.h>
#include <math.h>
#include <pthread.h>
#include <signal.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static int fails = 0;
#define CHECK(cond, ...) do { if (cond) { printf("OK    "); } else { printf("ÉCHEC "); fails++; } printf(__VA_ARGS__); printf("\n"); fflush(stdout); } while (0)

static void spin(double sec) { [[NSRunLoop mainRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:sec]]; }

// ---------------------------------------------------------------- transport de l'hôte (comme Logic)
static const double kRate = 48000;
static _Atomic int g_playing = 0, g_changed = 0;
static double g_bpm = 100, g_sample = 0;  // position en échantillons (mise à jour par le rendu)

static OSStatus beatAndTempo(void *ud, Float64 *beat, Float64 *tempo) {
    (void)ud;
    if (beat) *beat = g_sample / kRate * g_bpm / 60.0;
    if (tempo) *tempo = g_bpm;
    return noErr;
}
static OSStatus musicalTime(void *ud, UInt32 *toNext, Float32 *num, UInt32 *den, Float64 *downBeat) {
    (void)ud;
    const double beat = g_sample / kRate * g_bpm / 60.0;
    if (toNext) *toNext = 0;
    if (num) *num = 4;
    if (den) *den = 4;
    if (downBeat) *downBeat = floor(beat / 4.0) * 4.0;
    return noErr;
}
static OSStatus transportState(void *ud, Boolean *playing, Boolean *changed, Float64 *sample, Boolean *looping, Float64 *cs,
                               Float64 *ce) {
    (void)ud;
    if (playing) *playing = atomic_load(&g_playing) != 0;
    if (changed) *changed = atomic_exchange(&g_changed, 0) != 0;
    if (sample) *sample = g_sample;
    if (looping) *looping = false;
    if (cs) *cs = 0;
    if (ce) *ce = 0;
    return noErr;
}
static void setPlaying(int on) {
    atomic_store(&g_playing, on);
    atomic_store(&g_changed, 1);
}

static void installHost(AudioUnit au) {
    HostCallbackInfo h;
    memset(&h, 0, sizeof h);
    h.beatAndTempoProc = beatAndTempo;
    h.musicalTimeLocationProc = musicalTime;
    h.transportStateProc = transportState;
    OSStatus st = AudioUnitSetProperty(au, kAudioUnitProperty_HostCallbacks, kAudioUnitScope_Global, 0, &h, sizeof h);
    CHECK(st == noErr, "transport de l'hôte donné au plugin (Play, tempo %.0f, 4/4)", g_bpm);
}

static void configure(AudioUnit au) {
    UInt32 maxf = 1024;
    AudioUnitSetProperty(au, kAudioUnitProperty_MaximumFramesPerSlice, kAudioUnitScope_Global, 0, &maxf, sizeof maxf);
    AudioStreamBasicDescription f = {0};
    UInt32 sz = sizeof f;
    AudioUnitGetProperty(au, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Output, 0, &f, &sz);
    f.mSampleRate = kRate;
    AudioUnitSetProperty(au, kAudioUnitProperty_StreamFormat, kAudioUnitScope_Output, 0, &f, sizeof f);
}

// ---------------------------------------------------------------- rendu
static int render(AudioUnit au, UInt32 n, int withBuffers, float *peak) {
    static float L[4096], R[4096];
    struct { AudioBufferList l; AudioBuffer extra; } abl;
    abl.l.mNumberBuffers = 2;
    abl.l.mBuffers[0].mNumberChannels = 1;
    abl.l.mBuffers[0].mDataByteSize = n * 4;
    abl.l.mBuffers[0].mData = withBuffers ? L : NULL;
    abl.l.mBuffers[1].mNumberChannels = 1;
    abl.l.mBuffers[1].mDataByteSize = n * 4;
    abl.l.mBuffers[1].mData = withBuffers ? R : NULL;
    static Float64 t = 0;
    AudioTimeStamp ts = {0};
    ts.mSampleTime = t;
    ts.mFlags = kAudioTimeStampSampleTimeValid;
    t += n;
    AudioUnitRenderActionFlags fl = 0;
    OSStatus st = AudioUnitRender(au, &fl, &ts, 0, n, &abl.l);
    if (atomic_load(&g_playing)) g_sample += n;
    if (st == noErr && peak) {
        float *l = (float *)abl.l.mBuffers[0].mData, *r = (float *)abl.l.mBuffers[1].mData;
        for (UInt32 i = 0; i < n; i++) {
            if (l[i] != l[i] || r[i] != r[i]) { *peak = 1e9f; break; }  // NaN
            if (fabsf(l[i]) > *peak) *peak = fabsf(l[i]);
            if (fabsf(r[i]) > *peak) *peak = fabsf(r[i]);
        }
    }
    return (int)st;
}

// ---------------------------------------------------------------- état du plugin (projet) : on y met une loop
static NSData *xmlFromJuce(NSData *bin) {
    if (bin.length < 9) return nil;
    const uint8_t *p = bin.bytes;
    uint32_t magic = p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24;
    uint32_t len = p[4] | p[5] << 8 | p[6] << 16 | (uint32_t)p[7] << 24;
    if (magic != 0x21324356 || 8 + len > bin.length) return nil;
    return [bin subdataWithRange:NSMakeRange(8, len)];
}
static NSData *jucefromXml(NSString *xml) {
    NSData *u = [xml dataUsingEncoding:NSUTF8StringEncoding];
    NSMutableData *out = [NSMutableData data];
    uint32_t magic = 0x21324356, len = (uint32_t)u.length;
    uint8_t h[8] = {magic & 255, magic >> 8 & 255, magic >> 16 & 255, magic >> 24, len & 255, len >> 8 & 255, len >> 16 & 255, len >> 24};
    [out appendBytes:h length:8];
    [out appendData:u];
    uint8_t z = 0;
    [out appendBytes:&z length:1];
    return out;
}
static NSString *xmlEscape(NSString *s) {
    s = [s stringByReplacingOccurrencesOfString:@"&" withString:@"&amp;"];
    s = [s stringByReplacingOccurrencesOfString:@"\"" withString:@"&quot;"];
    s = [s stringByReplacingOccurrencesOfString:@"<" withString:@"&lt;"];
    return [s stringByReplacingOccurrencesOfString:@">" withString:@"&gt;"];
}
// lit l'état, remplace la loop du projet par « path », renvoie l'état au plugin (comme Logic qui ouvre un projet)
static int loadLoopByState(AudioUnit au, NSString *path) {
    CFPropertyListRef pl = NULL;
    UInt32 sz = sizeof pl;
    OSStatus st = AudioUnitGetProperty(au, kAudioUnitProperty_ClassInfo, kAudioUnitScope_Global, 0, &pl, &sz);
    if (st != noErr || !pl) return 0;
    NSDictionary *d = (__bridge_transfer NSDictionary *)pl;
    NSData *xmlData = xmlFromJuce(d[@"jucePluginState"]);
    NSString *xml = xmlData ? [[NSString alloc] initWithData:xmlData encoding:NSUTF8StringEncoding] : nil;
    if (!xml) return 0;
    NSRange tag = [xml rangeOfString:@"<AfricanLoops"];  // balise racine de l'état
    if (tag.location == NSNotFound) return 0;
    NSRange endTag = [xml rangeOfString:@">" options:0 range:NSMakeRange(tag.location, xml.length - tag.location)];
    if (endTag.location == NSNotFound) return 0;
    NSUInteger cut = endTag.location;
    if (cut > 0 && [xml characterAtIndex:cut - 1] == '/') cut--;  // balise vide « … /> »
    NSString *head = [xml substringToIndex:cut], *tail = [xml substringFromIndex:cut];
    NSRegularExpression *old = [NSRegularExpression regularExpressionWithPattern:@" loop=\"[^\"]*\"" options:0 error:nil];
    head = [old stringByReplacingMatchesInString:head options:0 range:NSMakeRange(tag.location, head.length - tag.location) withTemplate:@""];
    NSString *nx = [NSString stringWithFormat:@"%@ loop=\"%@\"%@", head, xmlEscape(path), tail];
    NSMutableDictionary *nd = [d mutableCopy];
    nd[@"jucePluginState"] = jucefromXml(nx);
    CFPropertyListRef npl = (__bridge CFPropertyListRef)nd;
    st = AudioUnitSetProperty(au, kAudioUnitProperty_ClassInfo, kAudioUnitScope_Global, 0, &npl, sizeof npl);
    return st == noErr;
}

// ---------------------------------------------------------------- fenêtre du plugin
static NSView *openEditor(AudioUnit au, NSWindow **outWin) {
    UInt32 sz = 0;
    Boolean w = 0;
    OSStatus st = AudioUnitGetPropertyInfo(au, kAudioUnitProperty_CocoaUI, kAudioUnitScope_Global, 0, &sz, &w);
    CHECK(st == noErr && sz >= sizeof(AudioUnitCocoaViewInfo), "fenêtre Cocoa annoncée (code %d)", (int)st);
    if (st != noErr) return nil;
    AudioUnitCocoaViewInfo *info = (AudioUnitCocoaViewInfo *)calloc(1, sz);
    st = AudioUnitGetProperty(au, kAudioUnitProperty_CocoaUI, kAudioUnitScope_Global, 0, info, &sz);
    if (st != noErr || !info->mCocoaAUViewBundleLocation) { free(info); CHECK(0, "fenêtre Cocoa lue"); return nil; }
    NSURL *url = (__bridge_transfer NSURL *)info->mCocoaAUViewBundleLocation;
    NSString *clsName = (__bridge_transfer NSString *)info->mCocoaAUViewClass[0];
    free(info);
    NSBundle *b = [NSBundle bundleWithURL:url];
    [b load];
    Class c = [b classNamed:clsName];
    CHECK(c != nil, "classe de la fenêtre trouvée dans le paquet du plugin (comme Logic / GarageBand)");
    if (!c) return nil;
    NSObject<AUCocoaUIBase> *factory = [[c alloc] init];
    NSView *v = [factory uiViewForAudioUnit:au withSize:NSMakeSize(1000, 700)];
    CHECK(v != nil && v.frame.size.width > 100 && v.frame.size.height > 100, "fenêtre du plugin créée (%.0f x %.0f)",
          v.frame.size.width, v.frame.size.height);
    if (!v) return nil;
    NSWindow *win = [[NSWindow alloc] initWithContentRect:v.frame styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable
                                                  backing:NSBackingStoreBuffered defer:NO];
    win.releasedWhenClosed = NO;
    [win setContentView:v];
    [win orderFront:nil];
    *outWin = win;
    return v;
}

// joue « sec » secondes (rendu de 512 images, la boucle de messages tourne entre les blocs) ; renvoie la crête
static float play(AudioUnit au, double sec) {
    float peak = 0;
    const int blocks = (int)(sec * kRate / 512);
    for (int i = 0; i < blocks; i++) {
        render(au, 512, 1, &peak);
        if (i % 4 == 0) spin(0.005);
    }
    return peak;
}

// ---------------------------------------------------------------- gardien (Logic Pro 13)
static const int g_sigs[] = {SIGURG, SIGSEGV, SIGBUS, SIGILL, SIGTRAP, SIGABRT, SIGFPE, SIGPROF, SIGUSR1, SIGUSR2};
#define NSIGS (int)(sizeof g_sigs / sizeof g_sigs[0])
static struct sigaction g_old[NSIGS];
static _Atomic int g_cnt[NSIGS];
static _Atomic int g_run = 1;
static void guard(int sig, siginfo_t *si, void *uc) {
    for (int i = 0; i < NSIGS; i++) {
        if (g_sigs[i] != sig) continue;
        atomic_fetch_add(&g_cnt[i], 1);
        if (g_old[i].sa_flags & SA_SIGINFO) { if (g_old[i].sa_sigaction) g_old[i].sa_sigaction(sig, si, uc); }
        else if (g_old[i].sa_handler != SIG_DFL && g_old[i].sa_handler != SIG_IGN) g_old[i].sa_handler(sig);
        return;
    }
}
static int g_noLicence = 0;  // --sans-licence : aucun son ne doit sortir
static _Atomic float g_guardPeak = 0;
static void *audioLoop(void *p) {
    AudioUnit au = (AudioUnit)p;
    while (atomic_load(&g_run)) {
        float pk = 0;
        render(au, 512, 1, &pk);
        if (pk > atomic_load(&g_guardPeak)) atomic_store(&g_guardPeak, pk);
        usleep(10000);  // ≈ un bloc de 512 images toutes les 10 ms
    }
    return NULL;
}
static int guardTest(AudioComponent comp, NSString *loop) {
    AudioUnit au = NULL;
    OSStatus st = AudioComponentInstanceNew(comp, &au);
    CHECK(st == noErr && au, "gardien : instance créée");
    if (!au) return 1;
    configure(au);
    installHost(au);
    st = AudioUnitInitialize(au);
    CHECK(st == noErr, "gardien : initialisation");
    for (int i = 0; i < NSIGS; i++) {  // posé après le chargement du plugin, comme Logic
        struct sigaction sa;
        memset(&sa, 0, sizeof sa);
        sa.sa_sigaction = guard;
        sa.sa_flags = SA_SIGINFO | SA_ONSTACK | SA_RESTART;
        sigemptyset(&sa.sa_mask);
        sigaction(g_sigs[i], &sa, &g_old[i]);
    }
    CHECK(loadLoopByState(au, loop), "gardien : loop chargée par l'état du plugin");
    setPlaying(1);
    pthread_t th;
    pthread_create(&th, NULL, audioLoop, au);
    NSWindow *w = nil;
    NSView *v = openEditor(au, &w);
    for (int k = 0; k < 120; k++) {  // 12 s de jeu, avec des pads du Set Live et des sauvegardes automatiques
        if (k % 15 == 0) MusicDeviceMIDIEvent(au, 0x90, 24 + (k / 15) % 4, 100, 64);
        if (k % 20 == 0) {
            CFPropertyListRef p2 = NULL;
            UInt32 s2 = sizeof p2;
            if (AudioUnitGetProperty(au, kAudioUnitProperty_ClassInfo, kAudioUnitScope_Global, 0, &p2, &s2) == noErr && p2) CFRelease(p2);
        }
        spin(0.1);
    }
    atomic_store(&g_run, 0);
    pthread_join(th, NULL);
    if (v) [w close];
    spin(0.3);
    int total = 0;
    static const char *names[] = {"SIGURG", "SIGSEGV", "SIGBUS", "SIGILL", "SIGTRAP", "SIGABRT", "SIGFPE", "SIGPROF", "SIGUSR1", "SIGUSR2"};
    for (int i = 0; i < NSIGS; i++) {
        int c = atomic_load(&g_cnt[i]);
        total += c;
        if (c) printf("      signal %s : %d fois\n", names[i], c);
    }
    CHECK(g_noLicence ? atomic_load(&g_guardPeak) < 1e-3f : (atomic_load(&g_guardPeak) > 0.01f && atomic_load(&g_guardPeak) < 1e8f),
          "gardien : la loop joue pendant la surveillance (crête %.3f)", atomic_load(&g_guardPeak));
    CHECK(total == 0, "gardien : aucun signal pendant 12 s de jeu (ce que Logic Pro 13 prendrait pour un plantage) : %d", total);
    AudioUnitUninitialize(au);
    AudioComponentInstanceDispose(au);
    printf("\n%s (%d échec(s))\n", fails ? "GARDIEN : PROBLÈME" : "GARDIEN : TOUT VA BIEN", fails);
    return fails ? 1 : 0;
}

// ---------------------------------------------------------------- test principal
// --sans-licence : machine de test sans licence (pas de démo) : le son doit rester coupé, tout le reste est vérifié
static int heard(float p) { return g_noLicence ? p < 1e-3f : (p > 0.01f && p < 8.f); }

int main(int argc, char **argv) {
    for (int i = 2; i < argc; i++)
        if (strcmp(argv[i], "--sans-licence") == 0) g_noLicence = 1;
    @autoreleasepool {
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyAccessory];
        if (argc < 2) {
            printf("Utilisation : au_logic_test <loop.wav|mp3> [--gardien]\n");
            return 2;
        }
        NSString *loop = [[NSString stringWithUTF8String:argv[1]] stringByStandardizingPath];
        if (![loop isAbsolutePath]) loop = [[[NSFileManager defaultManager] currentDirectoryPath] stringByAppendingPathComponent:loop];
        CHECK([[NSFileManager defaultManager] fileExistsAtPath:loop], "loop de test : %s", loop.UTF8String);

        AudioComponentDescription d = {kAudioUnitType_MusicDevice, 'Alpr', 'Aflp', 0, 0};
        AudioComponent comp = AudioComponentFindNext(NULL, &d);
        CHECK(comp != NULL, "Audio Unit « African Loops Pro » trouvée");
        if (!comp) return 1;
        UInt32 ver = 0;
        AudioComponentGetVersion(comp, &ver);
        printf("      version annoncée : %u.%u.%u\n", ver >> 16, (ver >> 8) & 0xFF, ver & 0xFF);
        if (argc > 2 && strcmp(argv[2], "--gardien") == 0) return guardTest(comp, loop);
        if (argc > 2 && strcmp(argv[2], "--verrouille") == 0) {  // sans licence : le plugin doit rester muet
            AudioUnit au = NULL;
            AudioComponentInstanceNew(comp, &au);
            if (!au) return 1;
            configure(au);
            installHost(au);
            AudioUnitInitialize(au);
            CHECK(loadLoopByState(au, loop), "verrouillé : loop chargée");
            setPlaying(1);
            float pk = play(au, 6.0);
            CHECK(pk < 1e-3f, "verrouillé : sans licence, aucun son (crête %.5f)", pk);
            AudioUnitUninitialize(au);
            AudioComponentInstanceDispose(au);
            printf("\n%s (%d échec(s))\n", fails ? "LICENCE : PROBLÈME" : "LICENCE : TOUT VA BIEN", fails);
            return fails ? 1 : 0;
        }

        AudioUnit au = NULL;
        OSStatus st = AudioComponentInstanceNew(comp, &au);
        CHECK(st == noErr && au, "instance créée (code %d)", (int)st);
        if (!au) return 1;
        configure(au);
        installHost(au);
        st = AudioUnitInitialize(au);
        CHECK(st == noErr, "initialisation 48 kHz, blocs jusqu'à 1024 (code %d)", (int)st);

        // à l'arrêt, sans loop : silence, aucune valeur aberrante, quelles que soient les tailles de bloc
        int bad = 0;
        float peak = 0;
        for (int blk = 0; blk < 300; blk++) {
            UInt32 n = (blk % 3 == 0) ? 1024 : (blk % 3 == 1 ? 256 : 137);
            if (blk % 25 == 0) MusicDeviceMIDIEvent(au, 0x90, 24 + blk % 8, 100, (UInt32)(blk % n));  // pads du Set Live (vides)
            if (render(au, n, blk % 2, &peak) != noErr) bad++;
        }
        CHECK(bad == 0, "300 blocs de tailles variées, tampons fournis ou non (erreurs : %d)", bad);
        CHECK(peak < 1e-3f, "silence à l'arrêt (crête %.5f)", peak);
        // bloc plus grand que la taille maximale : refusé proprement (règle d'Apple), sans plantage
        {
            static float L[4096], R[4096];
            struct { AudioBufferList l; AudioBuffer extra; } abl;
            abl.l.mNumberBuffers = 2;
            abl.l.mBuffers[0] = (AudioBuffer){1, 2048 * 4, L};
            abl.l.mBuffers[1] = (AudioBuffer){1, 2048 * 4, R};
            AudioTimeStamp ts = {0};
            ts.mFlags = kAudioTimeStampSampleTimeValid;
            AudioUnitRenderActionFlags fl = 0;
            OSStatus big = AudioUnitRender(au, &fl, &ts, 0, 2048, &abl.l);
            CHECK(1, "bloc de 2048 (au-delà de 1024) : réponse %d, sans plantage", (int)big);
        }

        // une vraie loop, chargée par l'état du plugin (ouverture d'un projet), puis Play de l'hôte
        CHECK(loadLoopByState(au, loop), "loop chargée par l'état du plugin (comme un projet Logic)");
        for (int i = 0; i < 40; i++) { render(au, 512, 1, NULL); spin(0.05); }  // le temps de préparer la loop
        setPlaying(1);
        peak = play(au, 8.0);
        CHECK(heard(peak), "Play de l'hôte : la loop joue, le son sort du plugin (crête %.3f)", peak);
        setPlaying(0);
        play(au, 4.0);
        peak = play(au, 1.0);
        CHECK(peak < 1e-3f, "Stop de l'hôte : la loop s'arrête (crête %.5f)", peak);
        // changement de tempo de l'hôte en cours de lecture
        g_bpm = 130;
        setPlaying(1);
        peak = play(au, 4.0);
        CHECK(heard(peak), "tempo de l'hôte changé (130) : la loop joue toujours (crête %.3f)", peak);
        g_bpm = 100;

        // état du projet : lecture puis rechargement, pendant la lecture
        CFPropertyListRef pl = NULL;
        UInt32 sz = sizeof pl;
        st = AudioUnitGetProperty(au, kAudioUnitProperty_ClassInfo, kAudioUnitScope_Global, 0, &pl, &sz);
        CHECK(st == noErr && pl, "état du plugin lu (sauvegarde du projet)");
        if (pl) {
            st = AudioUnitSetProperty(au, kAudioUnitProperty_ClassInfo, kAudioUnitScope_Global, 0, &pl, sizeof pl);
            CHECK(st == noErr, "état du plugin rechargé (ouverture du projet)");
            CFRelease(pl);
        }
        peak = play(au, 3.0);
        CHECK(heard(peak), "après rechargement du projet : la loop joue (crête %.3f)", peak);

        // fenêtre du plugin : ouverture, son pendant qu'elle est ouverte, fermeture, réouverture
        for (int round = 1; round <= 2; round++) {
            NSWindow *win = nil;
            NSView *v = openEditor(au, &win);
            if (v) {
                peak = play(au, 1.5);
                CHECK(v.window == win, "ouverture %d : la vue est dans la fenêtre", round);
                CHECK(heard(peak), "ouverture %d : la loop joue avec la fenêtre ouverte (crête %.3f)", round, peak);
                [win close];
                win = nil;
                v = nil;
                play(au, 2.0);
                CHECK(1, "ouverture %d : fenêtre fermée sans plantage", round);
            }
        }
        // Logic 13 : la MÊME vue est gardée à la fermeture, puis remise dans une nouvelle fenêtre
        {
            NSWindow *w1 = nil;
            NSView *kept = openEditor(au, &w1);
            if (kept) {
                play(au, 0.5);
                [w1 setContentView:[[NSView alloc] initWithFrame:kept.frame]];
                [w1 close];
                w1 = nil;
                CHECK(kept.window == nil, "Logic 13 : vue retirée de sa fenêtre");
                play(au, 4.0);
                NSWindow *w2 = [[NSWindow alloc] initWithContentRect:kept.frame styleMask:NSWindowStyleMaskTitled | NSWindowStyleMaskClosable
                                                             backing:NSBackingStoreBuffered defer:NO];
                w2.releasedWhenClosed = NO;
                [w2 setContentView:kept];
                [w2 orderFront:nil];
                peak = play(au, 1.0);
                CHECK(kept.window == w2 && kept.subviews.count + 1 > 0, "Logic 13 : la même vue est de nouveau affichée");
                CHECK(heard(peak), "Logic 13 : la loop joue toujours (crête %.3f)", peak);
                [w2 close];
                play(au, 0.5);
            }
        }
        setPlaying(0);
        play(au, 1.0);

        AudioUnitUninitialize(au);
        st = AudioComponentInstanceDispose(au);
        CHECK(st == noErr, "instance fermée");
        // deuxième instance après la première (Logic crée et détruit souvent des instances)
        st = AudioComponentInstanceNew(comp, &au);
        CHECK(st == noErr && au, "deuxième instance créée");
        if (au) {
            configure(au);
            AudioUnitInitialize(au);
            CHECK(render(au, 512, 1, NULL) == noErr, "deuxième instance : rendu");
            AudioUnitUninitialize(au);
            AudioComponentInstanceDispose(au);
        }
        printf("\n%s (%d échec(s))\n", fails ? "TEST LOGIC : PROBLÈME" : "TEST LOGIC : TOUT VA BIEN", fails);
        return fails ? 1 : 0;
    }
}
