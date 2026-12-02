#pragma once
#include "Homography.h"
#include "Mesh.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

// A surface's shape is a mask inside its quad. The quad is what you warp;
// the shape (circle, triangle, freeform polygon) is cut out of it.
//   Line     - two or more points joined in order (closed: an outline), lineWidth thick; the picture runs along it
//   Freeform - a polygon of any number of points (poly), in the quad's own 0..1 square
//   Object3D - a 3D model (built-in or an OBJ file) wearing the media as its texture, rendered, then mapped by the quad
enum class Shape { Quad = 0, Circle = 1, Triangle = 2, Line = 3, Freeform = 4, Object3D = 5 };
constexpr int kShapeCount = 6;

inline const char* shapeName(Shape s) {
    switch (s) {
        case Shape::Circle:   return "Circle";
        case Shape::Triangle: return "Triangle";
        case Shape::Line:     return "Line";
        case Shape::Freeform: return "Freeform";
        case Shape::Object3D: return "3D Object";
        default:              return "Quad";
    }
}
inline const char* shapeTag(Shape s) {
    switch (s) {
        case Shape::Circle:   return "O";
        case Shape::Triangle: return "^";
        case Shape::Line:     return "/";
        case Shape::Freeform: return "*";
        case Shape::Object3D: return "3D";
        default:              return "#";
    }
}
inline const char* shapeKey(Shape s) {
    switch (s) {
        case Shape::Circle:   return "circle";
        case Shape::Triangle: return "triangle";
        case Shape::Line:     return "line";
        case Shape::Freeform: return "freeform";
        case Shape::Object3D: return "object3d";
        default:              return "quad";
    }
}
inline Shape shapeFromKey(const std::string& k) {
    for (int i = 0; i < kShapeCount; i++) if (k == shapeKey((Shape)i)) return (Shape)i;
    return Shape::Quad;
}

constexpr int kMaxPolyPoints = 64;
// Freeform points live inside their quad (0..1). The picture is cut at the quad's edges, so a point outside would
// show nothing there; to reach further, warp the quad's corners.
inline Vec2 clampUnit(Vec2 v) { return Vec2{std::max(0.0f, std::min(1.0f, v.x)), std::max(0.0f, std::min(1.0f, v.y))}; }          // a freeform polygon's points (the shader has room for this many)
inline std::vector<Vec2> defaultPolygon() {  // a hexagon filling the quad
    std::vector<Vec2> p;
    for (int i = 0; i < 6; i++) { const float a = 6.2831853f * (i + 0.5f) / 6.0f; p.push_back(Vec2{0.5f + 0.5f * std::cos(a), 0.5f + 0.5f * std::sin(a)}); }
    return p;
}

// How a 3D object is lit: a light model, an ambient term, a material, and three lights (directional, point, spot).
// Positions are in the model's world: the model sits at the origin with radius 1, the camera looks at it from +Z.
enum class LightModel { Unlit = 0, Phong = 1, BlinnPhong = 2, Toon = 3 };
constexpr int kLightModelCount = 4;
inline const char* lightModelName(LightModel m) { static const char* n[] = {"Unlit", "Phong", "Blinn-Phong", "Toon"}; return n[(int)m]; }
struct LightRig {
    float model = 2.0f;                                                    // LightModel, as a number so it can be animated
    float ambient = 0.2f;
    float kd = 1.0f, ks = 0.5f, shininess = 32.0f;                         // material: diffuse, specular, shininess
    float dirIntensity = 1.0f, dirAzimuth = -30.0f, dirElevation = 30.0f;  // degrees: 0/0 = from the camera's side
    float dirR = 1.0f, dirG = 1.0f, dirB = 1.0f;
    float pointIntensity = 0.0f, pointX = 1.5f, pointY = 1.0f, pointZ = 2.0f, pointRange = 4.0f;
    float pointR = 1.0f, pointG = 0.6f, pointB = 0.3f;
    float spotIntensity = 0.0f, spotX = -2.0f, spotY = 2.0f, spotZ = 2.5f, spotAngle = 25.0f, spotSoftness = 0.3f;   // the spot aims at the model
    float spotR = 0.4f, spotG = 0.7f, spotB = 1.0f;
};

// A mask cuts part of a surface away. It lives in the surface's own 0..1 square (like a freeform outline), so it
// follows the surface's warp, transform and shape. Several masks combine: each one multiplies what is left.
enum class MaskShape { Rectangle = 0, Ellipse = 1, Polygon = 2 };
enum class MaskMode  { Hide = 0, ShowOnly = 1 };       // hide what is inside it / show only what is inside it
constexpr int kMaxMasks = 6, kMaxMaskPoints = 16;
inline const char* maskShapeKey(MaskShape s)  { return s == MaskShape::Ellipse ? "ellipse" : s == MaskShape::Polygon ? "polygon" : "rectangle"; }
inline const char* maskShapeName(MaskShape s) { return s == MaskShape::Ellipse ? "Ellipse" : s == MaskShape::Polygon ? "Polygon" : "Rectangle"; }
inline MaskShape maskShapeFromKey(const std::string& k) { return k == "ellipse" ? MaskShape::Ellipse : k == "polygon" ? MaskShape::Polygon : MaskShape::Rectangle; }

struct Mask {
    std::string name;
    MaskShape   shape = MaskShape::Rectangle;
    MaskMode    mode = MaskMode::Hide;
    bool        enabled = true;
    float       feather = 0.0f;                   // soft edge width, in the surface's 0..1 units
    Vec2        min{0.3f, 0.3f}, max{0.7f, 0.7f}; // rectangle / ellipse: its box
    std::vector<Vec2> points;                     // polygon
};
// A mask's outline in the surface's 0..1 square (an ellipse as many points), for drawing and clicking.
inline std::vector<Vec2> maskOutline(const Mask& m) {
    if (m.shape == MaskShape::Polygon) return m.points;
    if (m.shape == MaskShape::Rectangle) return {m.min, Vec2{m.max.x, m.min.y}, m.max, Vec2{m.min.x, m.max.y}};
    std::vector<Vec2> pts;
    const float cx = (m.min.x + m.max.x) * 0.5f, cy = (m.min.y + m.max.y) * 0.5f, rx = (m.max.x - m.min.x) * 0.5f, ry = (m.max.y - m.min.y) * 0.5f;
    for (int i = 0; i < 48; i++) { const float a = 6.2831853f * i / 48.0f; pts.push_back(Vec2{cx + rx * std::cos(a), cy + ry * std::sin(a)}); }
    return pts;
}
inline Mask makeMask(MaskShape shape, const std::string& name) {
    Mask m; m.shape = shape; m.name = name;
    if (shape == MaskShape::Polygon) m.points = {{0.5f, 0.25f}, {0.75f, 0.7f}, {0.25f, 0.7f}};
    return m;
}

// How a surface combines with what is already on the stage.
enum class Blend { Over = 0, Add = 1, Multiply = 2, Screen = 3 };
inline const char* blendKey(Blend b)  { return b == Blend::Add ? "add" : b == Blend::Multiply ? "multiply" : b == Blend::Screen ? "screen" : "over"; }
inline const char* blendName(Blend b) { return b == Blend::Add ? "Add" : b == Blend::Multiply ? "Multiply" : b == Blend::Screen ? "Screen" : "Over"; }
inline Blend blendFromKey(const std::string& k) { return k == "add" ? Blend::Add : k == "multiply" ? Blend::Multiply : k == "screen" ? Blend::Screen : Blend::Over; }

// A surface has TWO quads:
//   in  - which region of the media it shows (normalized media coords, (0,0) = top-left)
//   out - where it lands on the stage      (normalized stage coords, (0,0) = top-left)
struct Surface {
    int         id = 0;               // stable for the life of the project; timelines will refer to this
    std::string name;
    int         folderId = 0;         // the folder it is in (0 = top level); see Project::folders
    Shape       shape   = Shape::Quad;
    bool        visible = true;
    int         mediaId = 1;
    Vec2        in[4]  = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    Vec2        out[4] = {{0.36f, 0.25f}, {0.64f, 0.25f}, {0.64f, 0.75f}, {0.36f, 0.75f}};
    float       opacity = 1.0f;       // 0..1
    bool        flipH = false, flipV = false;
    Blend       blend = Blend::Over;

    // ---- animatable look (the timeline can drive every one of these; see Params.h)
    float feather = 0.0f;                                     // soft edge, 0 = crisp
    // Transform of the OUTPUT quad, applied on top of the mapped corners about the quad's centre:
    float posX = 0.0f, posY = 0.0f;                           // move, as a fraction of the stage's width / height
    float rotation = 0.0f;                                    // degrees, clockwise
    float spin = 0.0f;                                        // degrees per second: keeps turning by itself, timed by the show clock
    float scale = 1.0f, scaleX = 1.0f, scaleY = 1.0f;         // multipliers
    // Transform of the PICTURE inside the surface (scroll, zoom, spin):
    float contentX = 0.0f, contentY = 0.0f;                   // move the picture, as a fraction of the picture's width / height
    float contentScale = 1.0f;                                // zoom (2 = twice as big)
    float contentRotation = 0.0f;                             // degrees, clockwise
    // Colour:
    float tintR = 1.0f, tintG = 1.0f, tintB = 1.0f;
    float hue = 0.0f;                                         // degrees around the colour wheel
    float saturation = 1.0f, contrast = 1.0f, brightness = 0.0f;
    // Picture over time: keyframes on these pick another picture (a media id; 0 = mediaId) and, for a Text picture shown
    // one line at a time (lyrics), which of its lines (1 = the first; 0 = none, a gap)
    float picture = 0.0f;
    float textLine = 1.0f;

    // ---- Line: its points on the stage (two or more, joined in order; closed = the last joins the first, an outline)
    //      and its width (a fraction of the stage height). The picture runs along it, from the first point to the last.
    std::vector<Vec2> linePts{{0.30f, 0.50f}, {0.70f, 0.50f}};
    bool  lineClosed = false;
    float lineWidth = 0.02f;
    // ---- Freeform: the polygon's points, in the quad's 0..1 square
    std::vector<Vec2> poly = defaultPolygon();
    // ---- masks (cut parts of the surface away), applied in order
    std::vector<Mask> masks;
    // ---- 3D object: which model, and how it is turned and viewed
    MeshKind    meshKind = MeshKind::Cube;
    std::string meshPath;                                     // MeshKind::File only
    float rotX = -20.0f, rotY = 30.0f, rotZ = 0.0f;           // degrees: turned around Y, then X, then Z
    float spinX = 0.0f, spinY = 0.0f, spinZ = 0.0f;           // degrees per second around each axis, timed by the show clock
    float objScale = 1.0f;
    float fov = 40.0f;                                        // the virtual camera's field of view, degrees
    float shading = 0.0f;                                     // "Lighting": 0 = the picture as it is (the projector is the light), 1 = fully lit
    LightRig light;
    double clock = 0.0;                                       // the show time the spins are at (set by applyTimeline; not saved)
};

constexpr int kMaxLinePoints = 64;

// A line's quad (what its transform turns and scales, and what its masks sit in), square in PIXELS (aspect = stage w / h):
// for a straight line, the strip from its first point to its last, lineWidth thick; for one with more points, the box
// round them all.
inline bool lineQuad(const Surface& s, float aspect, Vec2 q[4]) {
    if (s.linePts.size() < 2) return false;
    const float hw = std::max(0.0005f, s.lineWidth) * 0.5f;
    if (s.linePts.size() == 2 && !s.lineClosed) {
        const Vec2 a = s.linePts.front(), b = s.linePts.back();
        const float dx = (b.x - a.x) * aspect, dy = b.y - a.y, len = std::hypot(dx, dy);
        if (len < 1e-6f) return false;
        const float nx = -dy / len * hw / aspect, ny = dx / len * hw;     // the normal, back in stage units
        q[0] = {a.x - nx, a.y - ny}; q[1] = {b.x - nx, b.y - ny};
        q[2] = {b.x + nx, b.y + ny}; q[3] = {a.x + nx, a.y + ny};
        return true;
    }
    float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
    for (Vec2 p : s.linePts) { x0 = std::min(x0, p.x); x1 = std::max(x1, p.x); y0 = std::min(y0, p.y); y1 = std::max(y1, p.y); }
    x0 -= hw / aspect; x1 += hw / aspect; y0 -= hw; y1 += hw;
    q[0] = {x0, y0}; q[1] = {x1, y0}; q[2] = {x1, y1}; q[3] = {x0, y1};
    return true;
}
// Keeps a line's mapped quad in step with its end points (other shapes are left alone).
inline void syncLineQuad(Surface& s, float aspect) {
    if (s.shape != Shape::Line) return;
    Vec2 q[4];
    if (lineQuad(s, aspect, q)) for (int i = 0; i < 4; i++) s.out[i] = q[i];
}

// Maps a point through a 3x3 homography, including the perspective divide.
inline Vec2 mapPoint(const Mat3& M, Vec2 p) {
    const float* m = M.m;
    float x = m[0] * p.x + m[1] * p.y + m[2];
    float y = m[3] * p.x + m[4] * p.y + m[5];
    float w = m[6] * p.x + m[7] * p.y + m[8];
    return Vec2{x / w, y / w};
}

// The shape's outline in unit-square coordinates.
inline std::vector<Vec2> shapeOutlineUnit(Shape s, const std::vector<Vec2>* poly = nullptr) {
    std::vector<Vec2> pts;
    switch (s) {
        case Shape::Circle:
            for (int i = 0; i < 72; i++) {
                float a = 6.2831853f * i / 72.0f;
                pts.push_back(Vec2{0.5f + 0.5f * std::cos(a), 0.5f + 0.5f * std::sin(a)});
            }
            break;
        case Shape::Triangle:
            pts = {{0.5f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f}};
            break;
        case Shape::Freeform:
            pts = poly ? *poly : defaultPolygon();
            break;
        default:
            pts = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    }
    return pts;
}

// The shape's outline after being warped into the given quad.
inline std::vector<Vec2> outlineInQuad(const Surface& s, const Vec2 quad[4]) {
    std::vector<Vec2> pts;
    Mat3 H;
    if (!squareToQuad(quad, H)) return pts;
    for (Vec2 u : shapeOutlineUnit(s.shape, &s.poly)) pts.push_back(mapPoint(H, u));
    return pts;
}

inline bool pointInPolygon(const std::vector<Vec2>& poly, Vec2 p) {
    if (poly.size() < 3) return false;
    bool inside = false;
    for (size_t i = 0, j = poly.size() - 1; i < poly.size(); j = i++) {
        if (((poly[i].y > p.y) != (poly[j].y > p.y)) &&
            (p.x < (poly[j].x - poly[i].x) * (p.y - poly[i].y) / (poly[j].y - poly[i].y) + poly[i].x))
            inside = !inside;
    }
    return inside;
}

// Where the quad's diagonals cross. This is where the "move" handle sits.
inline Vec2 quadCenter(const Vec2 q[4]) {
    Vec2 d1{q[2].x - q[0].x, q[2].y - q[0].y};
    Vec2 d2{q[3].x - q[1].x, q[3].y - q[1].y};
    float denom = d1.x * d2.y - d1.y * d2.x;
    if (std::fabs(denom) < 1e-9f)
        return Vec2{(q[0].x + q[1].x + q[2].x + q[3].x) * 0.25f, (q[0].y + q[1].y + q[2].y + q[3].y) * 0.25f};
    float t = ((q[1].x - q[0].x) * d2.y - (q[1].y - q[0].y) * d2.x) / denom;
    return Vec2{q[0].x + t * d1.x, q[0].y + t * d1.y};
}

// ---------------------------------------------------------------------------------------------
// The quads that are actually drawn: the mapped quads moved / spun / scaled by the animatable
// transform. The mapped corners (what you drag) are never changed by animation, so the alignment
// you set up on the real object stays put.
//
// Rotation is done in PIXEL proportions (x multiplied by the picture's aspect ratio), otherwise a
// rotated square would shear on a 16:9 stage.
// ---------------------------------------------------------------------------------------------
inline Vec2 rotateAspect(Vec2 v, float degrees, float aspect) {
    const float a = degrees * 3.14159265358979f / 180.0f, c = std::cos(a), sn = std::sin(a);
    const float px = v.x * aspect, py = v.y;
    return Vec2{(px * c - py * sn) / aspect, px * sn + py * c};
}

// aspect = stage width / stage height
// A spin's angle at the surface's clock, kept small (a whole number of turns changes nothing).
inline float spinAngle(float degreesPerSecond, double clock) { return (float)std::fmod((double)degreesPerSecond * clock, 360.0); }

// The animatable transform, for one point of a surface whose quad has its middle at `c`.
inline Vec2 transformOut(const Surface& s, float aspect, Vec2 c, Vec2 p) {
    Vec2 v{(p.x - c.x) * s.scale * s.scaleX, (p.y - c.y) * s.scale * s.scaleY};   // scale first, in the quad's own directions...
    v = rotateAspect(v, s.rotation + spinAngle(s.spin, s.clock), aspect);         // ...then turn...
    return Vec2{c.x + v.x + s.posX, c.y + v.y + s.posY};                           // ...then move
}
inline void effectiveOut(const Surface& s, float aspect, Vec2 out[4]) {
    Vec2 base[4] = {s.out[0], s.out[1], s.out[2], s.out[3]};
    if (s.shape == Shape::Line) lineQuad(s, aspect, base);           // a line's quad always follows its points and width
    const Vec2 c = quadCenter(base);
    for (int i = 0; i < 4; i++) out[i] = transformOut(s, aspect, c, base[i]);
}
// A line as drawn: its points with the transform applied, and its half width (scaled with it, as a fraction of the stage height).
inline bool linePath(const Surface& s, float aspect, std::vector<Vec2>& pts, float& halfWidth) {
    Vec2 base[4];
    pts.clear();
    if (!lineQuad(s, aspect, base)) return false;
    const Vec2 c = quadCenter(base);
    for (Vec2 p : s.linePts) pts.push_back(transformOut(s, aspect, c, p));
    halfWidth = std::max(0.0005f, s.lineWidth) * 0.5f * std::sqrt(std::fabs(s.scale * s.scaleX * s.scale * s.scaleY));
    return true;
}
// How far a stage point is from a line's middle, as a fraction of the stage height.
inline float lineDistance(const std::vector<Vec2>& pts, bool closed, Vec2 p, float aspect) {
    float best = 1e9f;
    const int n = (int)pts.size(), segs = closed ? n : n - 1;
    for (int i = 0; i < segs; i++) {
        const Vec2 a = pts[i], b = pts[(i + 1) % n];
        const float ex = (b.x - a.x) * aspect, ey = b.y - a.y, wx = (p.x - a.x) * aspect, wy = p.y - a.y;
        const float t = std::max(0.0f, std::min(1.0f, (wx * ex + wy * ey) / std::max(1e-12f, ex * ex + ey * ey)));
        best = std::min(best, std::hypot(wx - ex * t, wy - ey * t));
    }
    return best;
}

// aspect = the media's width / height. The picture is moved, zoomed and spun, which means the window
// that looks at it moves the opposite way: the inverse of that transform is applied to the input quad.
inline void effectiveIn(const Surface& s, float aspect, Vec2 in[4]) {
    const Vec2 c = quadCenter(s.in);
    const float inv = 1.0f / std::max(0.01f, s.contentScale);
    for (int i = 0; i < 4; i++) {
        Vec2 v{(s.in[i].x - c.x - s.contentX) * inv, (s.in[i].y - c.y - s.contentY) * inv};
        v = rotateAspect(v, -s.contentRotation, aspect);
        in[i] = Vec2{c.x + v.x, c.y + v.y};
    }
}

// True when the animatable transform actually changes the quad (so the editor can show both outlines).
inline bool outTransformIsIdentity(const Surface& s) {
    return s.posX == 0.0f && s.posY == 0.0f && s.rotation == 0.0f && s.scale == 1.0f && s.scaleX == 1.0f && s.scaleY == 1.0f;
}
inline bool inTransformIsIdentity(const Surface& s) {
    return s.contentX == 0.0f && s.contentY == 0.0f && s.contentRotation == 0.0f && s.contentScale == 1.0f;
}
