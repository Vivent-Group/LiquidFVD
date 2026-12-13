#ifndef NL2ELEMIMPORTER_H
#define NL2ELEMIMPORTER_H

#include <QList>
#include <QString>
#include "mnode.h"

// Reads a NoLimits 2 element (.nl2elem, XML: spline vertices + roll nodes) and samples the
// spline into nodes (vPos = heart line, vDir, vLat), every `step` metres, starting at (0,0,0).
bool importNL2Element(const QString& fileName, QList<mnode>& nodes, QString* error, float step = 0.05f);

#endif // NL2ELEMIMPORTER_H
