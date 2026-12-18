#ifndef INEQUATIONS_SOLVER_H
#define INEQUATIONS_SOLVER_H

#include <poincare/context.h>
#include <stdint.h>

namespace Inequations {

enum class Operator : uint8_t {
  Less = 0,         // <
  LessEqual = 1,    // <=
  Greater = 2,      // >
  GreaterEqual = 3, // >=
};

enum class CriticalKind : uint8_t {
  Root = 0,         // f(x) = 0
  Pole = 1,         // Vertical asymptote / forbidden value (VI)
  DomainEdge = 2,   // Edge of domain of definition (e.g. ln(x), sqrt(x))
};

struct CriticalPoint {
  double x;
  CriticalKind kind;
  bool included; // Whether x itself is in the solution set S
};

struct SolutionInterval {
  double start;
  double end;
  bool startInf;      // -infinity
  bool endInf;        // +infinity
  bool startIncluded; // '[' vs ']'
  bool endIncluded;   // ']' vs '['
  bool isSingleton;   // {start}
};

struct SolveResult {
  static constexpr int k_maxCrit = 8;
  static constexpr int k_maxIntervals = 8;
  static constexpr int k_maxText = 220;
  static constexpr int k_maxDetails = 360;

  bool valid;
  bool isApproximateDomain; // true when general numeric scan on [-50, 50] was used

  char headerText[k_maxText];      // e.g. "x^2 - 5x + 6 ≤ 0"
  char methodText[64];             // e.g. "Second degré (Δ)"
  char solutionText[k_maxText];    // e.g. "S = [2 ; 3]"
  char detailsText[k_maxDetails];  // step-by-step explanation

  int numCritical;
  CriticalPoint critical[k_maxCrit];
  // Sign on each of the (numCritical + 1) open intervals: -1 (<0), 0 (undef/zero), +1 (>0)
  int8_t segmentSign[k_maxCrit + 1];
  bool segmentInDomain[k_maxCrit + 1];

  int numIntervals;
  SolutionInterval intervals[k_maxIntervals];
};

class InequationSolver {
public:
  static const char * operatorSymbol(Operator op);
  static void solve(const char * lhs, const char * rhs, Operator op,
                    Poincare::Context * context, SolveResult * out);
  static int nfcToNfd(const char * src, int srcByteLen, char * dst, int dstCapacity);
  static void formatNumber(double v, char * buf, int bufSize);
};

} // namespace Inequations

#endif
