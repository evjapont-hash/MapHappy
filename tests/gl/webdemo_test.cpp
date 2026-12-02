// The demo show (web/tests/demo-show) must open in the desktop app without problems, so a show can be edited there and
// played on the web; and so must the show the website publishes (web/show). Also: songs are found through relative paths.
#include "GlTestSupport.h"
#include "ProjectIO.h"
#include "PathUtil.h"
#include <nlohmann/json.hpp>
using json = nlohmann::json;

int main() {
    GlContext gl; if (!gl.ok) return skipTest("no OpenGL 3.3 context available");
    const std::string file = std::string(MAPHAPPY_SOURCE_DIR) + "/web/tests/demo-show/show.maphappy";
    Project p; LoadReport rep;
    const bool ok = loadProjectFromFile(p, file, rep);
    for (auto& w : rep.warnings) std::printf("  load warning: %s\n", w.c_str());
    if (!rep.error.empty()) std::printf("  load error: %s\n", rep.error.c_str());
    expect("the web demo show opens in the desktop app without warnings", ok && rep.warnings.empty());
    expect("...with its cube, backdrop and title", p.surfaces.size() == 3 && p.surfaces[0].shape == Shape::Object3D && p.surfaces[0].name == "Cube");
    expect("...its generators", p.media.items.size() == 4 && p.media.find(3) && p.media.find(3)->generator() && p.media.find(3)->generator()->settings.type == GenType::Lines);
    expect("...its song, found next to the project", p.audioAssets.size() == 1 && rep.audioToLoad.size() == 1);
    expect("...its timeline and presets", p.timeline.tracks.size() == 7 && p.presets[0].used && p.presets[9].used && p.presets[9].name == "Dark");
    Project q; LoadReport rep2;
    expect("saving it from the desktop app keeps everything (it loads back identically)", loadProjectFromJson(q, projectToJson(p, file), pathToUtf8(pathFromUtf8(file).parent_path()), rep2) && projectToJson(q, file) == projectToJson(p, file));
    { std::string text; readTextFile(file, text);                     // the web editor's workspaces aren't used here, but they are kept
      json j = json::parse(text);
      j["workspaces"] = json::array({{{"id", 1}, {"name", "Chorus"}, {"tracks", json::array({"surface/1/opacity"})}}});
      Project w; LoadReport rw;
      const bool loaded = loadProjectFromJson(w, j.dump(), pathToUtf8(pathFromUtf8(file).parent_path()), rw);
      const json saved = json::parse(projectToJson(w, file));
      expect("a show's timeline workspaces survive being opened and saved in the desktop app", loaded && saved.contains("workspaces") && saved["workspaces"] == j["workspaces"]); }
    { const std::string pub = std::string(MAPHAPPY_SOURCE_DIR) + "/web/show/show.maphappy";      // the published show (whatever it is now)
      Project w; LoadReport rw;
      const bool loaded = loadProjectFromFile(w, pub, rw);
      for (auto& m : rw.warnings) std::printf("  published show warning: %s\n", m.c_str());
      bool media = true;
      for (auto& m : w.media.items) if (m->missing) { media = false; std::printf("  missing: %s\n", m->path.c_str()); }
      expect("the published show opens in the desktop app without warnings, every video and song found", loaded && rw.warnings.empty() && media && w.audioAssets.size() == rw.audioToLoad.size()); }
    return finishTest();
}
