// Stopping reserve and braking angle (spec v0.1). Same order of operations as the Python reference
// (ambac_py.limits / ambac_py.braking) so that the results agree to the last bit or within 1e-15.
#include <cmath>
#include <numbers>

#include "ambac/ambac.h"

namespace {

bool is_fin(double x) { return std::isfinite(x); }

double theta_m(double w, double I, double tau, double td, double kb) {
  return w * td + I * w * w / (2 * kb * tau);
}

}  // namespace

extern "C" {

int ambac_omega_c(double I, double tau, double s, double kb, double* out) {
  if (!out) return AMBAC_ERR_ARG;
  if (!is_fin(I) || !is_fin(tau) || !is_fin(s) || !is_fin(kb)) return AMBAC_ERR_NUMERIC;
  if (!(I > 0) || !(tau > 0) || !(kb > 0)) return AMBAC_ERR_ARG;
  *out = std::sqrt(2 * kb * tau * s / I);
  return AMBAC_OK;
}

int ambac_theta_m(double w, double I, double tau, double td, double kb, double* out) {
  if (!out) return AMBAC_ERR_ARG;
  if (!is_fin(w) || !is_fin(I) || !is_fin(tau) || !is_fin(td) || !is_fin(kb)) return AMBAC_ERR_NUMERIC;
  if (!(tau > 0) || !(kb > 0)) return AMBAC_ERR_ARG;
  *out = theta_m(w, I, tau, td, kb);
  return AMBAC_OK;
}

int ambac_stop_reserve(double w, double distance, double I, double tau, double td, double kb, double* out) {
  if (!out) return AMBAC_ERR_ARG;
  if (!is_fin(distance)) return AMBAC_ERR_NUMERIC;
  double th = 0;
  int rc = ambac_theta_m(w, I, tau, td, kb, &th);
  if (rc != AMBAC_OK) return rc;
  *out = distance - th;
  return AMBAC_OK;
}

int ambac_distance_to_end(int n, const double* q, const double* v, const double* lo, const double* hi,
                          double* out) {
  if (n < 0 || (n > 0 && (!q || !v || !lo || !hi || !out))) return AMBAC_ERR_ARG;
  for (int i = 0; i < n; ++i)
    if (!is_fin(q[i]) || !is_fin(v[i]) || !is_fin(lo[i]) || !is_fin(hi[i])) return AMBAC_ERR_NUMERIC;
  for (int i = 0; i < n; ++i) out[i] = v[i] >= 0 ? hi[i] - q[i] : q[i] - lo[i];
  return AMBAC_OK;
}

int ambac_braking_angle(int n, const double* w, const double* I, const double* tau, double td, const double* wn,
                        double* out) {
  if (n < 0 || (n > 0 && (!w || !I || !tau || !out))) return AMBAC_ERR_ARG;
  if (!is_fin(td)) return AMBAC_ERR_NUMERIC;
  for (int i = 0; i < n; ++i) {
    if (!is_fin(w[i]) || !is_fin(I[i]) || !is_fin(tau[i])) return AMBAC_ERR_NUMERIC;
    if (wn && (std::isnan(wn[i]) || wn[i] == -INFINITY)) return AMBAC_ERR_NUMERIC;   // +inf allowed
    if (!(tau[i] > 0) || (wn && !(wn[i] > 0))) return AMBAC_ERR_ARG;
  }
  for (int i = 0; i < n; ++i) {
    const double a = std::abs(w[i]);
    double full = I[i] * a * a / (2 * tau[i]);
    if (wn) full = std::fmax(full, a / (std::numbers::e * wn[i]));
    out[i] = a * td + full;
  }
  return AMBAC_OK;
}

}  // extern "C"
