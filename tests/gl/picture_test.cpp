// A surface's picture changing over time (Picture keyframes), and lyrics: a Text picture shown one line at a time,
// the line chosen by the surface's Lyric line keyframes. Drawn, played, saved and recalled from presets.
#include "GlTestSupport.h"
#include "Params.h"
#include "Presets.h"
#include "ProjectIO.h"
#include "Renderer.h"

int main() {
    GlContext gl; if (!gl.ok) return skipTest("no OpenGL 3.3 context available");
    Renderer renderer; Project p;
    p.outW = 200; p.outH = 200;
    RenderTarget rt = makeRenderTarget(200, 200);
    auto solid = [&](float r, float g, float b) { GenSettings s = GenSettings::defaults(GenType::Solid); s.values["color"] = {r, g, b, 1}; s.setSize(8, 8); return p.media.addGenerator(s); };
    const int red = solid(1, 0, 0), blue = solid(0, 0, 1);
    auto px = [&] { unsigned char d[4]; glBindFramebuffer(GL_FRAMEBUFFER, rt.fbo); glReadPixels(100, 100, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, d); glBindFramebuffer(GL_FRAMEBUFFER, 0); return Px{d[0], d[1], d[2]}; };
    auto at = [&](double t) { p.transport.time = t; applyTimeline(p); p.updateMedia(0.0); renderer.renderStage(rt, p); };

    Surface& s = p.addSurface(Shape::Quad, red);
    s.out[0] = {0, 0}; s.out[1] = {1, 0}; s.out[2] = {1, 1}; s.out[3] = {0, 1};
    const int id = s.id;
    at(0);
    expect("a surface shows its own picture", isColor(px(), 255, 0, 0, 3));
    { const int tid = p.timeline.addTrack(surfaceParamPath(id, "picture"));
      p.timeline.setKeyAt(tid, 0.0, 0.0f, Interp::Hold);                    // 0: its own picture
      p.timeline.setKeyAt(tid, 2.0, (float)blue, Interp::Hold);
      p.timeline.setKeyAt(tid, 4.0, (float)red, Interp::Hold); }
    at(1);   expect("Picture keyframes: its own picture at first", isColor(px(), 255, 0, 0, 3));
    at(2.5); expect("...another picture from the second keyframe", isColor(px(), 0, 0, 255, 3));
    at(4.5); expect("...and another from the third", isColor(px(), 255, 0, 0, 3));
    p.find(id)->picture = 99; renderer.renderStage(rt, p);
    expect("a picture that isn't there (deleted) falls back to the surface's own", isColor(px(), 255, 0, 0, 3));

    // ---- lyrics
    GenSettings ts = GenSettings::defaults(GenType::Text); ts.texts["text"] = "first line\nsecond line\r\nthird"; ts.values["lyrics"] = {1, 0, 0, 0}; ts.setSize(64, 32);
    const int lyr = p.media.addGenerator(ts);
    GeneratorSource* g = p.media.find(lyr)->generator();
    p.timeline.removeTrack(p.timeline.findTrackByPath(surfaceParamPath(id, "picture"))->id);
    p.find(id)->picture = 0; p.find(id)->mediaId = lyr;
    { const int tid = p.timeline.addTrack(surfaceParamPath(id, "textLine"));
      p.timeline.setKeyAt(tid, 0.0, 1.0f, Interp::Hold); p.timeline.setKeyAt(tid, 1.0, 2.0f, Interp::Hold);
      p.timeline.setKeyAt(tid, 2.0, 0.0f, Interp::Hold); p.timeline.setKeyAt(tid, 3.0, 3.0f, Interp::Hold); }
    at(0.5); expect("lyrics: line 1 at first", g->currentText() == "first line");
    at(1.5); expect("...line 2 from its keyframe", g->currentText() == "second line");
    at(2.5); expect("...a gap (line 0) shows nothing", g->currentText().empty());
    at(3.5); expect("...and line 3 (a Windows line ending is no problem)", g->currentText() == "third");
    g->settings.values["lyrics"] = {0, 0, 0, 0}; at(3.5);
    expect("without 'one line at a time' the whole text shows", g->currentText() == ts.texts["text"]);
    g->settings.values["lyrics"] = {1, 0, 0, 0};

    // ---- saved, and recalled from presets (switched at once, never faded through other values)
    const std::string text = projectToJson(p, "");
    Project q; LoadReport rep;
    expect("it all loads back exactly", loadProjectFromJson(q, text, "", rep) && projectToJson(q, "") == text && q.media.find(lyr)->generator()->settings.num("lyrics") >= 0.5f);
    Surface& s2 = *p.find(id);
    s2.textLine = 3; s2.picture = (float)blue;
    const Preset pr = capturePreset(p, "verse", 2.0f);
    s2.textLine = 1; s2.picture = 0;
    PresetPlayer player; player.start(p, pr, 0); player.update(p, 0.1);
    expect("a preset switches the lyric line and the picture at once, even with a fade", nearf(s2.textLine, 3.0f, 1e-6) && nearf(s2.picture, (float)blue, 1e-6));
    expect("Picture and Lyric line are whole numbers", [&] { setParam(p, surfaceParamPath(id, "textLine"), 2.4f); return nearf(p.find(id)->textLine, 2.0f, 1e-6); }());
    expect("no OpenGL errors", glGetError() == GL_NO_ERROR);
    destroyRenderTarget(rt);
    return finishTest();
}
