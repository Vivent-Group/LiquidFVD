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

#include "secstraight.h"
#include "exportfuncs.h"
#include "mnode.h"
#include "optionsmenu.h"

#include <cmath>

using namespace std;

secstraight::secstraight(track* getParent, mnode* first, float getlength) : section(getParent, straight, first)
{
    this->fHLength = getlength;
    this->bArgument = TIME;
    this->bOrientation = QUATERNION;
    bSpeed = 0;
    fVel = 10;
}

void secstraight::changelength(float newlength)
{
    this->fHLength = newlength;
    this->updateSection();
}

float secstraight::launchStartSpeed()
{
    if(isLaunch() && bFromZero) return 0.f;
    return lNodes.size() ? lNodes[0].fVel : 0.f;
}

// distance needed to reach the target speed
float secstraight::launchLength()
{
    float v0 = launchStartSpeed();
    float v1 = fVel;
    float a = fAccel > 0.01f ? fAccel : 0.01f;
    if(isLaunch() && v1 <= v0) return 0.f;
    if(isBrake() && v1 >= v0) return 0.f;
    return std::fabs(v1*v1 - v0*v0)/(2.f*a);
}

float secstraight::launchDuration()
{
    float a = fAccel > 0.01f ? fAccel : 0.01f;
    return std::fabs(fVel - launchStartSpeed())/a;
}

// Launch / brake: the speed changes at a constant rate fAccel (m/s^2) until it reaches fVel.
// Integrated in fixed time steps of 1/F_HZ like every other section, so node index = ride time
// and the POV ride / play head show the real acceleration.
// Tilt track: the brake holds the train - its middle at the middle of the tilt track - at
// standstill, for fHoldTime seconds, then lets go. From there it rolls with gravity, friction
// and air resistance only. The half behind the train's middle is only geometry (a few ms).
int secstraight::updateTilt()
{
    if(lNodes.size() > 1) lNodes.erase(lNodes.begin()+1, lNodes.end());   // one step, not O(n^2)
    lNodes[0].updateNorm();
    float L = getMaxArgument();
    if(!(L > 0.02f)) L = 0.02f;
    fHoldTime = qMax(0.f, fHoldTime);
    fTiltTime = qMax(0.f, fTiltTime);
    fTiltAngle = qBound(-180.f, fTiltAngle, 180.f);
    fWaitTime = qMax(0.f, fWaitTime);
    fHLength = L;

    float diff = lNodes[0].fRollSpeed;
    rollFunc->funcList.at(0)->translateValues(diff);
    rollFunc->translateValues(rollFunc->funcList.at(0));

    auto advance = [&](float ds, float vel, float sTotal) {
        lNodes.append(lNodes.last());
        int k = lNodes.size()-1;
        mnode* prevNode = &lNodes[k-1];
        mnode* curNode = &lNodes[k];
        curNode->vPos += curNode->vDir*ds;
        curNode->setRoll(0.f);
        curNode->forceNormal = -curNode->vNorm.y;
        curNode->forceLateral = -curNode->vLat.y;
        curNode->fDistFromLast = glm::distance(curNode->vPosHeart(parent->fHeart), prevNode->vPosHeart(parent->fHeart));
        curNode->fTotalLength += curNode->fDistFromLast;
        curNode->fHeartDistFromLast = glm::distance(curNode->vPos, prevNode->vPos);
        curNode->fTotalHeartLength += curNode->fHeartDistFromLast;
        curNode->fRollSpeed = 0.f;
        calcDirFromLast(k);
        curNode->fAngleFromLast = 0.0;
        curNode->fDirFromLast = 0.0;
        curNode->fYawFromLast = 0.0;
        curNode->fPitchFromLast = 0.0;
        curNode->fTrackAngleFromLast = 0.0;
        curNode->fVel = vel;
        curNode->fEnergy = 0.5f*vel*vel + F_G*(parent->potHeight(curNode) + curNode->fTotalLength*parent->fFriction);
        Q_UNUSED(sTotal)
    };

    // 1) the train drives in at the speed it arrives with and the brakes stop it evenly so that
    //    its middle stands at the middle of the level track (slow arrivals are pushed in by tyres)
    {
        float v0 = qMax(lNodes[0].fVel, 1.f);
        float T = L/v0;                                   // s = v0*T/2 = L/2
        int N = qMax(1, (int)(T*F_HZ + 0.5f));
        T = N/F_HZ;
        float vIn = L/T;
        float sPrev = 0.f;
        for(int k = 1; k <= N; ++k) {
            float t = k/F_HZ;
            float sk = vIn*(t - t*t/(2.f*T));
            float vk = vIn*(1.f - t/T);
            if(k == N) { sk = 0.5f*L; vk = 0.f; }
            advance(sk - sPrev, vk, sk);
            sPrev = sk;
        }
    }
    iMiddleNode = lNodes.size()-1;
    // 1b) waits level for the wait time before the tipping starts
    {
        float entry = iMiddleNode/F_HZ;
        if(fLegacySequence > 0.f) {        // older files gave the whole sequence: keep their timing
            fWaitTime = qMax(0.f, fLegacySequence - entry - fTiltTime - fHoldTime);
            fLegacySequence = 0.f;
        }
        float wait = fWaitTime;
        int waitNodes = (int)(qMax(0.f, wait)*F_HZ + 0.5f);
        for(int k = 0; k < waitNodes; ++k) advance(0.f, 0.f, 0.f);
    }
    iTipStart = lNodes.size()-1;
    // 2) the track tips over around the train's middle - the train stands, only its attitude turns
    int tipNodes = (int)(fTiltTime*F_HZ + 0.5f);
    if(std::fabs(fTiltAngle) > 1e-3f) {
        if(tipNodes < 1) tipNodes = 1;
        float done = 0.f;
        for(int k = 1; k <= tipNodes; ++k) {
            // smooth start and stop of the tipping drive
            float u = (float)k/tipNodes;
            float target = fTiltAngle*(0.5f - 0.5f*std::cos(u*F_PI));
            float d = TO_RAD(target - done);
            done = target;
            advance(0.f, 0.f, 0.f);
            mnode* n = &lNodes.last();
            // pitch about the lateral axis: nose towards vNorm (down) for positive angles
            n->vDir = glm::normalize(n->vDir*std::cos(d) + n->vNorm*std::sin(d));
            n->updateNorm();
            n->forceNormal = -n->vNorm.y;
            n->forceLateral = -n->vLat.y;
        }
    }
    // 3) held by the brake
    int hold = (int)(fHoldTime*F_HZ + 0.5f);
    for(int k = 0; k < hold; ++k) advance(0.f, 0.f, 0.f);
    iReleaseNode = lNodes.size()-1;
    // 4) released: rolls from standstill
    const float dt = 1.f/F_HZ;
    float s = 0.f, rest = 0.5f*L;
    float v = 0.f;
    const int maxNodes = 600*(int)F_HZ;
    int guard = 0;
    while(s < rest - 1e-5f && guard++ < maxNodes) {
        const mnode& last = lNodes.last();
        float along = -F_G*(last.vDir.y + parent->potSlope(last.fTotalLength)) - F_G*parent->fFriction - v*v*parent->fResistance;
        if(v <= 0.f && along <= 0.f) {
            qWarning("tilt track: the train does not roll at this angle");
            break;
        }
        float ds = v*dt + 0.5f*qMax(0.f, along)*dt*dt;
        if(s + ds > rest) ds = rest - s;
        float vNew = std::sqrt(qMax(0.f, v*v + 2.f*along*ds));
        advance(ds, vNew, s);
        s += ds;
        v = vNew;
    }
    if(lNodes.size()) length = lNodes.last().fTotalLength - lNodes.first().fTotalLength;
    else length = 0;
    return 0;
}

int secstraight::updateLaunch()
{
    if(isTilt()) return updateTilt();
    if(lNodes.size() > 1) lNodes.erase(lNodes.begin()+1, lNodes.end());   // one step, not O(n^2)
    lNodes[0].updateNorm();

    if(isLaunch() && bFromZero) {
        lNodes[0].fVel = 0.f;
        lNodes[0].fEnergy = F_G*(parent->potHeight(&lNodes[0]) + lNodes[0].fTotalLength*parent->fFriction);
    }

    // the section has its own length: the speed changes at fAccel until the target is reached,
    // then stays constant. Too short: the section simply ends at the speed reached so far.
    float L = getMaxArgument();
    if(!(L > 0.01f)) L = 0.01f;
    fHLength = L;

    float diff = lNodes[0].fRollSpeed;
    rollFunc->funcList.at(0)->translateValues(diff);
    rollFunc->translateValues(rollFunc->funcList.at(0));

    const float dt = 1.f/F_HZ;
    const float a = (isBrake() ? -1.f : 1.f) * (fAccel > 0.01f ? fAccel : 0.01f);
    const float target = fVel;
    float v = lNodes[0].fVel;
    float fCurLength = 0.f;
    int numNodes = 1;
    const int maxNodes = 600*(int)F_HZ;    // 10 minutes - guards against nonsense input
    bool reached = (a > 0.f) ? (v >= target) : (v <= target);

    while(fCurLength < L - 1e-5f && numNodes < maxNodes) {
        float vNext = v;
        if(!reached) {
            vNext = v + a*dt;
            if((a > 0.f && vNext >= target) || (a < 0.f && vNext <= target)) {
                vNext = target;
                reached = true;
            }
        }
        float ds = 0.5f*(v + vNext)*dt;
        if(ds <= 1e-7f) {
            if(vNext <= 0.f) break;             // braked to a standstill
        }
        if(fCurLength + ds > L) {
            // last, partial step ends exactly at the section length
            float rest = L - fCurLength;
            float t = dt*rest/ds;
            vNext = v + (vNext - v)*t/dt;
            ds = rest;
        }
        v = vNext;

        lNodes.append(lNodes.last());
        mnode* prevNode = &lNodes[numNodes-1];
        mnode* curNode = &lNodes[numNodes];

        curNode->vPos += curNode->vDir*ds;
        fCurLength += ds;

        curNode->setRoll(rollFunc->getValue(fCurLength)*dt);
        curNode->forceNormal = -curNode->vNorm.y;
        curNode->forceLateral = -curNode->vLat.y;

        curNode->fDistFromLast = glm::distance(curNode->vPosHeart(parent->fHeart), prevNode->vPosHeart(parent->fHeart));
        curNode->fTotalLength += curNode->fDistFromLast;
        curNode->fHeartDistFromLast = glm::distance(curNode->vPos, prevNode->vPos);
        curNode->fTotalHeartLength += curNode->fHeartDistFromLast;
        curNode->fRollSpeed = rollFunc->getValue(fCurLength);

        calcDirFromLast(numNodes);
        curNode->fAngleFromLast = 0.0;
        curNode->fDirFromLast = 0.0;
        curNode->fYawFromLast = 0.0;
        curNode->fPitchFromLast = 0.0;
        if(fabs(curNode->fRollSpeed) < 0.001) {
            curNode->fTrackAngleFromLast = 0.0;
        }

        curNode->fVel = v;
        // energy as if the train had this speed here, so following physics sections continue from it
        curNode->fEnergy = 0.5f*v*v + F_G*(parent->potHeight(curNode) + curNode->fTotalLength*parent->fFriction);
        ++numNodes;
    }

    while(lNodes.size() > numNodes) {
        lNodes.removeLast();
    }
    if(lNodes.size()) length = lNodes.last().fTotalLength - lNodes.first().fTotalLength;
    else length = 0;
    return 0;
}

template<class S> static void saveLaunchT(section* s, S* file)
{
    int version = 5;
    writeBytes(file, (const char*)&version, sizeof(int));
    writeBytes(file, (const char*)&s->iLaunch, sizeof(int));
    writeBytes(file, (const char*)&s->fAccel, sizeof(float));
    writeBytes(file, (const char*)&s->bFromZero, sizeof(bool));
    writeBytes(file, (const char*)&s->fHoldTime, sizeof(float));
    writeBytes(file, (const char*)&s->fTiltAngle, sizeof(float));
    writeBytes(file, (const char*)&s->fTiltTime, sizeof(float));
    writeBytes(file, (const char*)&s->fWaitTime, sizeof(float));      // v5: wait time (v4: sequence time)
}

template<class S> static void loadLaunchT(section* s, S* file)
{
    int version = readInt(file);
    s->iLaunch = readInt(file);
    s->fAccel = readFloat(file);
    s->bFromZero = readBool(file);
    if(version >= 2) s->fHoldTime = readFloat(file);
    if(version >= 3) {
        s->fTiltAngle = readFloat(file);
        s->fTiltTime = readFloat(file);
    } else {
        s->fTiltAngle = 0.f;      // early tilt tracks did not tip over
    }
    if(!(s->fTiltAngle >= -180.f && s->fTiltAngle <= 180.f)) s->fTiltAngle = 0.f;
    if(!(s->fTiltTime >= 0.f && s->fTiltTime < 600.f)) s->fTiltTime = 3.f;
    float t = version >= 4 ? readFloat(file) : 0.f;
    if(!(t >= 0.f && t < 3600.f)) t = 0.f;
    if(version >= 5) { s->fWaitTime = t; s->fLegacySequence = 0.f; }
    else { s->fWaitTime = 0.f; s->fLegacySequence = t; }
    if(s->iLaunch < 0 || s->iLaunch > 3) s->iLaunch = 0;
    if(!(s->fHoldTime >= 0.f && s->fHoldTime < 3600.f)) s->fHoldTime = 0.f;
    if(!(s->fAccel > 0.01f && s->fAccel < 1000.f)) s->fAccel = 1.2f*F_G;
}

void secstraight::saveLaunch(std::fstream& file)       { saveLaunchT(this, &file); }
void secstraight::saveLaunch(std::stringstream& file)  { saveLaunchT(this, &file); }
void secstraight::loadLaunch(std::fstream& file)       { loadLaunchT(this, &file); }
void secstraight::loadLaunch(std::stringstream& file)  { loadLaunchT(this, &file); }

int secstraight::updateSectionInner(int)
{
    if(isSpeedSection()) return updateLaunch();
    //this->rollFunc->setMaxArgument(fHLength);

    int numNodes = 1;
    this->length = 0;
    fHLength = getMaxArgument();

    if(lNodes.size() > 1) lNodes.erase(lNodes.begin()+1, lNodes.end());   // one step, not O(n^2)

	lNodes[0].updateNorm();

	float diff = lNodes[0].fRollSpeed; // - rollFunc->funcList.at(0)]-startValue;
    rollFunc->funcList.at(0)->translateValues(diff);
    rollFunc->translateValues(rollFunc->funcList.at(0));

    bool lastNode = false;

    float fCurLength = 0.0f;

    while(fCurLength < this->fHLength - std::numeric_limits<float>::epsilon() && !lastNode) {
        lNodes.append(lNodes.last());

        float dTime;
		mnode* prevNode = &lNodes[numNodes-1];
		mnode* curNode = &lNodes[numNodes];

        if(curNode->fVel < 0.1f) {
            qWarning("train goes very slowly");
            break;
        }
        if(curNode->fVel/F_HZ < this->fHLength - fCurLength) {
            dTime = F_HZ;
        } else {
            lastNode = true;
            dTime = (curNode->fVel + std::numeric_limits<float>::epsilon())/(this->fHLength - fCurLength);
        }

        curNode->vPos += curNode->vDir*(curNode->fVel/dTime);

        fCurLength += curNode->fVel/dTime;

        curNode->setRoll(rollFunc->getValue(fCurLength)/dTime); //rollFunc->getValue((i+1)/10.0) - rollFunc->getValue(i/10.0));

        curNode->forceNormal = -curNode->vNorm.y;
        curNode->forceLateral = -curNode->vLat.y;

        curNode->fDistFromLast = glm::distance(curNode->vPosHeart(parent->fHeart), prevNode->vPosHeart(parent->fHeart));
        curNode->fTotalLength += curNode->fDistFromLast;
        curNode->fHeartDistFromLast = glm::distance(curNode->vPos, prevNode->vPos);
        curNode->fTotalHeartLength += curNode->fHeartDistFromLast;

        curNode->fRollSpeed = rollFunc->getValue(fCurLength);

        calcDirFromLast(numNodes);
        curNode->fAngleFromLast = 0.0;
        curNode->fDirFromLast = 0.0;
        curNode->fYawFromLast = 0.0;
        curNode->fPitchFromLast = 0.0;
		if(fabs(lNodes[numNodes].fRollSpeed) < 0.001) {
            curNode->fTrackAngleFromLast = 0.0;
        }

        if(bSpeed) {
            curNode->fEnergy -= (curNode->fVel*curNode->fVel*curNode->fVel/F_HZ * parent->fResistance);
            curNode->fVel = sqrt(2.f*(curNode->fEnergy-F_G*(parent->potHeight(curNode)+curNode->fTotalLength*parent->fFriction)));
        } else {
            applyDrive(curNode);   // fixed speed = a drive / brake, the physics keeps running
        }

        this->length += curNode->fDistFromLast;
        ++numNodes;
    }

	while(lNodes.size() > numNodes) {
		lNodes.removeLast();
	}

	if(lNodes.size()) length = lNodes.last().fTotalLength - lNodes.first().fTotalLength;
    else length = 0;

    //qDebug("Straight section Length:%f", this->length);
    return 0;
}

float secstraight::getMaxArgument()
{
    return rollFunc->getMaxArgument();
}

void secstraight::saveSection(std::fstream& file)
{
    file << (isSpeedSection() ? "LNC" : "STR");   // LNC = launch / brake (LiquidFVD)
    writeBytes(&file, (const char*)&bSpeed, sizeof(bool));

    int namelength = sName.length();
    std::string name = sName.toStdString();

    writeBytes(&file, (const char*)&namelength, sizeof(int));
    file << name;

    writeBytes(&file, (const char*)&fVel, sizeof(float));
    writeBytes(&file, (const char*)&fHLength, sizeof(float));
    rollFunc->saveFunction(file);
    if(isSpeedSection()) saveLaunch(file);
}

void secstraight::loadSection(std::fstream& file)
{
    bSpeed = readBool(&file);

    int namelength = readInt(&file);
    sName = QString(readString(&file, namelength).c_str());


    fVel = readFloat(&file);
    fHLength = readFloat(&file);
    rollFunc->loadFunction(file);
}

void secstraight::legacyLoadSection(std::fstream& file)
{
    bSpeed = readBool(&file);

    int namelength = readInt(&file);
    sName = QString(readString(&file, namelength).c_str());


    fVel = readFloat(&file);
    fHLength = readFloat(&file);
    rollFunc->legacyLoadFunction(file);
}

void secstraight::saveSection(std::stringstream& file)
{
    file << (isSpeedSection() ? "LNC" : "STR");   // LNC = launch / brake (LiquidFVD)
    writeBytes(&file, (const char*)&bSpeed, sizeof(bool));

    int namelength = sName.length();
    std::string name = sName.toStdString();

    writeBytes(&file, (const char*)&namelength, sizeof(int));
    file << name;

    writeBytes(&file, (const char*)&fVel, sizeof(float));
    writeBytes(&file, (const char*)&fHLength, sizeof(float));
    rollFunc->saveFunction(file);
    if(isSpeedSection()) saveLaunch(file);
}

void secstraight::loadSection(std::stringstream& file)
{
    bSpeed = readBool(&file);

    int namelength = readInt(&file);
    sName = QString(readString(&file, namelength).c_str());


    fVel = readFloat(&file);
    fHLength = readFloat(&file);
    rollFunc->loadFunction(file);
}

bool secstraight::isInFunction(int index, subfunc* func)
{
    if(func == NULL) return false;
    if(index >= lNodes.size()) return false;
	float dist = lNodes[index].fTotalHeartLength - lNodes[0].fTotalHeartLength;
    if(dist >= func->minArgument && dist <= func->maxArgument) {
        return true;
    }
    return false;
}

bool secstraight::isLockable(func* _func)
{
    Q_UNUSED(_func)
    return false;
}

// LiquidFVD: a fixed speed section in drive mode is built exactly like FVD++ at its set speed
// (shape and roll do not depend on how fast the train really is), then the train's real speed is
// run over that shape (section::finishDrive).
int secstraight::updateSection(int node)
{
    if(driveResample()) {
        updateSectionInner(0);
        finishDrive();
        return 0;
    }
    return updateSectionInner(node);
}
