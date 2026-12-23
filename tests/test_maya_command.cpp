// The Maya plugin source itself, compiled against tests/fake_maya.hpp: loading, flags, colours, CSV, summary.
// Real Maya is still needed for the final check (plan C3).
#include <cstdio>
#include <fstream>
#include <sstream>

#include "../maya/ambac_check_cpp.cpp"

static int failures = 0;
#define CHECK(c, msg) do { if (!(c)) { ++failures; std::printf("FAIL %s\n", msg); } } while (0)

static MStatus run(const MArgList& args) {
  fake::errors.clear(); fake::info.clear(); fake::result.clear();
  std::unique_ptr<MPxCommand> c(static_cast<MPxCommand*>(fake::commands.at("ambacCheckCpp").make()));
  return c->doIt(args);
}

static std::vector<std::string> lines(const std::string& path) {
  std::ifstream f(path);
  std::vector<std::string> out;
  for (std::string l; std::getline(f, l);) out.push_back(l);
  return out;
}

int main() {
  const std::string dir = AMBAC_GOLDEN_DIR, cfg = dir + "/maya_arm_config.json", csv = "test_maya_command_out.csv";
  MObject obj;
  CHECK(initializePlugin(obj) == MS::kSuccess, "load");
  for (const auto& e : fake::errors) std::printf("  %s\n", e.c_str());
  CHECK(fake::errors.empty(), "every flag is registered");

  CHECK(run({"-config", cfg}) == MS::kSuccess, "check the playback range");
  std::string want;
  for (const auto& l : lines(dir + "/maya_expected_summary.txt")) want += (want.empty() ? "" : "\n") + l;
  std::string got = fake::result;
  std::erase(want, '\r');
  while (!got.empty() && got.back() == '\n') got.pop_back();
  CHECK(got == want, "same summary as the Python plugin");
  CHECK(fake::ints["R_shoulder.overrideColor"] == 14 && fake::ints["R_elbow.overrideColor"] == 17 &&
        fake::ints["R_wrist.overrideColor"] == 21, "colours");

  for (const char* end : {"-end", "-endFrame"}) {          // both names give frames 3 to 10
    std::remove(csv.c_str());
    CHECK(run({"-config", cfg, "-start", "3", end, "10", "-csv", csv}) == MS::kSuccess, end);
    const auto rows = lines(csv);
    CHECK(rows.size() == 1 + 8 * 3 && rows[1].starts_with("3,") && rows.back().starts_with("10,"), "frames 3 to 10");
  }
  CHECK(run({"-config", cfg, "-clear"}) == MS::kSuccess && fake::ints["R_elbow.overrideEnabled"] == 0, "clear");
  CHECK(run({}) == MS::kFailure && !fake::errors.empty(), "no config is an error");
  CHECK(uninitializePlugin(obj) == MS::kSuccess && fake::commands.empty(), "unload");
  std::printf(failures ? "%d failure(s)\n" : "maya command: OK\n", failures);
  return failures != 0;
}
