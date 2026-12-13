#include "forcefit.h"
#include "track.h"
#include "section.h"
#include "secnlcsv.h"
#include "function.h"
#include "subfunction.h"
#include "trackhandler.h"
#include "trackwidget.h"
#include <cmath>
#include <vector>
#include <glm/gtc/quaternion.hpp>

namespace {

// roll speed (deg/s) the way force sections apply it: rotation of the lateral vector about the
// direction, after the direction change has been carried over (setRoll uses -angle)
std::vector<float> rollSpeeds(const QVector<mnode>& n)
{
    std::vector<float> r(n.size(), 0.f);
    for(int i = 1; i < n.size(); ++i) {
        glm::vec3 d0 = glm::normalize(n[i-1].vDir), d1 = glm::normalize(n[i].vDir);
        glm::vec3 lat = n[i-1].vLat;
        glm::vec3 axis = glm::cross(d0, d1);
        float s = glm::length(axis), c = glm::dot(d0, d1);
        if(s > 1e-9f) {
            float a = std::atan2(s, c);
            lat = glm::normalize(glm::angleAxis(a, axis/s)*lat);       // minimal rotation d0 -> d1
        }
        glm::vec3 l1 = glm::normalize(n[i].vLat);
        float ang = std::atan2(glm::dot(glm::cross(lat, l1), d1), glm::dot(lat, l1));
        r[i] = -ang*180.f/F_PI*F_HZ;
    }
    if(n.size() > 1) r[0] = r[1];
    // light smoothing (20 ms) against interpolation noise
    std::vector<float> o(r.size());
    const int w = 10;
    for(int i = 0; i < (int)r.size(); ++i) {
        double sum = 0; int cnt = 0;
        for(int k = i-w; k <= i+w; ++k) if(k >= 0 && k < (int)r.size()) { sum += r[k]; ++cnt; }
        o[i] = (float)(sum/cnt);
    }
    return o;
}

// Douglas-Peucker on (t, v): keeps the samples needed so that linear interpolation stays within tol
std::vector<int> simplify(const std::vector<float>& t, const std::vector<float>& v, float tol)
{
    int n = (int)t.size();
    std::vector<char> keep(n, 0);
    keep[0] = keep[n-1] = 1;
    std::vector<std::pair<int,int>> stack;
    stack.push_back(std::make_pair(0, n-1));
    while(!stack.empty()) {
        std::pair<int,int> seg = stack.back();
        stack.pop_back();
        int a = seg.first, b = seg.second;
        if(b - a < 2) continue;
        float worst = 0.f; int wi = -1;
        for(int i = a+1; i < b; ++i) {
            float f = (t[i] - t[a])/(t[b] - t[a]);
            float e = std::fabs(v[i] - (v[a] + f*(v[b] - v[a])));
            if(e > worst) { worst = e; wi = i; }
        }
        // never longer than 2 s per transition, so there is something to grab while editing
        if(worst > tol || t[b] - t[a] > 2.f) {
            if(wi < 0) wi = (a + b)/2;
            keep[wi] = 1;
            stack.push_back(std::make_pair(a, wi));
            stack.push_back(std::make_pair(wi, b));
        }
    }
    std::vector<int> idx;
    for(int i = 0; i < n; ++i) if(keep[i]) idx.push_back(i);
    return idx;
}

// replaces all transitions of f by linear ones through the kept samples
int fillFunction(func* f, const std::vector<float>& t, const std::vector<float>& v, float tol)
{
    std::vector<int> k = simplify(t, v, tol);
    while(f->funcList.size() > 1) {
        delete f->funcList.last();
        f->funcList.removeLast();
    }
    subfunc* first = f->funcList[0];
    first->changeDegree(linear);
    first->startValue = v[k[0]];
    first->update(0.f, t[k[1]], v[k[1]] - v[k[0]]);
    for(size_t j = 2; j < k.size(); ++j) {
        int last = f->funcList.size()-1;
        f->appendSubFunction(t[k[j]] - t[k[j-1]], last);
        subfunc* s = f->funcList[last+1];
        s->changeDegree(linear);
        s->update(t[k[j-1]], t[k[j]], v[k[j]] - v[k[j-1]]);
    }
    return (int)k.size() - 1;
}


// rotation (axis * angle, world space) that turns frame (d, l) into frame (D, L)
glm::vec3 frameError(const glm::vec3& d, const glm::vec3& l, const glm::vec3& D, const glm::vec3& L)
{
    glm::vec3 n = glm::cross(d, l), N = glm::cross(D, L);
    glm::mat3 S(d, l, n), R(D, L, N);
    glm::quat q = glm::quat_cast(R*glm::transpose(S));
    q = glm::normalize(q);
    if(q.w < 0.f) q = -q;
    float sw = std::sqrt(qMax(0.f, 1.f - q.w*q.w));
    float ang = 2.f*std::acos(qBound(-1.f, q.w, 1.f));
    if(sw < 1e-7f) return glm::vec3(0.f);
    return glm::vec3(q.x, q.y, q.z)/sw*ang;
}

void setDiffs(func* const f[3], const float diff[3])
{
    for(int c = 0; c < 3; ++c) {
        subfunc* s = f[c]->funcList.last();
        s->update(s->minArgument, s->maxArgument, diff[c]);
    }
}

// index of the reference node at heart-line length `len`
int refAtLength(const QVector<mnode>& n, float len)
{
    int lo = 0, hi = n.size()-1;
    if(len <= n[0].fTotalHeartLength) return 0;
    if(len >= n[hi].fTotalHeartLength) return hi;
    while(hi - lo > 1) {
        int mid = (lo + hi)/2;
        if(n[mid].fTotalHeartLength <= len) lo = mid; else hi = mid;
    }
    return (len - n[lo].fTotalHeartLength < n[hi].fTotalHeartLength - len) ? lo : hi;
}

// error at local node k after re-simulating from local node `from`, in the node's own axes,
// against the reference node at the same place on the track (same heart-line length)
glm::vec3 errorAt(track* t, section* sec, int from, int k, const QVector<mnode>& n, int* refIndex = NULL)
{
    t->updateTrack(sec, qMax(0, from - 1));
    if(k >= sec->lNodes.size()) k = sec->lNodes.size() - 1;
    const mnode& m = sec->lNodes[k];
    int ri = refAtLength(n, m.fTotalHeartLength);
    if(refIndex) *refIndex = ri;
    const mnode& target = n[ri];
    glm::vec3 D = glm::normalize(target.vDir), L = glm::normalize(target.vLat);
    // steer back onto the original line: aim a little towards it (closes the gap over ~10 m)
    glm::vec3 gap = target.vPos - m.vPos;
    gap -= glm::dot(gap, D)*D;
    glm::vec3 aim = glm::normalize(D + gap/10.f);
    glm::vec3 ax = glm::cross(D, aim);
    float sa = glm::length(ax);
    if(sa > 1e-7f) {
        glm::quat q = glm::angleAxis(std::atan2(sa, glm::dot(D, aim)), ax/sa);
        D = glm::normalize(q*D);
        L = glm::normalize(q*L);
    }
    glm::vec3 d = glm::normalize(m.vDir), l = glm::normalize(m.vLat), nn = glm::cross(d, l);
    glm::vec3 w = frameError(d, l, D, L);
    return glm::vec3(glm::dot(w, l), glm::dot(w, nn), glm::dot(w, d));
}

// Builds the section knot by knot: linear transitions every `spacing` seconds whose end values
// are solved (Newton, numerical 3x3 Jacobian) so the simulated track has exactly the original's
// orientation at every knot - the errors of an open-loop fit would otherwise add up to metres.
int shootSection(track* t, section* sec, const QVector<mnode>& n, const std::vector<float>& roll,
                 int a, int b, float spacing, float lambdaG)
{
    func* const f[3] = { sec->normForce, sec->latForce, sec->rollFunc };
    float total = (b - a)/F_HZ;
    // knot times: about every `spacing` metres of track, but at least every 0.5 s
    std::vector<float> knotT;
    {
        float lastL = n[a].fTotalHeartLength;
        int lastI = a;
        for(int i = a+1; i < b; ++i) {
            if(n[i].fTotalHeartLength - lastL >= spacing || i - lastI >= (int)(0.5f*F_HZ)) {
                if(b - i > (int)(0.1f*F_HZ)) knotT.push_back((i - a)/F_HZ);
                lastL = n[i].fTotalHeartLength;
                lastI = i;
            }
        }
        knotT.push_back(total);
    }
    int knots = (int)knotT.size();
    auto refVal = [&](int c, int gi) {
        return c == 0 ? n[gi].forceNormal : c == 1 ? n[gi].forceLateral : roll[gi];
    };
    for(int c = 0; c < 3; ++c) {
        while(f[c]->funcList.size() > 1) { delete f[c]->funcList.last(); f[c]->funcList.removeLast(); }
        f[c]->funcList[0]->changeDegree(linear);
        f[c]->funcList[0]->startValue = refVal(c, a);
    }
    float prevT = 0.f;
    for(int k = 1; k <= knots; ++k) {
        float tk = knotT[k-1];
        int gk = qMin(b, a + (int)(tk*F_HZ + 0.5f));
        int lk = gk - a;
        int lprev = (int)(prevT*F_HZ + 0.5f);
        float diff[3];
        for(int c = 0; c < 3; ++c) {
            if(k > 1) {
                int last = f[c]->funcList.size() - 1;
                f[c]->appendSubFunction(tk - prevT, last);
                f[c]->funcList.last()->changeDegree(linear);
            }
            subfunc* s = f[c]->funcList.last();
            s->update(prevT, tk, 0.f);
        }
        {
            // where on the original will this knot be? (current speed, extrapolated)
            t->updateTrack(sec, qMax(0, lprev - 1));
            const mnode& pm = sec->lNodes[qMin(lprev, sec->lNodes.size()-1)];
            int gi = refAtLength(n, pm.fTotalHeartLength + pm.fVel*(tk - prevT));
            if(k == knots) gi = b;
            for(int c = 0; c < 3; ++c) diff[c] = refVal(c, gi) - f[c]->funcList.last()->startValue;
        }
        // least squares: hit the original's orientation, but stay close to the original's values -
        // matching the orientation alone makes the values zig-zag from knot to knot
        const float step[3] = { 0.05f, 0.05f, 5.f };
        const float lambda[3] = { lambdaG, lambdaG, lambdaG*(0.0175f*0.0175f) };
        float refDiff[3] = { diff[0], diff[1], diff[2] };
        for(int it = 0; it < 4; ++it) {
            setDiffs(f, diff);
            glm::vec3 e = errorAt(t, sec, lprev, lk, n);
            glm::mat3 J;
            for(int c = 0; c < 3; ++c) {
                float d2[3] = { diff[0], diff[1], diff[2] };
                d2[c] += step[c];
                setDiffs(f, d2);
                J[c] = (errorAt(t, sec, lprev, lk, n) - e)/step[c];
            }
            glm::mat3 A = glm::transpose(J)*J;
            glm::vec3 rhs = -(glm::transpose(J)*e);
            for(int c = 0; c < 3; ++c) {
                A[c][c] += lambda[c];
                rhs[c] += lambda[c]*(refDiff[c] - diff[c]);
            }
            if(std::fabs(glm::determinant(A)) < 1e-20f) break;
            glm::vec3 delta = glm::inverse(A)*rhs;
            for(int c = 0; c < 3; ++c) diff[c] += delta[c];
            if(glm::length(delta) < 1e-5f) break;
        }
        setDiffs(f, diff);
        if(k == knots) {
            // end the section where the original stretch ends (same heart-line length)
            for(int it = 0; it < 3; ++it) {
                t->updateTrack(sec, qMax(0, lprev - 1));
                const mnode& e = sec->lNodes.last();
                float gap = n[b].fTotalHeartLength - e.fTotalHeartLength;
                if(std::fabs(gap) < 0.01f || e.fVel < 0.1f) break;
                float newEnd = qMax(prevT + 0.05f, f[0]->funcList.last()->maxArgument + gap/e.fVel);
                for(int c = 0; c < 3; ++c) {
                    subfunc* s = f[c]->funcList.last();
                    s->update(s->minArgument, newEnd, s->symArg);
                }
            }
            tk = f[0]->funcList.last()->maxArgument;
        }
        if(qEnvironmentVariableIsSet("LIQUIDFVD_DEBUG_FIT")) {
            int ri = 0;
            glm::vec3 e = errorAt(t, sec, lprev, lk, n, &ri);
            const mnode& m = sec->lNodes[qMin(lk, sec->lNodes.size()-1)];
            qDebug("knot t=%.2f err=%.5f pos dev=%.3f v=%.2f/%.2f diff=%.3f %.3f %.2f", tk, glm::length(e),
                   glm::distance(m.vPos, n[ri].vPos), m.fVel, n[ri].fVel, diff[0], diff[1], diff[2]);
        }
        t->updateTrack(sec, qMax(0, lprev - 1));
        prevT = tk;
    }
    return knots*3;
}

} // namespace

bool buildForceSections(trackHandler* target, section* reference, QString* report, const forceFitOptions& opt)
{
    secnlcsv* ref = dynamic_cast<secnlcsv*>(reference);
    if(!ref || ref->lNodes.size() < 3) {
        if(report) *report = QObject::tr("nothing to convert");
        return false;
    }
    const QVector<mnode>& n = ref->lNodes;
    track* t = target->trackData;
    trackWidget* tw = target->trackWidgetItem;

    // same physics and heart line as the reference
    track* rt = ref->parent;
    t->fHeart = rt->fHeart;
    t->fFriction = rt->fFriction;
    t->fResistance = rt->fResistance;

    std::vector<float> roll = rollSpeeds(n);

    // anchor = first node of the reference (it starts towards -z, see the importer)
    const mnode& n0 = n[0];
    float pitch = std::asin(qBound(-1.f, glm::normalize(n0.vDir).y, 1.f))*180.f/F_PI;
    *t->anchorNode = mnode(glm::vec3(0.f), glm::vec3(0.f, 0.f, -1.f), 0.f, n0.fVel, n0.forceNormal, n0.forceLateral);
    t->startPitch = pitch;
    t->anchorNode->updateNorm();
    t->anchorNode->changePitch(pitch, false);
    {
        // bank: angle of the reference's lateral vector against the pitched anchor's
        glm::vec3 d = t->anchorNode->vDir, la = t->anchorNode->vLat, lr = glm::normalize(n0.vLat);
        float ang = std::atan2(glm::dot(glm::cross(la, lr), d), glm::dot(la, lr))*180.f/F_PI;
        t->anchorNode->setRoll(-ang);
    }
    t->anchorNode->fRollSpeed = roll[0];
    t->anchorNode->fEnergy = 0.5f*n0.fVel*n0.fVel + F_G*t->anchorNode->fPosHearty(0.9f*t->fHeart);

    // stretches: free running (physics) and lift (speed held)
    QVector<char> lifted = ref->lifted;
    while(lifted.size() < n.size()) lifted.append(0);
    struct stretch { int a, b; bool lift; };
    std::vector<stretch> parts;
    int start = 0;
    const int minLen = (int)(0.5f*F_HZ);       // short blips are merged into their neighbour
    for(int i = 1; i <= n.size()-1; ++i) {
        bool change = (i == n.size()-1) || (lifted[i] != lifted[start] && i - start >= minLen);
        if(change) {
            parts.push_back({start, i, lifted[start] != 0});
            start = i;
        }
    }

    float vLift = qMax(0.5f, rt->anchorNode->fVel);
    int transitions = 0;
    tw->selSection = NULL;
    for(size_t p = 0; p < parts.size(); ++p) {
        const stretch& s = parts[p];
        tw->addSection(forced);
        section* sec = t->lSections.last();
        sec->bSpeed = s.lift ? 0 : 1;
        sec->fVel = vLift;
        sec->sName = s.lift ? QObject::tr("Lift") : QObject::tr("Imported %1").arg(p+1);

        transitions += shootSection(t, sec, n, roll, s.a, s.b, opt.knotSpacing, opt.stiffness);
    }
    t->updateTrack(0, 0);
    tw->setNames();

    // how far the rebuilt ride ends up from the original
    // (compared at the same place along the track)
    float worst = 0.f;
    int m = t->getNumPoints();
    for(int i = 0; i <= m; i += 50) {
        mnode* a = t->getPoint(i);
        if(a) worst = qMax(worst, glm::distance(a->vPos, n[refAtLength(n, a->fTotalHeartLength)].vPos));
    }
    float endGap = glm::distance(t->getPoint(m)->vPos, n.last().vPos);
    if(report) {
        *report = QObject::tr("%1 sections, %2 transitions; deviation from the original: max %3 m, end %4 m")
                .arg(parts.size()).arg(transitions).arg(worst, 0, 'f', 2).arg(endGap, 0, 'f', 2);
    }
    return true;
}
