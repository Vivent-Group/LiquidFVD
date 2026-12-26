#ifndef SECTION_H
#define SECTION_H

/*
#    FVD++, an advanced coaster design tool for NoLimits
#    Copyright (C) 2012-2015, Stephan "Lenny" Alt <alt.stephan@web.de>
#
#    This program is free software: you can redistribute it and/or modify
#    it under the terms of the GNU General Public License as published by
#    the Free Software Foundation, either version 3 of the License, or
#    (at your option) any later version.
#
#    This program is distributed in the hope that it will be useful,
#    but WITHOUT ANY WARRANTY; without even the implied warranty of
#    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
#    GNU General Public License for more details.
#
#    You should have received a copy of the GNU General Public License
#    along with this program. If not, see <http://www.gnu.org/licenses/>.
*/

#include <QList>
#include <QVector>
#include <QString>
#include "mnode.h"
#include "function.h"
#include <sstream>

#define EULER true
#define QUATERNION false

#define TIME false
#define DISTANCE true

class track;

enum secType
{
    anchor,
    straight,
    curved,
    forced,
    geometric,
    bezier,
    nolimitscsv
};

class section
{
public:
    section(track* getParent, enum secType _type, mnode* first);
    virtual ~section();
    float length;
    virtual int updateSection(int node = 0) = 0;
    virtual int exportSection(std::fstream *file, mnode* anchor, float mPerNode, float fHeart, glm::vec3& vHeartLat, glm::vec3& Norm, float fRollThresh);
    virtual void fillPointList(QList<glm::vec4> &List, QList<glm::vec3> &Normals, mnode* anchor, float mPerNode, float fHeart);
    virtual void iFillPointList(QList<int> &List, float mPerNode);
    void         Split(QList<int> &List, int l, int r, float total, float min);
    virtual void fFillPointList(QList<int> &List, float mPerNode);
    virtual void saveSection(std::fstream& file) = 0;
    virtual void loadSection(std::fstream& file) = 0;
    virtual void legacyLoadSection(std::fstream& file) = 0;
    virtual void saveSection(std::stringstream& file) = 0;
    virtual void loadSection(std::stringstream& file) = 0;
    virtual float getMaxArgument() = 0;
    virtual bool isLockable(func* _func) = 0;
    virtual bool isInFunction(int index, subfunc* func) = 0;
    float getSpeed();
    bool setLocked(eFunctype func, int _id, bool _active);
    void calcDirFromLast(int i);
	QVector<mnode> lNodes;
    track* parent;
    func* rollFunc;

    enum secType type;

    bool bSpeed;
    float fVel;

    bool bOrientation;
    bool bArgument;

    // Straight Section Parameters
    float fHLength;

    // Launch / brake (a straight section that changes the speed at a constant rate)
    // iLaunch: 0 = plain straight, 1 = launch, 2 = brake
    // fVel is the target speed, fAccel the acceleration / deceleration in m/s^2
    int iLaunch;
    float fAccel;
    bool bFromZero;     // launch: the train starts at standstill (e.g. out of the station)
    bool isLaunch() const { return iLaunch == 1; }
    bool isBrake() const { return iLaunch == 2; }
    bool isTilt() const { return iLaunch == 3; }     // tilt track: held by a brake, released from standstill
    float fHoldTime;    // tilt: seconds the train is held before it is released
    float fTiltAngle;   // tilt: how far the track tips over, deg (+ = nose down, - = nose up)
    float fTiltTime;    // tilt: seconds the tipping takes
    int iReleaseNode;   // tilt: local node where the brake lets go (computed)
    float fWaitTime;      // tilt: s the train waits level after stopping, before the tipping starts
    float fLegacySequence; // tilt: sequence time from files of LiquidFVD 0.81 (turned into fWaitTime once)
    int iMiddleNode;    // tilt: local node where the train has stopped, its middle at the track's middle (computed)
    int iTipStart;      // tilt: local node where the tipping starts (computed)
    bool tiltReady() const { return isTilt() && iMiddleNode > 0 && iMiddleNode < lNodes.size(); }
    float tiltAngleAt(int localNode) const;       // tilt: how far the track has tipped at this node, deg
    glm::mat4 tiltMatrix(float angleDeg) const;   // tilt: turns the level track piece about the train's middle
    bool isSpeedSection() const { return iLaunch != 0; }

    // Fixed speed as a drive (LiquidFVD): below fVel the drive pushes with up to fDriveAccel (m/s^2),
    // above it a brake slows the train with up to fDriveBrake; gravity and friction always act.
    // iDriveMode 1 = speed hard-set to fVel like FVD++ (for comparing old projects).
    int iDriveMode;
    float fDriveAccel;
    float fDriveBrake;
    void applyDrive(mnode* curNode);
    // drive mode on a fixed speed section: shape built at the set speed, then re-timed with the
    // real speed. mDriveMap: per new node, the (fractional) node of the shape it sits on.
    bool driveResample() const { return iDriveMode == 0 && !bSpeed && !isSpeedSection(); }
    void finishDrive();
    QVector<float> mDriveMap;
    bool driveIsDefault() const;
    void saveDrive(std::fstream& file);       // "DRV" record after every section
    void saveDrive(std::stringstream& file);
    void loadDrive(std::fstream& file);       // after the "DRV" tag
    void loadDrive(std::stringstream& file);

    // Curved Section Parameters
    float fAngle;
    float fRadius;
    float fDirection;
    float fLeadIn;
    float fLeadOut;

    // Forced/Geometric Section Parameters
    int iTime;
    func* normForce;
    func* latForce;
    QString sName;

    // Bezier Section Parameters
    QList<bezier_t*> bezList;
    QList<glm::vec3> supList;
};

#endif // SECTION_H
