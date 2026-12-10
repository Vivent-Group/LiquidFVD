#import <Cocoa/Cocoa.h>
#include "MouseLook.h"

static id gMonitor = nil;

void macMouseLookBegin(mouseLookCallback callback, void* context)
{
    if(gMonitor) return;
    CGAssociateMouseAndMouseCursorPosition(false);     // cursor stays put, deltas keep coming
    NSEventMask mask = NSEventMaskMouseMoved | NSEventMaskLeftMouseDragged
                     | NSEventMaskRightMouseDragged | NSEventMaskOtherMouseDragged;
    gMonitor = [[NSEvent addLocalMonitorForEventsMatchingMask:mask handler:^NSEvent*(NSEvent* event) {
        callback([event deltaX], [event deltaY], context);
        return event;
    }] retain];
}

void macMouseLookEnd()
{
    if(gMonitor) {
        [NSEvent removeMonitor:gMonitor];
        [gMonitor release];
        gMonitor = nil;
    }
    CGAssociateMouseAndMouseCursorPosition(true);
}
