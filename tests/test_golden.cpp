// V3 (spec v0.1): the C ABI reproduces the golden vectors written by the Python reference.
// Reads tests/golden/*.json (copies of ambac-py spec/golden/), feeds the stored inputs to the C ABI and
// compares the outputs with each case's tolerance: |got - want| <= atol + rtol |want|.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <numbers>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "ambac/ambac.h"
#include "ambac/json_mini.hpp"

using namespace ambac::json;

// ---- comparison --------------------------------------------------------------------------------------
int failures = 0, checked = 0, exact = 0;  // exact: bit-identical (reported, not required: spec 1.5)

void close(const std::string& where, double got, double want, double rtol, double atol) {
  ++checked;
  if (got == want || (std::isnan(got) && std::isnan(want))) ++exact;
  bool ok = std::isinf(want) ? got == want
          : std::isnan(want) ? std::isnan(got)
          : std::abs(got - want) <= atol + rtol * std::abs(want);
  if (!ok) { ++failures; std::printf("FAIL %s: got %.17g want %.17g\n", where.c_str(), got, want); }
}

void must(int rc, const std::string& where) {
  if (rc != AMBAC_OK) { ++failures; std::printf("FAIL %s: return code %d\n", where.c_str(), rc); }
}

int skipped = 0;

void same_layer(const std::string& where, int got, const std::string& want) {
  static const char* names[] = {"control", "ligament", "fuse", "over"};
  ++checked;
  if (got < 0 || got > 3 || want != names[got]) {
    ++failures;
    std::printf("FAIL %s: layer %d, want %s\n", where.c_str(), got, want.c_str());
  } else {
    ++exact;
  }
}

ambac_brake_joint joint_from(const J& x) {
  return {x["lo"].num(), x["hi"].num(), x["tau_pos"].num(), x["tau_neg"].num(), x["stroke"].num(),
          x["fuse"].b ? 1 : 0, x["wn"].t == J::Null ? INFINITY : x["wn"].num()};
}

// ---- evaluate a case from its stored inputs ----------------------------------------------------------
void run_case(const J& c) {
  const std::string id = c["id"].s, f = c["func"].s;
  const J& in = c["in"];
  const double rtol = c["rtol"].num(), atol = c["atol"].num();
  if (f == "limits.omega_c") {
    double r = 0; must(ambac_omega_c(in["I"].num(), in["tau"].num(), in["s"].num(), 1.0, &r), id);
    close(id, r, c["out"]["value"].num(), rtol, atol);
  } else if (f == "limits.theta_m") {
    double r = 0;
    must(ambac_theta_m(in["w"].num(), in["I"].num(), in["tau"].num(), in["td"].num(), 1.0, &r), id);
    close(id, r, c["out"]["value"].num(), rtol, atol);
  } else if (f == "limits.stop_reserve") {
    double r = 0;
    must(ambac_stop_reserve(in["w"].num(), in["distance"].num(), in["I"].num(), in["tau"].num(),
                            in["td"].num(), 1.0, &r), id);
    close(id, r, c["out"]["value"].num(), rtol, atol);
  } else if (f == "braking.distance_to_end") {
    auto q = in["q"].vec(), v = in["v"].vec(), lo = in["lo"].vec(), hi = in["hi"].vec();
    std::vector<double> r(q.size());
    must(ambac_distance_to_end(static_cast<int>(q.size()), q.data(), v.data(), lo.data(), hi.data(), r.data()), id);
    auto want = c["out"]["value"].vec();
    for (size_t k = 0; k < r.size(); ++k) close(id + "[" + std::to_string(k) + "]", r[k], want[k], rtol, atol);
  } else if (f == "braking.braking_angle") {
    auto w = in["w"].vec(), I = in["I"].vec(), tau = in["tau"].vec(), wn = in["wn"].vec();
    std::vector<double> r(w.size());
    must(ambac_braking_angle(static_cast<int>(w.size()), w.data(), I.data(), tau.data(), in["td"].num(),
                             wn.data(), r.data()), id);
    auto want = c["out"]["value"].vec();
    for (size_t k = 0; k < r.size(); ++k) close(id + "[" + std::to_string(k) + "]", r[k], want[k], rtol, atol);
  } else if (f == "braking.l1_assess") {
    std::vector<ambac_brake_joint> js;
    for (const auto& x : in["joints"].a) js.push_back(joint_from(x));
    const int n = static_cast<int>(js.size());
    auto q = in["q"].vec(), v = in["v"].vec(), h = in["h"].vec();
    std::vector<double> I(n), dist(n), th(n), res(n), ve(n), cap(n);
    for (int i = 0; i < n; ++i) I[i] = in["M"].a[i].a[i].num();     // effective inertia = diag(M)
    std::vector<int> layer(n);
    must(ambac_l1_assess(n, js.data(), q.data(), v.data(), I.data(), h.data(), in["td"].num(), dist.data(),
                         th.data(), res.data(), ve.data(), cap.data(), layer.data()), id);
    const J& o = c["out"];
    for (int i = 0; i < n; ++i) {
      const std::string w = id + "[" + std::to_string(i) + "]";
      close(w + ".dist", dist[i], o["dist"].a[i].num(), rtol, atol);
      close(w + ".theta_m", th[i], o["theta_m"].a[i].num(), rtol, atol);
      close(w + ".reserve", res[i], o["reserve"].a[i].num(), rtol, atol);
      close(w + ".v_entry", ve[i], o["v_entry"].a[i].num(), rtol, atol);
      close(w + ".cap", cap[i], o["cap"].a[i].num(), rtol, atol);
      same_layer(w, layer[i], o["layer"].a[i].s);
    }
  } else if (f == "motion_check.check_motion") {
    const double deg = std::numbers::pi / 180.0 * 1.0, ms = 1e-3 * 1.0;
    const J& cfg = in["config"];
    std::vector<ambac_brake_joint> js;
    std::vector<double> I;
    for (const auto& name : cfg["joints"].keys) {
      const J& x = cfg["joints"][name];
      auto opt = [&](const char* k, double d) { return x.o.count(k) ? x[k].num() : d; };
      const double tq = opt("torque", 0.0);
      ambac_brake_joint b{x["lo_deg"].num() * deg, x["hi_deg"].num() * deg, opt("torque_pos", tq),
                          opt("torque_neg", tq), opt("stroke_deg", 20.0) * deg,
                          x.o.count("fuse") && x["fuse"].b ? 1 : 0,
                          x.o.count("wn") && x["wn"].t != J::Null ? x["wn"].num() : INFINITY};
      js.push_back(b);
      I.push_back(x["inertia"].num());
    }
    const double td = (cfg.o.count("td_ms") ? cfg["td_ms"].num() : 0.0) * ms;
    auto t = in["t"].vec();
    std::vector<double> q;
    for (const auto& row : in["q"].a) for (const auto& x : row.a) q.push_back(x.num());
    const int nj = static_cast<int>(js.size()), nf = static_cast<int>(t.size());
    std::vector<double> v(nf * nj), res(nf * nj);
    std::vector<int> layer(nf * nj);
    must(ambac_motion_check(nj, nf, js.data(), I.data(), td, t.data(), q.data(), v.data(), res.data(),
                            layer.data()), id);
    const J& o = c["out"];
    for (int k = 0; k < nf; ++k)
      for (int i = 0; i < nj; ++i) {
        const std::string w = id + "[" + std::to_string(k) + "][" + std::to_string(i) + "]";
        close(w + ".v", v[k * nj + i], o["v"].a[k].a[i].num(), rtol, atol);
        close(w + ".reserve", res[k * nj + i], o["reserve"].a[k].a[i].num(), rtol, atol);
        same_layer(w, layer[k * nj + i], o["layer"].a[k].a[i].s);
      }
  } else {
    ++skipped;  // not in the C ABI yet (e.g. L2, look-ahead, the dummy engine)
  }
}

int main() {
  const std::string dir = AMBAC_GOLDEN_DIR;
  for (const char* g : {"limits", "braking_scalar", "arm3", "motion"}) {
    J doc = load(dir + "/" + g + ".json");
    if (doc["spec"].s != "0.1") { std::printf("FAIL %s: spec %s\n", g, doc["spec"].s.c_str()); return 1; }
    for (const auto& c : doc["cases"].a) run_case(c);
  }
  // spec 1.3: NaN / inf inputs are refused
  double r = 0;
  int rc = ambac_theta_m(NAN, 1.0, 1.0, 0.0, 1.0, &r);
  if (rc != AMBAC_ERR_NUMERIC) { ++failures; std::printf("FAIL theta_m(NaN): %d\n", rc); }
  double q[1] = {INFINITY}, v[1] = {0}, lo[1] = {-1}, hi[1] = {1}, out[1];
  rc = ambac_distance_to_end(1, q, v, lo, hi, out);
  if (rc != AMBAC_ERR_NUMERIC) { ++failures; std::printf("FAIL distance_to_end(inf): %d\n", rc); }
  ambac_brake_joint bad{1.0, -1.0, 5.0, 5.0, 0.3, 0, INFINITY};          // lo > hi
  double qq = 0, vv = 1, II = 0.1;
  int lay = -1;
  rc = ambac_l1_assess(1, &bad, &qq, &vv, &II, nullptr, 0.0, nullptr, nullptr, nullptr, nullptr, nullptr, &lay);
  if (rc != AMBAC_ERR_ARG) { ++failures; std::printf("FAIL l1_assess(lo > hi): %d\n", rc); }
  std::printf("golden: %d values checked, %d bit-identical, %d failures, %d cases not in the C ABI yet\n",
              checked, exact, failures, skipped);
  return failures ? 1 : 0;
}
