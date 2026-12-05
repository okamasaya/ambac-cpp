/* ambac core: C ABI.
 *
 * Every platform binding (Python/nanobind, MuJoCo plugin, ROS2 node,
 * Unity C# P/Invoke, UE5) uses only the functions declared here.
 * Units are SI (m, kg, s, rad, N m).
 */
#ifndef AMBAC_AMBAC_H
#define AMBAC_AMBAC_H

#ifdef __cplusplus
extern "C" {
#endif

#if defined(_WIN32)
#  ifdef AMBAC_BUILDING_DLL
#    define AMBAC_API __declspec(dllexport)
#  else
#    define AMBAC_API __declspec(dllimport)
#  endif
#else
#  define AMBAC_API __attribute__((visibility("default")))
#endif

/* Return codes */
#define AMBAC_OK 0
#define AMBAC_ERR_ARG -1        /* invalid argument (null, non-positive limit) */
#define AMBAC_ERR_NOT_FOUND -2  /* unknown joint */
#define AMBAC_ERR_DUPLICATE -3  /* joint registered twice */
#define AMBAC_ERR_NUMERIC -4    /* NaN or infinite input (spec 1.3) */

AMBAC_API const char* ambac_version(void);

/* Limit list (counterpart of the Python LimitList). Opaque handle. */
typedef struct ambac_limits ambac_limits;

AMBAC_API ambac_limits* ambac_limits_create(void);
AMBAC_API void ambac_limits_destroy(ambac_limits* lim);
AMBAC_API int ambac_limits_add(ambac_limits* lim, const char* joint,
                               double torque_max, double speed_max);
AMBAC_API int ambac_limits_count(const ambac_limits* lim);
/* Smallest remaining fraction of the joint's limits:
 * 1 = idle, 0 = at a limit, < 0 = beyond. */
AMBAC_API int ambac_limits_margin(const ambac_limits* lim, const char* joint,
                                  double torque, double speed, double* margin_out);

/* Stopping reserve (spec v0.1, same arithmetic as ambac_py.limits; checked against spec/golden/limits.json).
 * I: effective inertia [kg m^2], tau: torque limit [N m], s / distance: angle left [rad],
 * w: speed [rad/s], td: delay [s], kb: fraction of tau used for braking (1 = all). */
AMBAC_API int ambac_omega_c(double I, double tau, double s, double kb, double* out);
AMBAC_API int ambac_theta_m(double w, double I, double tau, double td, double kb, double* out);
AMBAC_API int ambac_stop_reserve(double w, double distance, double I, double tau, double td, double kb,
                                 double* out);

/* Per-joint arrays of length n, caller-allocated (ambac_py.braking; spec/golden/braking_scalar.json). */
AMBAC_API int ambac_distance_to_end(int n, const double* q, const double* v, const double* lo,
                                    const double* hi, double* out);
/* wn may be NULL (ideal servo); an entry of wn may be +inf (that joint ideal). */
AMBAC_API int ambac_braking_angle(int n, const double* w, const double* I, const double* tau, double td,
                                  const double* wn, double* out);

#ifdef __cplusplus
}
#endif
#endif /* AMBAC_AMBAC_H */
