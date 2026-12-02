// Tap-along lyrics through the real editor: play the show and press T as each line starts (Shift+T: a gap).
#include "UiTest.h"

int main() {
    UiTest ui; if (!ui.ok()) return skipTest("no OpenGL 3.3 context available");
    Project& p = *ui.project;
    GenSettings ts = GenSettings::defaults(GenType::Text); ts.texts["text"] = "one\ntwo\nthree"; ts.values["lyrics"] = {1, 0, 0, 0}; ts.setSize(64, 32);
    const int lyr = p.media.addGenerator(ts);
    const int id = p.addSurface(Shape::Quad, lyr).id;
    ui.warmup();
    auto keys = [&] { std::vector<std::pair<double, int>> v; if (const Track* t = p.timeline.findTrackByPath(surfaceParamPath(id, "textLine"))) for (const Clip& c : t->clips) for (const Keyframe& k : c.data->keys) v.push_back({c.start + k.t, (int)std::lround(k.v)}); return v; };
    auto text = [&] { return p.media.find(lyr)->generator()->currentText(); };

    ui.act([&] { p.transport.time = 1.0; p.transport.playing = true; });
    ui.wait(2); ui.key(ImGuiKey_T);
    ui.check("T while playing: line 1, at that moment", [&] { auto k = keys(); return k.size() == 1 && k[0].second == 1 && k[0].first > 0.99 && k[0].first < 1.2; });
    ui.wait(30); ui.key(ImGuiKey_T);
    ui.check("T again: the next line", [&] { auto k = keys(); return k.size() == 2 && k[1].second == 2; });
    ui.check("...and the picture shows it", [&] { return text() == "two"; });
    ui.wait(30);
    ui.act([&] { ui.io().AddKeyEvent(ImGuiMod_Shift, true); }); ui.key(ImGuiKey_T); ui.act([&] { ui.io().AddKeyEvent(ImGuiMod_Shift, false); });
    ui.check("Shift+T: a gap (nothing shown)", [&] { auto k = keys(); return k.size() == 3 && k[2].second == 0; });
    ui.wait(10);
    ui.check("...nothing shows", [&] { return text().empty(); });
    ui.wait(20); ui.key(ImGuiKey_T);
    ui.check("T after a gap goes on with the line after the last one", [&] { auto k = keys(); return k.size() == 4 && k[3].second == 3; });
    ui.act([&] { p.transport.playing = false; });
    ui.ctrl(ImGuiKey_Z); ui.wait(3);
    ui.check("each tap is its own undo step", [&] { return keys().size() == 3; });
    ui.run();
    return finishTest();
}
