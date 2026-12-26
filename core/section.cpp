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

#include "section.h"
#include <QVector>
#include "exportfuncs.h"
#include <cmath>

#include <QDebug>
#include "track.h"


#define RELTHRESH 1.0f

using namespace std;

section::section(track* getParent, enum secType _type, mnode* first)
{
	lNodes.reserve(180000);
	lNodes.append(*first);
    parent = getParent;
    normForce = NULL;
    latForce = NULL;
    if(_type != bezier) {
        rollFunc = new func(0, 10, 0, 0, this, funcRoll);
    } else {
        rollFunc = NULL;
    }
    type = _type;
    iLaunch = 0;
    fAccel = 1.2f*F_G;
    bFromZero = false;
    fHoldTime = 0.f;
    fTiltAngle = 90.f;
    fTiltTime = 3.f;
    iReleaseNode = 0;
    fWaitTime = 0.f;
    fLegacySequence = 0.f;
    iMiddleNode = 0;
    iTipStart = 0;
    iDriveMode = 0;
    fDriveAccel = 2.f*F_G;
    fDriveBrake = 0.f;
}

section::~section()
{
    if(lNodes.size() > 2) lNodes.erase(lNodes.begin()+1, lNodes.end()-1);   // one step, not O(n^2)
    if(rollFunc) {
        delete rollFunc;
    }
}

int section::exportSection(fstream *file, mnode* anchor, float mPerNode, float fHeart, glm::vec3& vHeartLat, glm::vec3& Norm, float fRollThresh)
{
    Q_UNUSED(vHeartLat);
    Q_UNUSED(Norm);

    int count = 1;
    int lasti = 0;

	lNodes[0].updateNorm();

    float fThreshold = 0.0;

    int numNodes = (int)(this->length / mPerNode);

    for(int i = 1; i < lNodes.size(); i++)
    {
		lNodes[i].updateNorm();
		fThreshold += glm::distance(lNodes[i].vPosHeart(fHeart), lNodes[i-1].vPosHeart(fHeart));
        //qDebug("Node %d processed: Threshold is now %f", i, fThreshold);

        if(i == this->lNodes.size()-1 || fThreshold > this->length/numNodes)
        {
            //qDebug("Exporting Node %d", i);

            #define SCALING 3.f

            glm::vec3 V(anchor->vDir.x, 0, anchor->vDir.z);
            glm::vec4 KP1, P1, KP2;
            float temp = glm::length(V);
            glm::mat4 anchorBase;
            if(anchor->vDir.z != 0 || anchor->vDir.x != 0) {
                anchorBase = glm::mat4(glm::transpose(glm::mat4(-anchor->vDir.z/temp, 0.f, anchor->vDir.x/temp, 0.f,
                                 0.f, 1.f, 0.f, 0.f,
                                 -anchor->vDir.x/temp, 0.f, -anchor->vDir.z/temp, 0.f,
                                 0.f, 0.f, 0.f, 1.f))
                                 * glm::mat4(1.f, 0.f, 0.f, 0.f,
                                 0.f, 1.f, 0.f, 0.f,
                                 0.f, 0.f, 1.f, 0.f,
                                 -anchor->fPosHeartx(fHeart), -anchor->fPosHearty(fHeart), -anchor->fPosHeartz(fHeart), 1.f));
            } else {
                anchorBase = glm::mat4(glm::transpose(glm::mat4(-anchor->vNorm.z/temp, 0.f, anchor->vNorm.x/temp, 0.f,
                                 0.f, 1.f, 0.f, 0.f,
                                 -anchor->vNorm.x/temp, 0.f, -anchor->vNorm.z/temp, 0.f,
                                 0.f, 0.f, 0.f, 1.f))
                                 * glm::mat4(1.f, 0.f, 0.f, 0.f,
                                 0.f, 1.f, 0.f, 0.f,
                                 0.f, 0.f, 1.f, 0.f,
                                 -anchor->fPosHeartx(fHeart), -anchor->fPosHearty(fHeart), -anchor->fPosHeartz(fHeart), 1.f));
            }

			//float fRollSpeedPerMeter = lNodes[(lasti)->fDistFromLast > 0.f ? lNodes[(lasti)].fRollSpeed/F_HZ/lNodes.at(lasti)]-fDistFromLast : 0.f;

			KP1 = anchorBase*(glm::vec4(glm::vec3(lNodes[lasti].vPosHeart(fHeart) + fThreshold/SCALING * lNodes[lasti].vDirHeart(fHeart)), 1.f));

            writeBytes(file, (const char*)&KP1.x, 4);
            writeBytes(file, (const char*)&KP1.y, 4);
            writeBytes(file, (const char*)&KP1.z, 4);


			//fRollSpeedPerMeter = lNodes[(i)->fDistFromLast > 0.f ? lNodes[(i)].fRollSpeed/F_HZ/lNodes.at(i)]-fDistFromLast : 0.f;
			KP2 = anchorBase*(glm::vec4(glm::vec3(lNodes[i].vPosHeart(fHeart) - fThreshold/SCALING * lNodes[i].vDirHeart(fHeart)), 1.f));


            writeBytes(file, (const char*)&KP2.x, 4);
            writeBytes(file, (const char*)&KP2.y, 4);
            writeBytes(file, (const char*)&KP2.z, 4);


			P1 = anchorBase*(glm::vec4(glm::vec3(lNodes[i].vPosHeart(fHeart)), 1.f));

            writeBytes(file, (const char*)&P1.x, 4);
            writeBytes(file, (const char*)&P1.y, 4);
            writeBytes(file, (const char*)&P1.z, 4);

            if(fabs(V.y) < fRollThresh) {
				temp = glm::atan(lNodes[i].vLatHeart(fHeart).y, -lNodes[i].vNorm.y);
			} else {
				glm::vec3 rotateAxis = glm::cross(lNodes[lasti].vDirHeart(fHeart), lNodes[i].vDirHeart(fHeart));
				glm::vec3 rotated = glm::vec3(glm::rotate(glm::angle(lNodes[lasti].vDirHeart(fHeart), lNodes[i].vDirHeart(fHeart)), rotateAxis)*glm::vec4(lNodes[lasti].vLatHeart(fHeart), 0.f));
				temp = glm::angle(rotated, lNodes[i].vLatHeart(fHeart))*F_PI/180.f;
				if(temp!=temp) {
                    temp = 0.f;
                }
            }

            writeBytes(file, (const char*)&temp, 4);

            char cTemp;

            cTemp = 0xFF;
            writeBytes(file, &cTemp, 1); // CONT ROLL
            cTemp = fabs(V.y) < fRollThresh ? 0x00 : 0xff;
            writeBytes(file, &cTemp, 1); // REL ROLL
            cTemp = 0x00;
            writeBytes(file, &cTemp, 1); // equalDistanceCP
            writeNulls(file, 7);

            count++;
            fThreshold -= this->length/numNodes;
            lasti = i;
        }
    }
    return count-1;
}

void section::fillPointList(QList<glm::vec4> &List, QList<glm::vec3> &Normals, mnode* anchor, float mPerNode, float fHeart)
{
	lNodes[0].updateNorm();

    float fThreshold = 0.0;

    int numNodes = (int)(this->length / mPerNode);

    for(int i = 1; i < lNodes.size(); i++) {
		lNodes[i].updateNorm();
		fThreshold += glm::distance(lNodes[i].vPosHeart(fHeart), lNodes[i-1].vPosHeart(fHeart));
		//qDebug("Node %d processed: Threshold is now %f", i, fThreshold);
        glm::vec3 V(anchor->vDir.x, 0, anchor->vDir.z), Norm;
        glm::vec4 P1;
        float temp = glm::length(V);
        glm::mat4 anchorBase;
        if(anchor->vDir.z != 0 || anchor->vDir.x != 0) {
            anchorBase = glm::mat4(glm::transpose(glm::mat4(-anchor->vDir.z/temp, 0.f, anchor->vDir.x/temp, 0.f,
                             0.f, 1.f, 0.f, 0.f,
                             -anchor->vDir.x/temp, 0.f, -anchor->vDir.z/temp, 0.f,
                             0.f, 0.f, 0.f, 1.f))
                             * glm::mat4(1.f, 0.f, 0.f, 0.f,
                             0.f, 1.f, 0.f, 0.f,
                             0.f, 0.f, 1.f, 0.f,
                             -anchor->fPosHeartx(fHeart), -anchor->fPosHearty(fHeart), -anchor->fPosHeartz(fHeart), 1.f));
        } else {
            anchorBase = glm::mat4(glm::transpose(glm::mat4(-anchor->vNorm.z/temp, 0.f, anchor->vNorm.x/temp, 0.f,
                             0.f, 1.f, 0.f, 0.f,
                             -anchor->vNorm.x/temp, 0.f, -anchor->vNorm.z/temp, 0.f,
                             0.f, 0.f, 0.f, 1.f))
                             * glm::mat4(1.f, 0.f, 0.f, 0.f,
                             0.f, 1.f, 0.f, 0.f,
                             0.f, 0.f, 1.f, 0.f,
                             -anchor->fPosHeartx(fHeart), -anchor->fPosHearty(fHeart), -anchor->fPosHeartz(fHeart), 1.f));
        }

        if(i == this->lNodes.size()-1 || fThreshold > this->length/numNodes) {
			P1 = anchorBase*(glm::vec4(glm::vec3(lNodes[i].vPosHeart(fHeart)), 1.f));
			Norm = glm::vec3(anchorBase*(glm::vec4(lNodes[i].vNorm, 0.f)));
			List.append(glm::vec4(glm::vec3(P1), lNodes[i].fRoll*F_PI/180));
			Normals.append(Norm);
            fThreshold -= this->length/numNodes;
        }
    }
}

void section::iFillPointList(QList<int> &List, float mPerNode)
{
	lNodes[0].updateNorm();

    float fThreshold = 0.0;

    int numNodes = (int)(this->length / mPerNode);
    int nodeCount = 0;
    if(this->type == straight) {
        List.append(parent->getNumPoints(this)+lNodes.size()-2);
        return;
    }

    for(int i = 1; i < lNodes.size(); i++) {
		lNodes[i].updateNorm();
		fThreshold += lNodes[i].fDistFromLast; //glm::distance(lNodes[(i)->fPosHeart(fHeart), lNodes.at(i-1)]-fPosHeart(fHeart));
        //qDebug("Node %d processed: Threshold is now %f", i, fThreshold);
        if(i == this->lNodes.size()-1 || fThreshold > this->length/numNodes) {
            List.append(parent->getNumPoints(this)+i-1);
            fThreshold -= this->length/numNodes;
            ++nodeCount;
        }
    }
	if(List.size() > 1 && (lNodes[List.last()-parent->getNumPoints(this)+1].fTotalLength - lNodes[List[List.size()-2]-parent->getNumPoints(this)+1].fTotalLength < mPerNode/2.f)) {
        List.removeAt(List.size()-2);
    }
}

void section::fFillPointList(QList<int> &List, float mPerNode)
{
	lNodes[0].updateNorm();

    float fThreshold = 0.0;

    int numNodes = (int)(this->length / mPerNode);
    if(numNodes < 2) {
        numNodes = 2;
    }
    int nodeCount = 0;
	if(this->type == straight && this->rollFunc->funcList.size() == 1 && this->rollFunc->funcList[0]->symArg == 0.f) {
        if(List.size()) {
            List.last() *= -1;
        }
        List.append((parent->getNumPoints(this)+lNodes.size()-2)*-1);
        return;
    }

    for(int i = 1; i < lNodes.size(); i++) {
		lNodes[i].updateNorm();
		fThreshold += lNodes[i].fDistFromLast;
        if(i == this->lNodes.size()-1 || fThreshold > this->length/numNodes) {
            List.append(parent->getNumPoints(this)+i-1);
            fThreshold -= this->length/numNodes;
            ++nodeCount;
        }
    }
	if(List.size() > 1 && (lNodes[List.last()-parent->getNumPoints(this)+1].fTotalLength - lNodes[List[List.size()-2]-parent->getNumPoints(this)+1].fTotalLength < mPerNode/2.f)) {
        List.removeAt(List.size()-2);
    }
}

void section::calcDirFromLast(int i)
{
    lenAssert(i>=0 || i < lNodes.size());
    if(i == 0 || i >= lNodes.size()) {
        return;
    }
	glm::vec3 diff = lNodes[i].vDir -lNodes[i-1].vDir;
    if(diff.length() <= std::numeric_limits<float>::epsilon()) {
		lNodes[i].fDirFromLast = 0.f;
		lNodes[i].fPitchFromLast = 0.f;
		lNodes[i].fYawFromLast = 0.f;
    } else {
		float y = -glm::dot(diff, lNodes[i-1].vNorm);
		float x = -glm::dot(diff, lNodes[i-1].vLat);
        float angle = glm::atan(x, y)*180.f/F_PI;
		lNodes[i].fDirFromLast = angle;
		lNodes[i].fPitchFromLast = lNodes[i].getPitch()-lNodes[i-1].getPitch();
		lNodes[i].fYawFromLast = lNodes[i].getDirection()-lNodes[i-1].getDirection();
		lNodes[i].fDirFromLast = glm::atan(lNodes[i].fYawFromLast, lNodes[i].fPitchFromLast)*180.f/F_PI - lNodes[i].fRoll;
    }

	glm::vec3 curDirHeart = lNodes[i].vDirHeart(parent->fHeart);
	glm::vec3 prevDirHeart = lNodes[i-1].vDirHeart(parent->fHeart);
    float fTrackPitchFromLast = 180.f/F_PI*(asin(curDirHeart.y) - asin(prevDirHeart.y));
    float fTrackYawFromLast = 180.f/F_PI*(glm::atan(-curDirHeart.x, -curDirHeart.z) - glm::atan(-prevDirHeart.x, -prevDirHeart.z));
    float temp = cos(fabs(asin(curDirHeart.y)));
	lNodes[i].fTrackAngleFromLast = sqrt(temp*temp*fTrackYawFromLast*fTrackYawFromLast + fTrackPitchFromLast * fTrackPitchFromLast);
	if(lNodes[i].fYawFromLast > 270.f) {
		lNodes[i].fYawFromLast -= 360.f;
	} else if(lNodes[i].fYawFromLast < -270.f) {
		lNodes[i].fYawFromLast += 360.f;
    }
    return;
}

bool section::setLocked(eFunctype func, int _id, bool _locked)
{
    switch(func) {
    case funcRoll:
        if(!_locked) {
            return rollFunc->unlock(_id);
        } else if(normForce == NULL && latForce == NULL) {
            return false;
        } else if(normForce->lockedFunc() > -1 && latForce->lockedFunc() > -1) {
            return false;
        } else {
            return rollFunc->lock(_id);
        }
        break;
    case funcNormal:
        if(!_locked) {
            return normForce->unlock(_id);
        } else if(rollFunc->lockedFunc() > -1 && latForce->lockedFunc() > -1) {
            return false;
        } else {
            return normForce->lock(_id);
        }
        break;
    case funcLateral:
        if(!_locked) {
            return latForce->unlock(_id);
        } else if(rollFunc->lockedFunc() > -1 && normForce->lockedFunc() > -1) {
            return false;
        } else {
            return latForce->lock(_id);
        }
        break;
    case funcPitch:
        if(!_locked) {
            return normForce->unlock(_id);
        } else if(rollFunc->lockedFunc() > -1 && latForce->lockedFunc() > -1) {
            return false;
        } else {
            return normForce->lock(_id);
        }
        break;
    case funcYaw:
        if(!_locked) {
            return latForce->unlock(_id);
        } else if(rollFunc->lockedFunc() > -1 && normForce->lockedFunc() > -1) {
            return false;
        } else {
            return latForce->lock(_id);
        }
        break;
    default:
        lenAssert(0 && "setActive()");
        break;
    }
    return false;
}

void section::applyDrive(mnode* curNode)
{
    // curNode still carries the previous node's speed and energy
    float pot = F_G*(parent->potHeight(curNode) + curNode->fTotalLength*parent->fFriction);
    if(iDriveMode == 1 || driveResample()) {      // the shape is always built at the set speed
        curNode->fVel = fVel;
        curNode->fEnergy = 0.5f*fVel*fVel + pot;
        return;
    }
    float vPrev = curNode->fVel;
    float energy = curNode->fEnergy - vPrev*vPrev*vPrev/F_HZ*parent->fResistance;
    float e = energy - pot;
    float v = e > 0.f ? std::sqrt(2.f*e) : 0.f;          // rolling freely
    const float dt = 1.f/F_HZ;
    if(v < fVel) {
        v = qMin(fVel, v + fDriveAccel*dt);              // the drive pushes up to its speed
    } else if(v > fVel && fDriveBrake > 0.f) {
        v = qMax(fVel, v - fDriveBrake*dt);              // faster: braked by the drive (0 = runs free)
    }
    curNode->fVel = v;
    curNode->fEnergy = 0.5f*v*v + pot;
}

bool section::driveIsDefault() const
{
    return iDriveMode == 0 && std::fabs(fDriveAccel - 2.f*F_G) < 1e-4f && fDriveBrake == 0.f;
}

template<class S> static void saveDriveT(section* s, S* file)
{
    if(s->driveIsDefault()) return;              // default drive: no record, files stay FVD++ compatible
    *file << "DRV";
    int version = 1;
    writeBytes(file, (const char*)&version, sizeof(int));
    writeBytes(file, (const char*)&s->iDriveMode, sizeof(int));
    writeBytes(file, (const char*)&s->fDriveAccel, sizeof(float));
    writeBytes(file, (const char*)&s->fDriveBrake, sizeof(float));
}

template<class S> static void loadDriveT(section* s, S* file)
{
    int version = readInt(file);
    Q_UNUSED(version)
    s->iDriveMode = readInt(file);
    s->fDriveAccel = readFloat(file);
    s->fDriveBrake = readFloat(file);
    if(s->iDriveMode < 0 || s->iDriveMode > 1) s->iDriveMode = 0;
}

void section::saveDrive(std::fstream& file)      { saveDriveT(this, &file); }
void section::saveDrive(std::stringstream& file) { saveDriveT(this, &file); }
void section::loadDrive(std::fstream& file)      { loadDriveT(this, &file); }
void section::loadDrive(std::stringstream& file) { loadDriveT(this, &file); }

float section::getSpeed()
{
    if(bSpeed) {
		return lNodes.last().fVel;
    } else {
        return fVel;
    }
}

// ---------------------------------------------------------------------------------------------
// LiquidFVD: tilt track as a rigid piece. iMiddleNode: the train stands with its middle at the
// middle of the level track; the tipping starts at iTipStart (same schedule as updateTilt).
float section::tiltAngleAt(int k) const
{
    if(!isTilt() || std::fabs(fTiltAngle) < 1e-3f) return 0.f;
    int tip = (int)(fTiltTime*F_HZ + 0.5f);
    if(tip < 1) tip = 1;
    if(k <= iTipStart) return 0.f;
    if(k >= iTipStart + tip) return fTiltAngle;
    float u = (float)(k - iTipStart)/tip;
    return fTiltAngle*(0.5f - 0.5f*std::cos(u*F_PI));
}

glm::mat4 section::tiltMatrix(float angleDeg) const
{
    if(!tiltReady() || std::fabs(angleDeg) < 1e-4f) return glm::mat4(1.f);
    const mnode& m = lNodes[iMiddleNode];
    glm::vec3 p = m.vPos;
    glm::vec3 a = glm::normalize(glm::cross(m.vDir, m.vNorm));   // turns vDir towards vNorm (nose down)
    float t = angleDeg*F_PI/180.f, c = std::cos(t), s = std::sin(t);
    glm::mat3 K(0.f, a.z, -a.y,  -a.z, 0.f, a.x,  a.y, -a.x, 0.f);   // column-major cross matrix
    glm::mat3 R = glm::mat3(1.f) + s*K + (1.f - c)*(K*K);
    glm::mat4 M(R);
    M[3] = glm::vec4(p - R*p, 1.f);
    return M;
}

// ---------------------------------------------------------------------------------------------
// LiquidFVD drive: lNodes hold the shape built at the set speed (FVD++ fixed speed). Run the real
// train over it: the drive pushes up to the set speed, gravity / friction / air act as usual.
// Shape and roll per metre stay exactly as designed; speed, timing and forces become real.
void section::finishDrive()
{
    mDriveMap.clear();
    if(lNodes.size() < 2) { mDriveMap.append(0.f); return; }
    const auto shape = lNodes;
    const int n = shape.size();
    QVector<float> h(n);
    for(int k = 0; k < n; ++k) h[k] = shape[k].fTotalHeartLength - shape[0].fTotalHeartLength;
    const float H = h[n-1];

    lNodes.erase(lNodes.begin()+1, lNodes.end());
    mDriveMap.append(0.f);
    const float dt = 1.f/F_HZ;
    float pos = 0.f;
    int k = 0;
    const int guard = 3600*(int)F_HZ;
    while(lNodes.size() < guard) {
        mnode prev = lNodes.last();
        float vPrev = prev.fVel;
        if(vPrev < 0.05f) { qWarning("drive: the train stalls"); break; }
        float target = pos + vPrev*dt;
        bool last = target >= H - 1e-6f;
        if(last) target = H;
        while(k < n-2 && h[k+1] <= target) ++k;
        float span = h[k+1] - h[k];
        float t = span > 1e-9f ? qBound(0.f, (target - h[k])/span, 1.f) : 1.f;
        const mnode& a = shape[k];
        const mnode& b = shape[k+1];
        mnode cur = last ? shape[n-1] : a;
        if(!last) {
            cur.vPos = a.vPos*(1.f-t) + b.vPos*t;
            cur.vDir = glm::normalize(a.vDir*(1.f-t) + b.vDir*t);
            cur.vLat = glm::normalize(a.vLat*(1.f-t) + b.vLat*t);
            cur.updateNorm();
            cur.fRoll = a.fRoll*(1.f-t) + b.fRoll*t;
            cur.forceNormal = a.forceNormal*(1.f-t) + b.forceNormal*t;
            cur.forceLateral = a.forceLateral*(1.f-t) + b.forceLateral*t;
            cur.fRollSpeed = a.fRollSpeed*(1.f-t) + b.fRollSpeed*t;
        }
        float vDesign = (last ? shape[n-1].fVel : (a.fVel*(1.f-t) + b.fVel*t));
        if(vDesign < 0.01f) vDesign = 0.01f;

        cur.fDistFromLast = glm::distance(cur.vPosHeart(parent->fHeart), prev.vPosHeart(parent->fHeart));
        cur.fTotalLength = prev.fTotalLength + cur.fDistFromLast;
        cur.fHeartDistFromLast = glm::distance(cur.vPos, prev.vPos);
        cur.fTotalHeartLength = prev.fTotalHeartLength + cur.fHeartDistFromLast;

        // the real speed
        float pot = F_G*(parent->potHeight(&cur) + cur.fTotalLength*parent->fFriction);
        float energy = prev.fEnergy - vPrev*vPrev*vPrev/F_HZ*parent->fResistance;
        float e = energy - pot;
        float v = e > 0.f ? std::sqrt(2.f*e) : 0.f;
        if(v < fVel) v = qMin(fVel, v + fDriveAccel*dt);
        else if(v > fVel && fDriveBrake > 0.f) v = qMax(fVel, v - fDriveBrake*dt);
        cur.fVel = v;
        cur.fEnergy = 0.5f*v*v + pot;

        // forces and rates at the real speed: the curvature part scales with v^2, the per-node
        // changes with the step length, the roll rate with v (roll per metre stays as designed)
        float r = v/vDesign;
        float gN = -cur.vNorm.y, gL = -cur.vLat.y;
        cur.forceNormal = gN + r*r*(cur.forceNormal - gN);
        cur.forceLateral = gL + r*r*(cur.forceLateral - gL);
        cur.fRollSpeed *= r;
        float stepRatio = (cur.fHeartDistFromLast > 0.f && (a.fHeartDistFromLast > 0.f))
                ? cur.fHeartDistFromLast/a.fHeartDistFromLast : r;
        cur.fAngleFromLast = a.fAngleFromLast*stepRatio;
        cur.fTrackAngleFromLast = a.fTrackAngleFromLast*stepRatio;
        cur.fDirFromLast = a.fDirFromLast*stepRatio;
        cur.fPitchFromLast = a.fPitchFromLast*stepRatio;
        cur.fYawFromLast = a.fYawFromLast*stepRatio;

        lNodes.append(cur);
        mDriveMap.append(last ? (float)(n-1) : k + t);
        pos = target;
        if(last) break;
    }
    if(lNodes.size()) length = lNodes.last().fTotalLength - lNodes.first().fTotalLength;
}
