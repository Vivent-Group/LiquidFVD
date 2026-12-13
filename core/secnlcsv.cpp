#include "secnlcsv.h"
#include "exportfuncs.h"
#include <fstream>
#include <QFile>
#include <QDebug>
#include <cmath>
#include <limits>

using namespace std;

secnlcsv::secnlcsv(track* getParent, mnode* first) : section(getParent, nolimitscsv, first) {}

// The imported geometry is ridden with the same physics as every other section: 1 ms steps,
// energy minus friction and air resistance, so speed, g forces and the POV ride are real.
int secnlcsv::updateSection(int node)
{
    Q_UNUSED(node);

    while(lNodes.size() > 1) {
        lNodes.removeLast();
    }
    lNodes[0].updateNorm();
    length = 0.0f;
    if(csvNodes.size() < 2)
        return 0;
    initDistances();

    float trackLength = csvNodes.last().fTotalLength;
    float energy = lNodes[0].fEnergy;
    float v = lNodes[0].fVel;
    const float vMin = qMax(0.5f, parent->anchorNode->fVel);
    float s = 0.f;
    int numNode = 0;
    const int maxNodes = 3600*(int)F_HZ;

    lifted.clear();
    while(numNode < maxNodes) {
        mnode geo = getNodeAtDistance(s);
        if(numNode) {
            lNodes.append(lNodes.back());
        }
        mnode *currentNode = &lNodes[numNode];
        currentNode->vPos = geo.vPos;
        currentNode->vDir = glm::normalize(geo.vDir);
        currentNode->vLat = glm::normalize(geo.vLat - glm::dot(geo.vLat, currentNode->vDir)*currentNode->vDir);
        currentNode->updateNorm();
        currentNode->fRoll = glm::degrees(atan2(currentNode->vLat.y, -currentNode->vNorm.y));
        currentNode->fRollSpeed = 0.0f;
        bool isLifted = false;
        currentNode->fDistFromLast = 0.0f;
        currentNode->fHeartDistFromLast = 0.0f;
        if(numNode) {
            mnode *lastNode = &lNodes[numNode - 1];
            float dRoll = currentNode->fRoll - lastNode->fRoll;
            while(dRoll > 180.f) dRoll -= 360.f;           // no spikes where the roll angle wraps
            while(dRoll < -180.f) dRoll += 360.f;
            currentNode->fRollSpeed = dRoll * F_HZ;
            currentNode->fHeartDistFromLast = glm::distance(currentNode->vPos, lastNode->vPos);
            currentNode->fTotalHeartLength += currentNode->fHeartDistFromLast;
            currentNode->fDistFromLast = glm::distance(currentNode->vPosHeart(parent->fHeart), lastNode->vPosHeart(parent->fHeart));
            currentNode->fTotalLength += currentNode->fDistFromLast;
            calcDirFromLast(numNode);

            energy -= v*v*v/F_HZ * parent->fResistance;
            float pot = F_G*(currentNode->vPosHeart(parent->fHeart*0.9f).y + currentNode->fTotalLength*parent->fFriction);
            float e = energy - pot;
            v = e > 0.f ? std::sqrt(2.f*e) : 0.f;
            // the element carries no lifts or launches: the anchor speed works as the minimum
            // speed (like a chain lift), so the train never stalls on the imported track
            if(v < vMin) {
                v = vMin;
                energy = 0.5f*v*v + pot;
                isLifted = true;
            }
        }
        currentNode->fVel = v;
        currentNode->fEnergy = energy;
        lifted.append(isLifted ? 1 : 0);
        length += currentNode->fDistFromLast;
        ++numNode;

        if(s >= trackLength - 1e-4f) break;
        if(v < 0.1f) {
            qWarning("imported track: the train stops after %.1f m", s);
            break;
        }
        // like every section: the train speed belongs to the rail line (heart offset), the nodes
        // lie on the heart line - so step along the heart line by v/F_HZ measured on the rails
        float ds = v/F_HZ;
        if(std::fabs(parent->fHeart) > 1e-4f && s + ds < trackLength) {
            mnode cand = getNodeAtDistance(s + ds);
            glm::vec3 cDir = glm::normalize(cand.vDir);
            glm::vec3 cLat = glm::normalize(cand.vLat - glm::dot(cand.vLat, cDir)*cDir);
            glm::vec3 cNorm = glm::cross(cDir, cLat);
            float rail = glm::distance(cand.vPos + parent->fHeart*cNorm, currentNode->vPos + parent->fHeart*currentNode->vNorm);
            if(rail > 1e-6f) ds *= qBound(0.5f, ds/rail, 2.f);
        }
        s = qMin(trackLength, s + ds);
    }

    // g forces from the curvature of the heart line (+ gravity), over +-0.5 m to stay smooth
    const float h = 1.0f;
    for(int i = 0; i < lNodes.size(); ++i) {
        mnode* n = &lNodes[i];
        float d = n->fTotalHeartLength - lNodes[0].fTotalHeartLength;
        glm::vec3 pm = getNodeAtDistance(qMax(0.f, d - h)).vPos;
        glm::vec3 p0 = getNodeAtDistance(d).vPos;
        glm::vec3 pp = getNodeAtDistance(qMin(trackLength, d + h)).vPos;
        float hm = d - qMax(0.f, d - h), hp = qMin(trackLength, d + h) - d;
        glm::vec3 curv(0.f);
        if(hm > 1e-3f && hp > 1e-3f) {
            curv = 2.f*((pp - p0)/hp - (p0 - pm)/hm)/(hm + hp);
        }
        // same convention as the force sections: normal = heart-line speed squared x curvature,
        // lateral = heart-line speed x train speed x curvature
        float vh = (i ? n->fHeartDistFromLast : (lNodes.size() > 1 ? lNodes[1].fHeartDistFromLast : 0.f))*F_HZ;
        n->forceNormal = -(n->vNorm.y + glm::dot(curv, n->vNorm)*vh*vh/F_G);
        n->forceLateral = -(n->vLat.y + glm::dot(curv, n->vLat)*vh*n->fVel/F_G);
    }
    return 0;
}

void secnlcsv::setNodes(const QList<mnode>& nodes)
{
    csvNodes = nodes;
    parent->updateTrack(0, 0);
}

void secnlcsv::initDistances() {
    float len = 0.0f;

    glm::vec3 lastPos = csvNodes.first().vPos;

    for(int i=0; i < csvNodes.size(); i++) {
        glm::vec3 pos = csvNodes[i].vPos;

        len += glm::distance(lastPos, pos);
        csvNodes[i].fTotalLength = len;

        lastPos = pos;
    }
}

mnode secnlcsv::getNodeAtDistance(float distance) {
    // binary search for the node pair around `distance` (always defined, also outside the range)
    if(!csvNodes.size()) return mnode();
    if(distance <= csvNodes.first().fTotalLength) return csvNodes.first();
    if(distance >= csvNodes.last().fTotalLength) return csvNodes.last();
    int lo = 0, hi = csvNodes.size() - 1;
    while(hi - lo > 1) {
        int mid = (lo + hi)/2;
        if(csvNodes.at(mid).fTotalLength <= distance) lo = mid; else hi = mid;
    }
    const mnode& currentNode = csvNodes.at(lo);
    const mnode& nextNode = csvNodes.at(hi);
    float span = nextNode.fTotalLength - currentNode.fTotalLength;
    float t = span > std::numeric_limits<float>::epsilon() ? (distance - currentNode.fTotalLength)/span : 0.5f;
    t = fmax(fmin(t, 1.0f), 0.0f);
    mnode resultNode;
    resultNode.vPos = currentNode.vPos + ((nextNode.vPos - currentNode.vPos) * t);
    resultNode.vDir = currentNode.vDir + ((nextNode.vDir - currentNode.vDir) * t);
    resultNode.vLat = currentNode.vLat + ((nextNode.vLat - currentNode.vLat) * t);
    return resultNode;
}

void secnlcsv::saveSection(fstream &file)
{
    int size = csvNodes.size();

    file << "CSV";

    writeBytes(&file, (const char*)&size, sizeof(int));

    for(int i=0; i < csvNodes.size(); i++) {
        writeBytes(&file, (const char*)&csvNodes[i].vPos.x, sizeof(float));
        writeBytes(&file, (const char*)&csvNodes[i].vPos.y, sizeof(float));
        writeBytes(&file, (const char*)&csvNodes[i].vPos.z, sizeof(float));

        writeBytes(&file, (const char*)&csvNodes[i].vDir.x, sizeof(float));
        writeBytes(&file, (const char*)&csvNodes[i].vDir.y, sizeof(float));
        writeBytes(&file, (const char*)&csvNodes[i].vDir.z, sizeof(float));

        writeBytes(&file, (const char*)&csvNodes[i].vLat.x, sizeof(float));
        writeBytes(&file, (const char*)&csvNodes[i].vLat.y, sizeof(float));
        writeBytes(&file, (const char*)&csvNodes[i].vLat.z, sizeof(float));
    }
}

void secnlcsv::loadSection(fstream &file)
{
    csvNodes.clear();

    int size = readInt(&file);

    for(int i=0; i < size; i++) {
        mnode node;
        node.vPos = readVec3(&file);
        node.vDir = readVec3(&file);
        node.vLat = readVec3(&file);

        csvNodes.append(node);
    }
}

void secnlcsv::legacyLoadSection(fstream &file)
{
    csvNodes.clear();

    int size = readInt(&file);

    for(int i=0; i < size; i++) {
        mnode node;
        node.vPos = readVec3(&file);
        node.vDir = readVec3(&file);
        node.vLat = readVec3(&file);

        csvNodes.append(node);
    }
}

void secnlcsv::saveSection(stringstream &file)
{
    int size = csvNodes.size();

    file << "CSV";

    writeBytes(&file, (const char*)&size, sizeof(int));

    for(int i=0; i < csvNodes.size(); i++) {
        writeBytes(&file, (const char*)&csvNodes[i].vPos.x, sizeof(float));
        writeBytes(&file, (const char*)&csvNodes[i].vPos.y, sizeof(float));
        writeBytes(&file, (const char*)&csvNodes[i].vPos.z, sizeof(float));

        writeBytes(&file, (const char*)&csvNodes[i].vDir.x, sizeof(float));
        writeBytes(&file, (const char*)&csvNodes[i].vDir.y, sizeof(float));
        writeBytes(&file, (const char*)&csvNodes[i].vDir.z, sizeof(float));

        writeBytes(&file, (const char*)&csvNodes[i].vLat.x, sizeof(float));
        writeBytes(&file, (const char*)&csvNodes[i].vLat.y, sizeof(float));
        writeBytes(&file, (const char*)&csvNodes[i].vLat.z, sizeof(float));
    }
}

void secnlcsv::loadSection(stringstream &file)
{
    csvNodes.clear();

    int size = readInt(&file);

    for(int i=0; i < size; i++) {
        mnode node;
        node.vPos = readVec3(&file);
        node.vDir = readVec3(&file);
        node.vLat = readVec3(&file);

        csvNodes.append(node);
    }
}

float secnlcsv::getMaxArgument()
{
    return 0.f;
}

bool secnlcsv::isLockable(func* _func)
{
    Q_UNUSED(_func);
    return false;
}

bool secnlcsv::isInFunction(int index, subfunc* func)
{
    Q_UNUSED(index);
    Q_UNUSED(func);
    return false;
}

void secnlcsv::loadTrack(QString filename)
{
    QFile file(filename);

    csvNodes.clear();

    if (!file.open(QIODevice::ReadOnly)) {
        return ;
    }

    int lineCount=0;

    while (!file.atEnd()) {
        QByteArray line = file.readLine();

        if(lineCount) {
            QList<QByteArray> lineSplitted = line.split('\t');

            glm::vec3 pos = glm::vec3(lineSplitted[1].toFloat(), lineSplitted[2].toFloat(), lineSplitted[3].toFloat());
            glm::vec3 front = glm::vec3(lineSplitted[4].toFloat(), lineSplitted[5].toFloat(), lineSplitted[6].toFloat());
            glm::vec3 left = -glm::vec3(lineSplitted[7].toFloat(), lineSplitted[8].toFloat(), lineSplitted[9].toFloat());

            mnode node;
            node.vPos = pos;
            node.vDir = front;
            node.vLat = left;
            csvNodes.append(node);
        }

        lineCount++;
    }

    parent->updateTrack(0, 0);
}
