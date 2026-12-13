#ifndef FORCEFIT_H
#define FORCEFIT_H

#include <QString>

class trackHandler;
class section;

// Turns a ridden, geometry-only section (an imported NoLimits element) into editable force
// sections on `target` (an empty track): the normal / lateral g and the roll speed along the
// ride are sampled and simplified into linear transitions, one force section per stretch,
// lift stretches (speed held at the anchor speed) as fixed-speed sections.
// `report` gets a short summary incl. how far the rebuilt track deviates from the original.
struct forceFitOptions {
    float tolNormal = 0.03f;    // g
    float tolLateral = 0.03f;   // g
    float tolRoll = 3.0f;       // deg/s
    float knotSpacing = 7.0f;   // m of track between the transitions (knots) of the rebuilt functions (max 0.5 s)
    float stiffness = 0.02f;    // how strongly the values stay at the original (vs. matching its orientation)
};

bool buildForceSections(trackHandler* target, section* reference, QString* report,
                        const forceFitOptions& opt = forceFitOptions());

#endif // FORCEFIT_H
