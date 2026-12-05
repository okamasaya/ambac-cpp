// L1 assessment and the motion check (spec v0.1). Same arithmetic as ambac_py.braking.l1_assess and
// ambac_py.motion_check (checked against spec/golden/arm3.json and motion.json within the tolerances).
#include <algorithm>
#include <cmath>
#include <numbers>
#include <vector>

#include "ambac/ambac.h"

namespace {

bool fin(double x) { return std::isfinite(x); }

int check_joint(const ambac_brake_joint& j) {
  if (!fin(j.lo) || !fin(j.hi) || !fin(j.tau_pos) || !fin(j.tau_neg) || !fin(j.stroke)) return AMBAC_ERR_NUMERIC;
  if (std::isnan(j.wn)) return AMBAC_ERR_NUMERIC;
  if (!(j.lo < j.hi) || !(j.tau_pos > 0) || !(j.tau_neg > 0) || !(j.stroke > 0) || !(j.wn > 0)) return AMBAC_ERR_ARG;
  return AMBAC_OK;
}

int l1_one(const ambac_brake_joint& j, double q, double v, double I, double h, double td, double* dist_o,
           double* th_o, double* res_o, double* ve_o, double* cap_o, int* layer_o) {
  const double w = std::abs(v);
  const double dist = v >= 0 ? j.hi - q : q - j.lo;
  const double tb = std::max(v >= 0 ? j.tau_neg + h : j.tau_pos - h, 1e-9);        // brake_torque
  double full = I * w * w / (2 * tb);                                               // braking_angle
  full = std::fmax(full, w / (std::numbers::e * j.wn));
  const double th = w * td + full;
  const double res = dist - th;
  const double d2 = dist - w * td;
  const double ve2 = d2 <= 0 ? w * w : w * w - 2 * tb / I * std::max(d2, 0.0);
  const double ve = res >= 0 ? 0.0 : std::sqrt(std::max(ve2, 0.0));
  const double cap = 2 * std::sqrt(2 * 1.0 * tb * j.stroke / I);                  // 2 omega_c
  int layer;
  if (res >= 0) layer = AMBAC_LAYER_CONTROL;
  else if (ve <= cap) layer = j.fuse ? AMBAC_LAYER_FUSE : AMBAC_LAYER_LIGAMENT;
  else layer = AMBAC_LAYER_OVER;
  if (dist_o) *dist_o = dist;
  if (th_o) *th_o = th;
  if (res_o) *res_o = res;
  if (ve_o) *ve_o = ve;
  if (cap_o) *cap_o = cap;
  if (layer_o) *layer_o = layer;
  return AMBAC_OK;
}

}  // namespace

extern "C" {

int ambac_l1_assess(int n, const ambac_brake_joint* joints, const double* q, const double* v, const double* I,
                    const double* h, double td, double* dist, double* theta_m, double* reserve, double* v_entry,
                    double* cap, int* layer) {
  if (n < 0 || (n > 0 && (!joints || !q || !v || !I))) return AMBAC_ERR_ARG;
  if (!fin(td)) return AMBAC_ERR_NUMERIC;
  for (int i = 0; i < n; ++i) {
    if (int rc = check_joint(joints[i]); rc != AMBAC_OK) return rc;
    if (!fin(q[i]) || !fin(v[i]) || !fin(I[i]) || (h && !fin(h[i]))) return AMBAC_ERR_NUMERIC;
    if (!(I[i] > 0)) return AMBAC_ERR_ARG;
  }
  auto at = [](double* p, int i) { return p ? p + i : nullptr; };
  for (int i = 0; i < n; ++i)
    l1_one(joints[i], q[i], v[i], I[i], h ? h[i] : 0.0, td, at(dist, i), at(theta_m, i), at(reserve, i),
           at(v_entry, i), at(cap, i), layer ? layer + i : nullptr);
  return AMBAC_OK;
}

int ambac_motion_check(int n_joints, int n_frames, const ambac_brake_joint* joints, const double* I, double td,
                       const double* t, const double* q, double* v, double* reserve, int* layer) {
  if (n_joints < 1 || n_frames < 2 || !joints || !I || !t || !q) return AMBAC_ERR_ARG;
  const int nj = n_joints, nf = n_frames;
  for (int k = 0; k < nf; ++k) {
    if (!fin(t[k])) return AMBAC_ERR_NUMERIC;
    if (k > 0 && !(t[k] > t[k - 1])) return AMBAC_ERR_ARG;
  }
  for (int i = 0; i < nf * nj; ++i)
    if (!fin(q[i])) return AMBAC_ERR_NUMERIC;
  // speeds: spec 3-point difference for uneven spacing (ambac_py.motion_check.speeds), one-sided at the ends
  std::vector<double> vel(static_cast<size_t>(nf) * nj);
  auto Q = [&](int k, int j) { return q[k * nj + j]; };
  for (int j = 0; j < nj; ++j) {
    vel[j] = (Q(1, j) - Q(0, j)) / (t[1] - t[0]);
    vel[(nf - 1) * nj + j] = (Q(nf - 1, j) - Q(nf - 2, j)) / (t[nf - 1] - t[nf - 2]);
    for (int k = 1; k < nf - 1; ++k) {
      const double h1 = t[k] - t[k - 1], h2 = t[k + 1] - t[k];
      // differences of q, so that a still joint gets exactly 0 (F193)
      vel[k * nj + j] = (h1 * h1 * (Q(k + 1, j) - Q(k, j)) + h2 * h2 * (Q(k, j) - Q(k - 1, j))) / (h1 * h2 * (h1 + h2));
    }
  }
  for (int k = 0; k < nf; ++k) {
    const int rc = ambac_l1_assess(nj, joints, q + k * nj, vel.data() + k * nj, I, nullptr, td, nullptr, nullptr,
                                   reserve ? reserve + k * nj : nullptr, nullptr, nullptr,
                                   layer ? layer + k * nj : nullptr);
    if (rc != AMBAC_OK) return rc;
  }
  if (v) std::copy(vel.begin(), vel.end(), v);
  return AMBAC_OK;
}

}  // extern "C"
