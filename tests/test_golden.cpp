// V3 (spec v0.1): the C ABI reproduces the golden vectors written by the Python reference.
// Reads tests/golden/*.json (copies of ambac-py spec/golden/), feeds the stored inputs to the C ABI and
// compares the outputs with each case's tolerance: |got - want| <= atol + rtol |want|.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "ambac/ambac.h"

// ---- a minimal JSON reader (enough for the golden files; tests only) ---------------------------------
struct J {
  enum T { Null, Bool, Num, Str, Arr, Obj } t = Null;
  bool b = false;
  double n = 0;
  std::string s;
  std::vector<J> a;
  std::map<std::string, J> o;
  const J& operator[](const std::string& k) const {
    auto it = o.find(k);
    if (it == o.end()) { std::fprintf(stderr, "missing key %s\n", k.c_str()); std::exit(2); }
    return it->second;
  }
  double num() const {  // "inf", "-inf", "nan" are written as strings
    if (t == Num) return n;
    if (t == Str && s == "inf") return INFINITY;
    if (t == Str && s == "-inf") return -INFINITY;
    if (t == Str && s == "nan") return NAN;
    std::fprintf(stderr, "not a number\n");
    std::exit(2);
  }
  std::vector<double> vec() const {
    std::vector<double> v;
    for (const auto& x : a) v.push_back(x.num());
    return v;
  }
};

struct Parser {
  const std::string& src;
  size_t i = 0;
  void ws() { while (i < src.size() && std::isspace(static_cast<unsigned char>(src[i]))) ++i; }
  J value() {
    ws();
    J j;
    char c = src[i];
    if (c == '{') {
      j.t = J::Obj; ++i; ws();
      if (src[i] == '}') { ++i; return j; }
      for (;;) {
        ws(); std::string k = str(); ws(); ++i;  // ':'
        j.o[k] = value(); ws();
        if (src[i++] == '}') break;
      }
    } else if (c == '[') {
      j.t = J::Arr; ++i; ws();
      if (src[i] == ']') { ++i; return j; }
      for (;;) { j.a.push_back(value()); ws(); if (src[i++] == ']') break; }
    } else if (c == '"') {
      j.t = J::Str; j.s = str();
    } else if (src.compare(i, 4, "true") == 0) { j.t = J::Bool; j.b = true; i += 4; }
    else if (src.compare(i, 5, "false") == 0) { j.t = J::Bool; i += 5; }
    else if (src.compare(i, 4, "null") == 0) { i += 4; }
    else {
      char* end = nullptr;
      j.t = J::Num; j.n = std::strtod(src.c_str() + i, &end);  // correctly rounded on glibc / MSVC / libc++
      i = static_cast<size_t>(end - src.c_str());
    }
    return j;
  }
  std::string str() {
    std::string out; ++i;
    while (src[i] != '"') { if (src[i] == '\\') ++i; out += src[i++]; }
    ++i;
    return out;
  }
};

J load(const std::string& path) {
  std::ifstream f(path, std::ios::binary);
  if (!f) { std::fprintf(stderr, "cannot open %s\n", path.c_str()); std::exit(2); }
  std::stringstream ss; ss << f.rdbuf();
  std::string s = ss.str();
  Parser p{s};
  return p.value();
}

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
  } else {
    ++failures;
    std::printf("FAIL %s: func %s not in the C ABI yet\n", id.c_str(), f.c_str());
  }
}

int main() {
  const std::string dir = AMBAC_GOLDEN_DIR;
  for (const char* g : {"limits", "braking_scalar"}) {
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
  std::printf("golden: %d values checked, %d bit-identical, %d failures\n", checked, exact, failures);
  return failures ? 1 : 0;
}
