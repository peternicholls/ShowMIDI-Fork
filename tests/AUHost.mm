#import <Cocoa/Cocoa.h>
#import <AudioToolbox/AudioToolbox.h>
#import <AudioToolbox/AUCocoaUIView.h>
#import <CoreMIDI/CoreMIDI.h>
#include <atomic>
#include <thread>
#include <cstdio>
#include <cstdlib>

static void check(OSStatus s, const char* operation)
{
    if (s != noErr) {
        fprintf(stderr, "%s failed: %d\n", operation, (int)s);
        exit(1);
    }
}

struct Counts {
    std::atomic<int> messages { 0 };
    std::atomic<int> mismatches { 0 };
};

static OSStatus midiOut(void* context, const AudioTimeStamp*, UInt32, const MIDIPacketList* list)
{
    auto& counts = *static_cast<Counts*>(context);
    const MIDIPacket* packet = &list->packet[0];
    for (UInt32 i = 0; i < list->numPackets; ++i) {
        // The host sends one three-byte CC per render.
        if (packet->length != 3 || packet->data[0] != 0xb0 || packet->data[1] != 74
            || packet->data[2] != 80)
            ++counts.mismatches;
        ++counts.messages;
        packet = MIDIPacketNext(packet);
    }
    return noErr;
}

static NSView* makeView(AudioUnit unit)
{
    UInt32 size = 0;
    Boolean writable = false;
    check(AudioUnitGetPropertyInfo(unit, kAudioUnitProperty_CocoaUI, kAudioUnitScope_Global,
                                   0, &size, &writable), "CocoaUI info");
    auto* info = static_cast<AudioUnitCocoaViewInfo*>(calloc(1, size));
    check(AudioUnitGetProperty(unit, kAudioUnitProperty_CocoaUI, kAudioUnitScope_Global,
                               0, info, &size), "CocoaUI");
    NSURL* url = (__bridge NSURL*)info->mCocoaAUViewBundleLocation;
    NSString* className = (__bridge NSString*)info->mCocoaAUViewClass[0];
    NSBundle* bundle = [NSBundle bundleWithURL:url];
    if (![bundle load]) { fprintf(stderr, "Cocoa bundle load failed\n"); exit(1); }
    Class cls = [bundle classNamed:className];
    id<AUCocoaUIBase> factory = [[cls alloc] init];
    NSView* view = [factory uiViewForAudioUnit:unit withSize:NSMakeSize(500, 700)];
    if (!view) { fprintf(stderr, "Cocoa view failed\n"); exit(1); }
    if (info->mCocoaAUViewBundleLocation) CFRelease(info->mCocoaAUViewBundleLocation);
    if (info->mCocoaAUViewClass[0]) CFRelease(info->mCocoaAUViewClass[0]);
    free(info);
    return view;
}

static NSData* capture(NSView* view)
{
    [view displayIfNeeded];
    NSBitmapImageRep* bitmap = [view bitmapImageRepForCachingDisplayInRect:view.bounds];
    [view cacheDisplayInRect:view.bounds toBitmapImageRep:bitmap];
    return [bitmap representationUsingType:NSBitmapImageFileTypePNG properties:@{}];
}

int main(int argc, const char** argv)
{
    @autoreleasepool {
        [NSApplication sharedApplication];
        [NSApp setActivationPolicy:NSApplicationActivationPolicyProhibited];
        AudioComponentDescription desc = { kAudioUnitType_MIDIProcessor, 'shmi', 'Uwyn', 0, 0 };
        auto component = AudioComponentFindNext(nullptr, &desc);
        if (!component) { fprintf(stderr, "AU not registered\n"); return 1; }
        AudioUnit unit = nullptr;
        check(AudioComponentInstanceNew(component, &unit), "open");
        Counts counts;
        AUMIDIOutputCallbackStruct callback = { midiOut, &counts };
        check(AudioUnitSetProperty(unit, kAudioUnitProperty_MIDIOutputCallback, kAudioUnitScope_Global,
                                  0, &callback, sizeof(callback)), "MIDI output callback");
        check(AudioUnitInitialize(unit), "initialize");
        std::atomic<bool> started { false }, play { false }, stop { false };
        std::atomic<int> blocks { 0 };
        std::thread render([&] {
            AudioTimeStamp time = {};
            time.mFlags = kAudioTimeStampSampleTimeValid;
            float left[128] = {}, right[128] = {};
            struct { UInt32 count; AudioBuffer buffers[2]; } storage = {};
            storage.count = 2;
            storage.buffers[0] = { 1, sizeof(left), left };
            storage.buffers[1] = { 1, sizeof(right), right };
            auto* buffers = reinterpret_cast<AudioBufferList*>(&storage);
            AudioUnitRenderActionFlags flags = 0;
            started = true;
            while (!play) std::this_thread::yield();
            while (!stop && blocks < 20000) {
                check(MusicDeviceMIDIEvent(unit, 0xb0, 74, 80, 0), "MIDI input");
                check(AudioUnitRender(unit, &flags, &time, 0, 128, buffers), "render");
                time.mSampleTime += 128;
                ++blocks;
                std::this_thread::sleep_for(std::chrono::microseconds(500));
            }
        });
        while (!started) std::this_thread::yield();
        int cycles = 0;
        bool changed = false;
        for (; cycles < 100 && blocks < 20000; ++cycles) {
            @autoreleasepool {
                NSWindow* window = [[NSWindow alloc] initWithContentRect:NSMakeRect(0, 0, 500, 700)
                    styleMask:NSWindowStyleMaskTitled backing:NSBackingStoreBuffered defer:NO];
                window.releasedWhenClosed = NO;
                NSView* view = makeView(unit);
                [window setContentView:view];
                [window orderFront:nil];
                if (cycles == 0)
                {
                    [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.3]];
                    NSData* before = capture(view);
                    play = true;
                    [[NSRunLoop currentRunLoop] runUntilDate:[NSDate dateWithTimeIntervalSinceNow:0.5]];
                    NSData* after = capture(view);
                    changed = before.length && after.length && ![before isEqualToData:after];
                    if (argc == 2)
                    {
                        NSString* output = [NSString stringWithUTF8String:argv[1]];
                        [before writeToFile:[output stringByAppendingPathComponent:@"idle.png"] atomically:YES];
                        [after writeToFile:[output stringByAppendingPathComponent:@"cc74.png"] atomically:YES];
                    }
                    printf("AU snapshot changed=%d\n", changed);
                }
                auto until = [NSDate dateWithTimeIntervalSinceNow:0.01];
                [[NSRunLoop currentRunLoop] runUntilDate:until];
                [window setContentView:[[NSView alloc] initWithFrame:NSZeroRect]];
                [window close];
            }
        }
        stop = true;
        render.join();
        check(AudioUnitUninitialize(unit), "uninitialize");
        check(AudioComponentInstanceDispose(unit), "dispose");
        printf("editor cycles=%d render blocks=%d output packets=%d mismatches=%d\n",
               cycles, blocks.load(), counts.messages.load(), counts.mismatches.load());
        return changed && cycles == 100 && blocks > 0 && counts.messages == blocks && counts.mismatches == 0 ? 0 : 1;
    }
}
