#ifndef MOUSELOOK_H
#define MOUSELOOK_H

// macOS mouse look for the 3D view: the cursor stays where it is and the raw mouse movement
// (NSEvent deltaX / deltaY, in points; y positive = downwards) is reported to the callback.
// No cursor warping, so nothing jumps and no movement is lost.
typedef void (*mouseLookCallback)(double dx, double dy, void* context);
void macMouseLookBegin(mouseLookCallback callback, void* context);
void macMouseLookEnd();

#endif // MOUSELOOK_H
