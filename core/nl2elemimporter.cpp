#include "nl2elemimporter.h"
#include <QFile>
#include <QXmlStreamReader>
#include <cmath>

namespace {

struct Vertex { glm::vec3 p; bool strict; };
struct Roll { glm::vec3 up; glm::vec3 right; float coord; };

// NoLimits 2 element splines are uniform cubic B-splines over the vertices; a "strict" vertex
// is passed through exactly (and two strict vertices in a row give a straight piece).
// Every vertex gives one point on the curve plus the tangent there; the pieces between them are
// cubic Hermite curves - for plain vertices that is exactly the uniform B-spline.
void curvePoints(const QList<Vertex>& v, QList<glm::vec3>& P, QList<glm::vec3>& Tout, QList<glm::vec3>& Tin)
{
    int n = v.size();
    for(int i = 0; i < n; ++i) {
        bool ends = (i == 0 || i == n-1);
        if(v[i].strict || ends) {
            P.append(v[i].p);
            glm::vec3 next = i < n-1 ? v[i+1].p - v[i].p : v[i].p - v[i-1].p;
            glm::vec3 prev = i > 0   ? v[i].p - v[i-1].p : next;
            // the curve leaves / enters a strict vertex towards its neighbour
            Tout.append(next);
            Tin.append(prev);
        } else {
            P.append((v[i-1].p + 4.f*v[i].p + v[i+1].p)/6.f);
            glm::vec3 t = 0.5f*(v[i+1].p - v[i-1].p);
            Tout.append(t);
            Tin.append(t);
        }
    }
}

glm::vec3 hermite(const glm::vec3& p0, const glm::vec3& t0, const glm::vec3& p1, const glm::vec3& t1, float s)
{
    float s2 = s*s, s3 = s2*s;
    return (2*s3 - 3*s2 + 1)*p0 + (s3 - 2*s2 + s)*t0 + (-2*s3 + 3*s2)*p1 + (s3 - s2)*t1;
}

glm::vec3 upAt(const QList<Roll>& rolls, float coord, const glm::vec3& dir)
{
    glm::vec3 up(0.f, 1.f, 0.f);
    if(!rolls.isEmpty()) {
        int k = 0;
        while(k < rolls.size()-1 && rolls[k+1].coord < coord) ++k;
        if(k >= rolls.size()-1 || coord <= rolls[k].coord) {
            up = (coord <= rolls[0].coord) ? rolls[0].up : rolls[k].up;
        } else {
            float span = rolls[k+1].coord - rolls[k].coord;
            float t = span > 1e-9f ? (coord - rolls[k].coord)/span : 0.f;
            up = (1.f - t)*rolls[k].up + t*rolls[k+1].up;
        }
    }
    up -= glm::dot(up, dir)*dir;                 // perpendicular to the track
    float l = glm::length(up);
    if(l < 1e-6f) {
        // up parallel to the direction (vertical track): fall back to any perpendicular
        up = std::fabs(dir.y) < 0.9f ? glm::vec3(0.f, 1.f, 0.f) : glm::vec3(1.f, 0.f, 0.f);
        up -= glm::dot(up, dir)*dir;
        l = glm::length(up);
    }
    return up/l;
}

} // namespace

bool importNL2Element(const QString& fileName, QList<mnode>& nodes, QString* error, float step)
{
    nodes.clear();
    QFile file(fileName);
    if(!file.open(QIODevice::ReadOnly)) {
        if(error) *error = QObject::tr("Cannot open %1").arg(fileName);
        return false;
    }

    QList<Vertex> verts;
    QList<Roll> rolls;
    QXmlStreamReader xml(&file);
    while(!xml.atEnd()) {
        xml.readNext();
        if(!xml.isStartElement()) continue;
        if(xml.name() == QLatin1String("vertex")) {
            Vertex v; v.p = glm::vec3(0.f); v.strict = false;
            while(!(xml.isEndElement() && xml.name() == QLatin1String("vertex")) && !xml.atEnd()) {
                xml.readNext();
                if(!xml.isStartElement()) continue;
                QStringRef n = xml.name();
                QString t = xml.readElementText();
                if(n == QLatin1String("x")) v.p.x = t.toFloat();
                else if(n == QLatin1String("y")) v.p.y = t.toFloat();
                else if(n == QLatin1String("z")) v.p.z = t.toFloat();
                else if(n == QLatin1String("strict")) v.strict = t.trimmed() == QLatin1String("true");
            }
            verts.append(v);
        } else if(xml.name() == QLatin1String("roll")) {
            Roll r; r.up = glm::vec3(0.f, 1.f, 0.f); r.right = glm::vec3(1.f, 0.f, 0.f); r.coord = 0.f;
            while(!(xml.isEndElement() && xml.name() == QLatin1String("roll")) && !xml.atEnd()) {
                xml.readNext();
                if(!xml.isStartElement()) continue;
                QStringRef n = xml.name();
                float f = xml.readElementText().toFloat();
                if(n == QLatin1String("ux")) r.up.x = f;
                else if(n == QLatin1String("uy")) r.up.y = f;
                else if(n == QLatin1String("uz")) r.up.z = f;
                else if(n == QLatin1String("rx")) r.right.x = f;
                else if(n == QLatin1String("ry")) r.right.y = f;
                else if(n == QLatin1String("rz")) r.right.z = f;
                else if(n == QLatin1String("coord")) r.coord = f;
            }
            rolls.append(r);
        }
    }
    if(xml.hasError()) {
        if(error) *error = QObject::tr("%1 is not a valid NoLimits element: %2").arg(fileName, xml.errorString());
        return false;
    }
    if(verts.size() < 2) {
        if(error) *error = QObject::tr("%1 contains no track (fewer than two vertices)").arg(fileName);
        return false;
    }

    // dense polyline along the spline
    QList<glm::vec3> P, Tout, Tin;
    curvePoints(verts, P, Tout, Tin);
    QList<glm::vec3> dense;
    const int sub = 64;
    for(int i = 0; i < P.size()-1; ++i) {
        for(int k = (i == 0 ? 0 : 1); k <= sub; ++k) {
            dense.append(hermite(P[i], Tout[i], P[i+1], Tin[i+1], (float)k/sub));
        }
    }
    QVector<float> acc(dense.size());
    acc[0] = 0.f;
    for(int i = 1; i < dense.size(); ++i) acc[i] = acc[i-1] + glm::distance(dense[i], dense[i-1]);
    float total = acc.last();
    if(total < 0.01f) {
        if(error) *error = QObject::tr("%1: the track has no length").arg(fileName);
        return false;
    }

    // resample every `step` metres; roll coord = fraction of the length (as NoLimits writes it)
    glm::vec3 origin = dense[0];
    int j = 0;
    int count = (int)std::ceil(total/step);
    for(int s = 0; s <= count; ++s) {
        float d = qMin(total, s*step);
        while(j < dense.size()-2 && acc[j+1] < d) ++j;
        float seg = acc[j+1] - acc[j];
        float t = seg > 1e-9f ? (d - acc[j])/seg : 0.f;
        glm::vec3 pos = dense[j] + t*(dense[j+1] - dense[j]);
        glm::vec3 dir = glm::normalize(dense[j+1] - dense[j]);
        glm::vec3 up = upAt(rolls, d/total, dir);
        mnode node;
        node.vPos = pos - origin;
        node.vDir = dir;
        node.vLat = glm::normalize(glm::cross(dir, up));
        nodes.append(node);
    }

    // turn the track about the vertical so it starts towards -z (the anchor's direction in FVD);
    // where the track sits in the world is the anchor's yaw / position, not the node data
    glm::vec3 d0 = nodes[0].vDir;
    if(std::fabs(d0.x) + std::fabs(d0.z) > 1e-6f) {
        float yaw = std::atan2(d0.x, -d0.z);      // angle from -z towards +x
        float c = std::cos(yaw), sn = std::sin(yaw);
        auto rot = [c, sn](const glm::vec3& v) {   // rotation about the vertical that maps the start direction to -z
            return glm::vec3(c*v.x + sn*v.z, v.y, -sn*v.x + c*v.z);
        };
        for(int i = 0; i < nodes.size(); ++i) {
            nodes[i].vPos = rot(nodes[i].vPos);
            nodes[i].vDir = rot(nodes[i].vDir);
            nodes[i].vLat = rot(nodes[i].vLat);
        }
    }
    return true;
}
