// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

// Force-included only for the JUCE 7 macOS windowing implementation and
// the juceaide bootstrap. AppKit snapshots the content view, which may omit
// compositor-only content and child windows.
#if defined(__APPLE__) && defined(__OBJC__)
#include <Availability.h>
#if __MAC_OS_X_VERSION_MAX_ALLOWED >= 150000
#import <AppKit/AppKit.h>
#import <CoreGraphics/CoreGraphics.h>

static inline CGImageRef showmidiCopyWindowContentImage (CGRect, CGWindowListOption,
                                                        CGWindowID windowID, CGWindowImageOption)
{
    for (NSWindow* window in [[NSApplication sharedApplication] windows])
    {
        if ((CGWindowID) [window windowNumber] != windowID)
            continue;

        NSView* view = [window contentView];
        const NSRect bounds = [view bounds];
        if (view == nil || NSIsEmptyRect (bounds))
            break;

        NSBitmapImageRep* bitmap = [view bitmapImageRepForCachingDisplayInRect: bounds];
        if (bitmap == nil)
            break;

        [view cacheDisplayInRect: bounds toBitmapImageRep: bitmap];
        CGImageRef image = [bitmap CGImage];
        if (image != nullptr)
            return CGImageRetain (image);
        break;
    }

    // JUCE 7 expects a retained, non-null image and releases it after use.
    const auto space = CGColorSpaceCreateDeviceRGB();
    const auto context = CGBitmapContextCreate (nullptr, 1, 1, 8, 4, space,
                                                kCGImageAlphaPremultipliedLast);
    CGColorSpaceRelease (space);
    if (context == nullptr)
        return nullptr;
    const auto image = CGBitmapContextCreateImage (context);
    CGContextRelease (context);
    return image;
}

#define CGWindowListCreateImage showmidiCopyWindowContentImage
#endif
#endif
