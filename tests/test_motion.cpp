// The Maya C++ port's non-Maya part (ambac/motion.hpp) gives the same table and summary as the Python
// Maya plugin: tests/golden/maya_expected.csv and maya_expected_summary.txt were written by ambac-py
// (integrations/maya/examples/arm_config.json, 24 frames at 24 fps; see tests/golden/SOURCE.md).
#include <cmath>
#include <cstdio>
#include <fstream>
#include <numbers>
#include <sstream>
#include <string>
#include <vector>

#include "ambac/motion.hpp"

static int failures = 0;
#define CHECK(c, msg) do { if (!(c)) { ++failures; std::printf("FAIL %s\n", msg); } } while (0)

static std::vector<std::vector<std::string>> read_csv(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  std::vector<std::vector<std::string>> rows;
  std::string line;
  while (std::getline(f, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    std::vector<std::string> cells;
    std::stringstream ss(line);
    std::string c;
    while (std::getline(ss, c, ',')) cells.push_back(c);
    rows.push_back(cells);
  }
  return rows;
}

static std::string slurp(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  std::stringstream ss; ss << f.rdbuf();
  std::string s = ss.str(), out;
  for (char c : s) if (c != '\r') out += c;   // git on Windows may check text files out with CRLF
  return out;
}

int main() {
  const std::string dir = AMBAC_GOLDEN_DIR;
  const auto cfg = ambac::load_motion_config(dir + "/maya_arm_config.json");
  CHECK(cfg.joints.size() == 3 && cfg.joints[0].name == "R_shoulder" && cfg.joints[1].attr == "rotateY",
        "config order and attr");
  CHECK(cfg.joints[2].brake.fuse == 1 && std::abs(cfg.td - 0.02) < 1e-15, "fuse and td");

  const double deg = std::numbers::pi / 180;
  std::vector<int> frames;
  std::vector<double> t, q;
  for (int f = 1; f <= 24; ++f) {
    frames.push_back(f);
    t.push_back((f - 1) / 24.0);
    q.push_back(10.0 * deg);
    q.push_back(std::fmin(10 + 20.0 * f, 144.0) * deg);
    q.push_back((-60 + 7.0 * f) * deg);
  }
  const auto r = ambac::check_motion(cfg, frames, t, q);
  const std::string out = "test_motion_out.csv";
  r.write_csv(out);

  const auto want = read_csv(dir + "/maya_expected.csv"), got = read_csv(out);
  CHECK(want.size() == got.size() && want.size() == 1 + 24 * 3, "row count");
  int text_same = 0;
  for (size_t i = 0; i < want.size() && i < got.size(); ++i) {
    if (want[i] == got[i]) { ++text_same; continue; }
    // numbers are printed with 6 significant digits: allow the last one to differ, layers must match
    bool ok = want[i].size() == got[i].size();
    for (size_t k = 0; ok && k < want[i].size(); ++k) {
      if (k == 2 || k == 6 || i == 0) ok = want[i][k] == got[i][k];
      else ok = std::abs(std::stod(want[i][k]) - std::stod(got[i][k])) <= 1e-5 * (1 + std::abs(std::stod(want[i][k])));
    }
    if (!ok) { ++failures; std::printf("FAIL csv row %zu differs\n", i); }
  }
  const std::string ws = slurp(dir + "/maya_expected_summary.txt");
  CHECK(r.summary() + "\n" == ws, "summary text");
  if (r.summary() + "\n" != ws) std::printf("got:\n%s\nwant:\n%s", r.summary().c_str(), ws.c_str());

  bool threw = false;
  try { ambac::load_motion_config(R"({"joints": {"j": {"lo_deg": 10, "hi_deg": 0, "torque": 1, "inertia": 1}}})"); }
  catch (const std::exception&) { threw = true; }
  CHECK(threw, "bad config throws");

  std::printf("motion: %zu csv rows, %d identical as text, %d failures\n", want.size(), text_same, failures);
  return failures ? 1 : 0;
}
