// Line and freeform surfaces through the real editor: adding them, dragging a line's ends, and editing a
// freeform outline's points (drag, double-click an edge to add, right-click to delete) on the stage.
#include "UiTest.h"

int main() {
    UiTest ui; if (!ui.ok()) return skipTest("no OpenGL 3.3 context available");
    Project& p = *ui.project;
    const int orange = ui.addSolidMedia(255, 128, 0);
    ui.warmup();
    auto sel = [&]() -> Surface* { return p.selected(); };
    auto offset = [](UiTest::Pos base, float dx, float dy) { return [base, dx, dy] { ImVec2 b = base(); return ImVec2(b.x + dx, b.y + dy); }; };
    auto at = [&](Vec2 v) { return ui.stagePos(v.x, v.y); };
    // freeform point i on the stage, looked up when the step runs
    auto pointPos = [&](int i) { return [&ui, &p, i] { Surface* s = p.selected(); Mat3 H; squareToQuad(s->out, H); const Vec2 v = mapPoint(H, s->poly[i]); return ui.stagePos(v.x, v.y)(); }; };

    // ---- line
    ui.click(ui.uiCenter("button:+ Line"));
    ui.check("+ Line adds a line surface and selects it", [&] { return sel() && sel()->shape == Shape::Line && p.surfaces.size() == 1; });
    ui.act([&] { sel()->mediaId = orange; sel()->linePts.front() = {0.3f, 0.5f}; sel()->linePts.back() = {0.6f, 0.5f}; }); ui.wait(3);
    ui.check("the line shows on the stage between its ends", [&] { return isColor(ui.stagePixel(0.45f, 0.5f), 255, 128, 0, 6) && isColor(ui.stagePixel(0.45f, 0.4f), 0, 0, 0, 6); });
    ui.drag(at({0.6f, 0.5f}), at({0.7f, 0.2f}));
    ui.check("dragging a line's end moves that end", [&] { return nearf(sel()->linePts.back().x, 0.7f, 0.01) && nearf(sel()->linePts.back().y, 0.2f, 0.01) && nearf(sel()->linePts.front().x, 0.3f, 1e-6); });
    ui.check("...and its quad follows", [&] { Vec2 q[4]; lineQuad(*sel(), p.stageAspect(), q); return nearf(sel()->out[1].x, q[1].x, 1e-5) && nearf(sel()->out[1].y, q[1].y, 1e-5); });
    ui.drag(at({0.5f, 0.35f}), at({0.5f, 0.45f}));                        // the middle of the line: its move handle
    ui.check("dragging the middle moves the whole line", [&] { return nearf(sel()->linePts.front().y, 0.6f, 0.01) && nearf(sel()->linePts.back().y, 0.3f, 0.01); });
    ui.drag(at({0.3f, 0.6f}), at({0.7f, 0.3f}));                          // try to drop one end onto the other
    ui.check("a line's two ends can't be dropped onto each other", [&] { return std::hypot(sel()->linePts.front().x - sel()->linePts.back().x, sel()->linePts.front().y - sel()->linePts.back().y) > 0.003f; });

    // ---- a line with more points: double-click to add one, drag it, right-click to delete it, make it an outline
    ui.act([&] { Surface* s = sel(); s->linePts = {{0.3f, 0.5f}, {0.7f, 0.5f}}; s->lineClosed = false; s->lineWidth = 0.02f; p.syncLines(); }); ui.wait(3);
    ui.dclick(at({0.5f, 0.5f})); ui.wait(2);
    ui.check("double-clicking a line adds a point there", [&] { return sel()->linePts.size() == 3 && nearf(sel()->linePts[1].x, 0.5f, 0.01); });
    ui.drag(at({0.5f, 0.5f}), at({0.5f, 0.25f}));
    ui.check("...which can be dragged (a bend)", [&] { return nearf(sel()->linePts[1].y, 0.25f, 0.01) && nearf(sel()->linePts[0].y, 0.5f, 1e-6); });
    ui.check("...and the stage draws the bend", [&] { return isColor(ui.stagePixel(0.4f, 0.375f), 255, 128, 0, 6) && isColor(ui.stagePixel(0.5f, 0.45f), 0, 0, 0, 6); });
    ui.dclick(at({0.4f, 0.375f})); ui.wait(2);
    ui.check("another point on the first part", [&] { return sel()->linePts.size() == 4; });
    ui.click(ui.uiCenter("check:lineClosed")); ui.wait(3);
    ui.check("Outline (closed) joins the last point to the first", [&] { return sel()->lineClosed && isColor(ui.stagePixel(0.5f, 0.5f), 255, 128, 0, 6); });
    ui.rclick(at({0.5f, 0.25f})); ui.wait(2);
    ui.check("right-clicking a point deletes it", [&] { return sel()->linePts.size() == 3; });
    ui.rclick([&ui, &p] { Vec2 v = p.selected()->linePts[1]; return ui.stagePos(v.x, v.y)(); }); ui.wait(2);
    ui.check("...down to two (a straight line again, no longer an outline)", [&] { return sel()->linePts.size() == 2 && !sel()->lineClosed; });
    ui.rclick(at({0.3f, 0.5f})); ui.wait(2);
    ui.check("a line keeps at least two points", [&] { return sel()->linePts.size() == 2; });

    // ---- freeform
    ui.click(ui.uiCenter("button:+ Freeform"));
    ui.act([&] { Surface* s = sel(); s->mediaId = orange; s->out[0] = {0.3f, 0.2f}; s->out[1] = {0.7f, 0.2f}; s->out[2] = {0.7f, 0.8f}; s->out[3] = {0.3f, 0.8f};
                 s->poly = {{0.2f, 0.2f}, {0.8f, 0.2f}, {0.8f, 0.8f}, {0.2f, 0.8f}}; }); ui.wait(3);
    ui.check("+ Freeform adds a freeform surface", [&] { return sel() && sel()->shape == Shape::Freeform && p.surfaces.size() == 2; });
    ui.drag(pointPos(0), at({0.3f + 0.4f * 0.05f, 0.2f + 0.6f * 0.1f}));
    ui.check("dragging a point moves it (in the quad's own coordinates)", [&] { return nearf(sel()->poly[0].x, 0.05f, 0.02) && nearf(sel()->poly[0].y, 0.1f, 0.02) && nearf(sel()->poly[1].x, 0.8f, 1e-6); });
    ui.check("...and the stage shows the new outline", [&] { return isColor(ui.stagePixel(0.3f + 0.4f * 0.12f, 0.2f + 0.6f * 0.15f), 255, 128, 0, 6); });
    ui.drag(pointPos(1), at({0.95f, 0.1f}));
    ui.check("a point dragged outside the quad stops at the quad's edge", [&] { return nearf(sel()->poly[1].x, 1.0f, 1e-6) && nearf(sel()->poly[1].y, 0.0f, 1e-6); });
    ui.dclick([&ui, &p] { Surface* s = p.selected(); Mat3 H; squareToQuad(s->out, H); const Vec2 a = mapPoint(H, s->poly[2]), b = mapPoint(H, s->poly[3]); return ui.stagePos((a.x + b.x) / 2, (a.y + b.y) / 2)(); });
    ui.wait(2);
    ui.check("double-clicking an edge adds a point on it", [&] { const auto& q = sel()->poly; return q.size() == 5 && nearf(q[3].x, 0.5f, 0.02) && nearf(q[3].y, 0.8f, 0.02); });
    ui.rclick(pointPos(3)); ui.wait(2);
    ui.check("right-clicking a point deletes it", [&] { return sel()->poly.size() == 4; });
    for (int i = 0; i < 2; i++) { ui.rclick(pointPos(0)); ui.wait(2); }
    ui.check("an outline keeps at least three points", [&] { return sel()->poly.size() == 3; });
    ui.click(ui.uiCenter("button:Reset outline")); ui.wait(2);
    ui.check("Reset outline brings back the hexagon", [&] { return sel()->poly.size() == 6; });

    // ---- 3D object
    ui.act([&] { for (Surface& s : p.surfaces) s.visible = false; }); ui.wait(2);
    ui.click(ui.uiCenter("button:+ 3D Object")); ui.wait(3);
    ui.check("+ 3D Object adds one, with its model and view controls in the inspector", [&] { return sel() && sel()->shape == Shape::Object3D && ui.editor->uiRect("combo:Model").valid && ui.editor->uiRect("slider:rotY").valid; });
    ui.act([&] { Surface* s = sel(); s->mediaId = orange; s->out[0] = {0.3f, 0.2f}; s->out[1] = {0.7f, 0.2f}; s->out[2] = {0.7f, 0.8f}; s->out[3] = {0.3f, 0.8f}; }); ui.wait(3);
    ui.check("the model appears on the stage, with empty space around it", [&] { return isColor(ui.stagePixel(0.5f, 0.5f), 255, 128, 0, 6) && isColor(ui.stagePixel(0.31f, 0.21f), 0, 0, 0, 6); });
    ui.click(ui.uiCenter("slider:rotY", 0.85f));                          // (not the middle: the grab sits there, and clicking a grab doesn't jump it)
    ui.check("the Turn Y slider turns it (85% along = about +500 degrees)", [&] { return sel()->rotY > 400.0f && sel()->rotY < 600.0f; });
    ui.click(ui.uiCenter("combo:Model")); ui.wait(2);
    ui.click(UiTest::popupItem("##Combo_", 19)); ui.wait(3);                // the second model: Sphere
    ui.check("the Model list switches the model", [&] { return sel()->meshKind == MeshKind::Sphere; });
    ui.act([&] { sel()->meshKind = MeshKind::Cube; sel()->rotY = 30; sel()->shading = 0.6f; sel()->mediaId = MediaPool::kPatternId; }); ui.wait(2);
    ui.shot("object3d");
    ui.run();
    return finishTest();
}
