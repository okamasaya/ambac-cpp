#include "ambac/motion.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <numbers>
#include <stdexcept>

#include "ambac/json_mini.hpp"

namespace ambac {

namespace {
constexpr double kDeg = std::numbers::pi / 180.0 * 1.0;   // same as ambac_py.units.deg
constexpr double kMs = 1e-3 * 1.0;

std::string g6(double x) {   // Python f"{x:.6g}"
  char buf[64];
  std::snprintf(buf, sizeof buf, "%.6g", x);
  return buf;
}
}  // namespace

const char* layer_name(int layer) {
  static const char* n[] = {"control", "ligament", "fuse", "over"};
  return layer >= 0 && layer <= 3 ? n[layer] : "?";
}

MotionConfig load_motion_config(const std::string& src) {
  using json::J;
  const size_t first = src.find_first_not_of(" \t\r\n");
  const J cfg = (first != std::string::npos && src[first] == '{') ? json::parse(src) : json::load(src);
  MotionConfig out;
  out.td = (cfg.o.count("td_ms") ? cfg["td_ms"].num() : 0.0) * kMs;
  const J& joints = cfg["joints"];
  for (const auto& name : joints.keys) {
    const J& x = joints[name];
    auto opt = [&](const char* k, double d) { return x.o.count(k) ? x[k].num() : d; };
    MotionJoint j;
    j.name = name;
    if (x.o.count("attr")) j.attr = x["attr"].s;
    const double tq = opt("torque", 0.0);
    j.brake = {x["lo_deg"].num() * kDeg, x["hi_deg"].num() * kDeg, opt("torque_pos", tq), opt("torque_neg", tq),
               opt("stroke_deg", 20.0) * kDeg, x.o.count("fuse") && x["fuse"].b ? 1 : 0,
               x.o.count("wn") && x["wn"].t != J::Null ? x["wn"].num() : INFINITY};
    j.inertia = x["inertia"].num();
    if (!(j.brake.lo < j.brake.hi)) throw std::runtime_error("joint " + name + ": needs lo_deg < hi_deg");
    if (!(j.brake.tau_pos > 0) || !(j.brake.tau_neg > 0)) throw std::runtime_error("joint " + name + ": torque must be > 0");
    if (!(j.inertia > 0)) throw std::runtime_error("joint " + name + ": inertia must be > 0");
    out.joints.push_back(j);
  }
  if (out.joints.empty()) throw std::runtime_error("the config has no joints");
  return out;
}

MotionResult check_motion(const MotionConfig& cfg, const std::vector<int>& frames, const std::vector<double>& t,
                          const std::vector<double>& q) {
  const int nj = static_cast<int>(cfg.joints.size()), nf = static_cast<int>(t.size());
  if (nf < 2 || static_cast<int>(frames.size()) != nf || static_cast<int>(q.size()) != nf * nj)
    throw std::runtime_error("need at least 2 frames and q of size frames x joints");
  MotionResult r;
  std::vector<ambac_brake_joint> b;
  std::vector<double> I;
  for (const auto& j : cfg.joints) { r.names.push_back(j.name); b.push_back(j.brake); I.push_back(j.inertia); }
  r.frames = frames; r.t = t; r.q = q;
  r.v.resize(nf * nj); r.reserve.resize(nf * nj); r.layer.resize(nf * nj);
  const int rc = ambac_motion_check(nj, nf, b.data(), I.data(), cfg.td, t.data(), q.data(), r.v.data(),
                                    r.reserve.data(), r.layer.data());
  if (rc == AMBAC_ERR_NUMERIC) throw std::runtime_error("the motion contains NaN or inf");
  if (rc != AMBAC_OK) throw std::runtime_error("ambac_motion_check refused the input (code " + std::to_string(rc) + ")");
  return r;
}

std::vector<MotionResult::Worst> MotionResult::worst() const {
  const int nj = static_cast<int>(names.size()), nf = static_cast<int>(t.size());
  std::vector<Worst> out;
  for (int k = 0; k < nj; ++k) {
    int lay = 0, imin = 0;
    for (int i = 0; i < nf; ++i) {
      lay = std::max(lay, layer[i * nj + k]);
      if (reserve[i * nj + k] < reserve[imin * nj + k]) imin = i;   // first smallest, like numpy argmin
    }
    out.push_back({lay, reserve[imin * nj + k], frames[imin]});
  }
  return out;
}

std::string MotionResult::summary() const {
  std::string s = "joint: worst layer, smallest reserve [deg] at frame";
  const auto w = worst();
  for (size_t k = 0; k < names.size(); ++k) {
    char buf[64];
    std::snprintf(buf, sizeof buf, "%.1f", w[k].reserve / kDeg);
    s += "\n  " + names[k] + ": " + layer_name(w[k].layer) + ", " + buf + " at " + std::to_string(w[k].frame);
  }
  return s;
}

void MotionResult::write_csv(const std::string& path) const {
  std::ofstream f(path, std::ios::binary);
  if (!f) throw std::runtime_error("cannot write " + path);
  f << "frame,t_s,joint,angle_deg,speed_deg_s,reserve_deg,layer\r\n";   // Python csv uses \r\n
  const size_t nj = names.size();
  for (size_t i = 0; i < t.size(); ++i)
    for (size_t k = 0; k < nj; ++k)
      f << frames[i] << ',' << g6(t[i]) << ',' << names[k] << ',' << g6(q[i * nj + k] / kDeg) << ','
        << g6(v[i * nj + k] / kDeg) << ',' << g6(reserve[i * nj + k] / kDeg) << ',' << layer_name(layer[i * nj + k])
        << "\r\n";
}

}  // namespace ambac
