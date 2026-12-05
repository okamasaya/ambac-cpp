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

#if defined(AMBAC_STATIC)
#  define AMBAC_API
#elif defined(_WIN32)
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

/* ---- L1: judge each joint on its own (ambac_py.braking.l1_assess; spec/golden/arm3.json) ---------------- */

/* Layers, in order of severity. */
#define AMBAC_LAYER_CONTROL 0   /* the servo stops it inside the range */
#define AMBAC_LAYER_LIGAMENT 1  /* the end stop beyond the range absorbs it */
#define AMBAC_LAYER_FUSE 2      /* a replaceable part slips */
#define AMBAC_LAYER_OVER 3      /* it reaches the hard end */

typedef struct ambac_brake_joint {
  double lo, hi;       /* range ends [rad], lo < hi */
  double tau_pos;      /* torque limit in the + direction [N m], > 0 */
  double tau_neg;      /* torque limit in the - direction [N m], > 0 */
  double stroke;       /* end stop length beyond the range end [rad], > 0 (Python default: 20 deg) */
  int fuse;            /* 1: replaceable part that may slip */
  double wn;           /* servo bandwidth [rad/s]; +inf (INFINITY) = ideal servo (Python: None) */
} ambac_brake_joint;

/* n joints. q, v, I (effective inertia) required; h (bias torques) may be NULL (= 0).
 * Each output array (length n) may be NULL if not wanted; layer gets AMBAC_LAYER_*. */
AMBAC_API int ambac_l1_assess(int n, const ambac_brake_joint* joints, const double* q, const double* v,
                              const double* I, const double* h, double td, double* dist, double* theta_m,
                              double* reserve, double* v_entry, double* cap, int* layer);

/* Motion check (ambac_py.motion_check; spec/golden/motion.json): n_frames >= 2 increasing times t,
 * angles q (n_frames x n_joints, row-major). Speeds by the spec's 3-point difference, then L1 per frame
 * (no bias torques). Outputs (n_frames x n_joints, row-major) may be NULL: v, reserve, layer. */
AMBAC_API int ambac_motion_check(int n_joints, int n_frames, const ambac_brake_joint* joints, const double* I,
                                 double td, const double* t, const double* q, double* v, double* reserve,
                                 int* layer);

#ifdef __cplusplus
}
#endif
#endif /* AMBAC_AMBAC_H */
