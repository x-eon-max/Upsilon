#include "inequation_solver.h"
#include "../shared/poincare_helpers.h"
#include <poincare/exception_checkpoint.h>
#include <poincare/expression.h>
#include <cmath>
#include <string.h>

using namespace Poincare;
using namespace Shared;

namespace Inequations {

namespace {

struct StrBuf {
  char * data;
  int cap;
  int len;

  void init(char * b, int c) {
    data = b;
    cap = c;
    len = 0;
    if (cap > 0) data[0] = '\0';
  }

  void append(const char * s) {
    if (!s) return;
    while (*s && len < cap - 1) {
      data[len++] = *s++;
    }
    data[len] = '\0';
  }

  void appendChar(char c) {
    if (len < cap - 1) {
      data[len++] = c;
      data[len] = '\0';
    }
  }

  void appendDouble(double v) {
    char tmp[32];
    InequationSolver::formatNumber(v, tmp, sizeof(tmp));
    append(tmp);
  }
};

static bool isNonStrict(Operator op) {
  return op == Operator::LessEqual || op == Operator::GreaterEqual;
}

static bool satisfiesSign(int8_t sign, Operator op) {
  if (op == Operator::Less || op == Operator::LessEqual) {
    return sign < 0;
  }
  return sign > 0;
}

static bool satisfiesValue(double y, Operator op) {
  if (std::isnan(y) || std::isinf(y)) return false;
  switch (op) {
    case Operator::Less:         return y < -1e-9;
    case Operator::LessEqual:    return y <= 1e-9;
    case Operator::Greater:      return y > 1e-9;
    case Operator::GreaterEqual: return y >= -1e-9;
  }
  return false;
}

static bool evalAtX(const Expression & expr, double xVal, Context * context, double * outY) {
  Poincare::ExceptionCheckpoint ecp;
  if (ExceptionRun(ecp)) {
    double y = PoincareHelpers::ApproximateWithValueForSymbol<double>(expr, "x", xVal, context);
    if (!std::isnan(y) && !std::isinf(y)) {
      *outY = y;
      return true;
    }
  }
  return false;
}

static double snapZero(double v) {
  if (std::fabs(v) < 1e-10) return 0.0;
  double rounded = std::round(v * 1e6) / 1e6;
  if (std::fabs(v - rounded) < 1e-9) {
    // Snap near-integers cleanly (e.g. 2.0000000001 -> 2)
    double ri = std::round(v);
    if (std::fabs(v - ri) < 1e-7) return ri;
  }
  return v;
}

static void formatIntervalsText(const SolveResult & res, StrBuf * sb) {
  sb->append("S = ");
  if (res.numIntervals == 0) {
    sb->append("Ø  (aucune solution)");
    return;
  }
  if (res.numIntervals == 1 && res.intervals[0].startInf && res.intervals[0].endInf) {
    sb->append("R  (tout réel x)");
    return;
  }
  for (int i = 0; i < res.numIntervals; i++) {
    if (i > 0) {
      sb->append(" U ");
    }
    const SolutionInterval & iv = res.intervals[i];
    if (iv.isSingleton) {
      sb->append("{");
      sb->appendDouble(iv.start);
      sb->append("}");
      continue;
    }
    if (iv.startInf) {
      sb->append("]-∞");
    } else {
      sb->appendChar(iv.startIncluded ? '[' : ']');
      sb->appendDouble(iv.start);
    }
    sb->append(" ; ");
    if (iv.endInf) {
      sb->append("+∞[");
    } else {
      sb->appendDouble(iv.end);
      sb->appendChar(iv.endIncluded ? ']' : '[');
    }
  }
}

static void buildIntervalsFromSegments(SolveResult * out, Operator op) {
  out->numIntervals = 0;
  int nC = out->numCritical;
  int nSeg = nC + 1;

  bool segOk[SolveResult::k_maxCrit + 1];
  for (int i = 0; i < nSeg; i++) {
    segOk[i] = out->segmentInDomain[i] && satisfiesSign(out->segmentSign[i], op);
  }

  // Build intervals by scanning segments and critical points left to right
  int s = 0;
  while (s < nSeg && out->numIntervals < SolveResult::k_maxIntervals) {
    if (!segOk[s]) {
      // Check if the right critical point is an isolated singleton solution (e.g., Δ=0, ≤0)
      if (s < nC && out->critical[s].included) {
        bool rightSegOk = (s + 1 < nSeg) && segOk[s + 1];
        if (!rightSegOk) {
          SolutionInterval & iv = out->intervals[out->numIntervals++];
          iv.start = out->critical[s].x;
          iv.end = out->critical[s].x;
          iv.startInf = false;
          iv.endInf = false;
          iv.startIncluded = true;
          iv.endIncluded = true;
          iv.isSingleton = true;
        }
      }
      s++;
      continue;
    }

    // Start of a solution run at segment s
    SolutionInterval iv;
    iv.isSingleton = false;
    if (s == 0) {
      iv.startInf = true;
      iv.start = -1e9;
      iv.startIncluded = false;
    } else {
      iv.startInf = false;
      iv.start = out->critical[s - 1].x;
      iv.startIncluded = out->critical[s - 1].included;
    }

    // Extend across any critical points that are ALSO included and followed by another ok segment
    int e = s;
    while (e < nC && out->critical[e].included && segOk[e + 1]) {
      e++;
    }

    if (e == nC) {
      iv.endInf = true;
      iv.end = 1e9;
      iv.endIncluded = false;
    } else {
      iv.endInf = false;
      iv.end = out->critical[e].x;
      iv.endIncluded = out->critical[e].included;
    }

    out->intervals[out->numIntervals++] = iv;
    s = e + 1;
  }
}

static void addCriticalPoint(SolveResult * out, double x, CriticalKind kind, bool included) {
  x = snapZero(x);
  for (int i = 0; i < out->numCritical; i++) {
    if (std::fabs(out->critical[i].x - x) < 1e-3) {
      // Prefer Pole over Root if duplicate
      if (kind == CriticalKind::Pole) {
        out->critical[i].kind = CriticalKind::Pole;
        out->critical[i].included = false;
      }
      return;
    }
  }
  if (out->numCritical >= SolveResult::k_maxCrit) {
    return;
  }
  out->critical[out->numCritical++] = { x, kind, included };
}

static void sortCriticalPoints(SolveResult * out) {
  for (int i = 1; i < out->numCritical; i++) {
    CriticalPoint key = out->critical[i];
    int j = i - 1;
    while (j >= 0 && out->critical[j].x > key.x) {
      out->critical[j + 1] = out->critical[j];
      j--;
    }
    out->critical[j + 1] = key;
  }
}

} // namespace

const char * InequationSolver::operatorSymbol(Operator op) {
  switch (op) {
    case Operator::Less:         return "<";
    case Operator::LessEqual:    return "≤";
    case Operator::Greater:      return ">";
    case Operator::GreaterEqual: return "≥";
  }
  return "<";
}

void InequationSolver::formatNumber(double v, char * buf, int bufSize) {
  if (std::isnan(v)) {
    strlcpy(buf, "undef", bufSize);
    return;
  }
  v = snapZero(v);
  PoincareHelpers::ConvertFloatToText<double>(v, buf, bufSize, 6);
}

void InequationSolver::solve(const char * lhs, const char * rhs, Operator op,
                             Context * context, SolveResult * out) {
  memset(out, 0, sizeof(SolveResult));

  StrBuf hdr, meth, sol, det;
  hdr.init(out->headerText, sizeof(out->headerText));
  meth.init(out->methodText, sizeof(out->methodText));
  sol.init(out->solutionText, sizeof(out->solutionText));
  det.init(out->detailsText, sizeof(out->detailsText));

  if (!lhs || lhs[0] == '\0' || !rhs || rhs[0] == '\0') {
    out->valid = false;
    hdr.append("Inéquation incomplète");
    det.append("Saisissez les deux membres f(x) et g(x).");
    return;
  }

  hdr.append(lhs);
  hdr.append(" ");
  hdr.append(operatorSymbol(op));
  hdr.append(" ");
  hdr.append(rhs);

  // Build f(x) = (lhs) - (rhs)
  char diffExpr[240];
  StrBuf db;
  db.init(diffExpr, sizeof(diffExpr));
  db.append("(");
  db.append(lhs);
  db.append(")-(");
  db.append(rhs);
  db.append(")");

  Poincare::ExceptionCheckpoint ecp;
  if (!ExceptionRun(ecp)) {
    out->valid = false;
    meth.append("Erreur");
    det.append("Impossible d'analyser cette expression.\nVérifiez la syntaxe (variable x).");
    return;
  }

  Expression f = Expression::Parse(diffExpr, context);
  if (f.isUninitialized()) {
    out->valid = false;
    meth.append("Syntaxe invalide");
    det.append("Expression invalide.\nEx : x^2-5x+6  ≤  0");
    return;
  }

  // Probe f(x) at 6 points to detect exact constant / linear / quadratic polynomials
  double y0 = 0, y1 = 0, ym1 = 0, y2 = 0, ym2 = 0, yhalf = 0;
  bool okPoly = evalAtX(f, 0.0, context, &y0) &&
                evalAtX(f, 1.0, context, &y1) &&
                evalAtX(f, -1.0, context, &ym1) &&
                evalAtX(f, 2.0, context, &y2) &&
                evalAtX(f, -2.0, context, &ym2) &&
                evalAtX(f, 0.5, context, &yhalf);

  if (okPoly) {
    double c = y0;
    double a = 0.5 * (y1 + ym1) - y0;
    double b = 0.5 * (y1 - ym1);
    double scale = 1.0 + std::fabs(y0) + std::fabs(y1) + std::fabs(ym1) + std::fabs(y2);
    double pred2 = a * 4.0 + b * 2.0 + c;
    double predm2 = a * 4.0 - b * 2.0 + c;
    double predHalf = a * 0.25 + b * 0.5 + c;

    bool isPolyDeg2 = std::fabs(pred2 - y2) < 1e-7 * scale &&
                      std::fabs(predm2 - ym2) < 1e-7 * scale &&
                      std::fabs(predHalf - yhalf) < 1e-7 * scale;

    if (isPolyDeg2) {
      out->valid = true;
      out->isApproximateDomain = false;

      if (std::fabs(a) < 1e-10 * scale) {
        if (std::fabs(b) < 1e-10 * scale) {
          // Constant c op 0
          meth.append("Expression constante");
          out->numCritical = 0;
          out->segmentInDomain[0] = true;
          out->segmentSign[0] = (c > 1e-10) ? 1 : (c < -1e-10 ? -1 : 0);
          if (satisfiesValue(c, op)) {
            out->numIntervals = 1;
            out->intervals[0] = { -1e9, 1e9, true, true, false, false, false };
          } else {
            out->numIntervals = 0;
          }
          formatIntervalsText(*out, &sol);
          det.append("Constante f(x) = ");
          det.appendDouble(c);
          det.append(satisfiesValue(c, op) ? "\nToujours vraie pour tout x." : "\nJamais vérifiée.");
          return;
        }

        // Exact 1st degree: b*x + c op 0
        meth.append("1er degré (affine)");
        double x0 = snapZero(-c / b);
        out->numCritical = 1;
        out->critical[0] = { x0, CriticalKind::Root, isNonStrict(op) };
        out->segmentInDomain[0] = true;
        out->segmentInDomain[1] = true;
        out->segmentSign[0] = (b > 0) ? -1 : 1;
        out->segmentSign[1] = (b > 0) ? 1 : -1;
        buildIntervalsFromSegments(out, op);
        formatIntervalsText(*out, &sol);

        det.append("Forme réduite : ");
        det.appendDouble(b);
        det.append("·x + ");
        det.appendDouble(c);
        det.append(" ");
        det.append(operatorSymbol(op));
        det.append(" 0\nRacine : x0 = ");
        det.appendDouble(x0);
        if (b < 0) {
          det.append("\nAttention : a < 0 inverse le sens !");
        }
        return;
      }

      // Exact 2nd degree: a*x^2 + b*x + c op 0
      meth.append("Second degré (Δ)");
      double delta = snapZero(b * b - 4.0 * a * c);
      int8_t sA = (a > 0) ? 1 : -1;

      det.append("a = ");
      det.appendDouble(a);
      det.append(", b = ");
      det.appendDouble(b);
      det.append(", c = ");
      det.appendDouble(c);
      det.append("\nΔ = b^2 - 4ac = ");
      det.appendDouble(delta);

      if (delta > 1e-10) {
        double sd = std::sqrt(delta);
        double r1 = snapZero((-b - sd) / (2.0 * a));
        double r2 = snapZero((-b + sd) / (2.0 * a));
        if (r1 > r2) { double t = r1; r1 = r2; r2 = t; }

        out->numCritical = 2;
        out->critical[0] = { r1, CriticalKind::Root, isNonStrict(op) };
        out->critical[1] = { r2, CriticalKind::Root, isNonStrict(op) };
        out->segmentInDomain[0] = true;
        out->segmentInDomain[1] = true;
        out->segmentInDomain[2] = true;
        out->segmentSign[0] = sA;
        out->segmentSign[1] = static_cast<int8_t>(-sA);
        out->segmentSign[2] = sA;

        det.append(" (> 0)\nRacines : x1 = ");
        det.appendDouble(r1);
        det.append(" , x2 = ");
        det.appendDouble(r2);
        det.append(a > 0 ? "\na > 0 : + à l'extérieur, - entre" : "\na < 0 : - à l'extérieur, + entre");
      } else if (delta >= -1e-10) {
        double x0 = snapZero(-b / (2.0 * a));
        out->numCritical = 1;
        out->critical[0] = { x0, CriticalKind::Root, isNonStrict(op) };
        out->segmentInDomain[0] = true;
        out->segmentInDomain[1] = true;
        out->segmentSign[0] = sA;
        out->segmentSign[1] = sA;

        det.append(" (= 0)\nRacine double : x0 = ");
        det.appendDouble(x0);
        det.append(a > 0 ? "\na > 0 : f(x) ≥ 0 partout" : "\na < 0 : f(x) ≤ 0 partout");
      } else {
        out->numCritical = 0;
        out->segmentInDomain[0] = true;
        out->segmentSign[0] = sA;
        det.append(" (< 0)\nPas de racine réelle.");
        det.append(a > 0 ? "\na > 0 : f(x) > 0 partout." : "\na < 0 : f(x) < 0 partout.");
      }

      buildIntervalsFromSegments(out, op);
      formatIntervalsText(*out, &sol);
      return;
    }
  }

  // General numerical + domain/pole analyzer on [-50, 50]
  out->valid = true;
  out->isApproximateDomain = true;
  meth.append("Analyse sur [-50 ; 50]");

  static constexpr int k_steps = 400;
  static constexpr double k_xMin = -50.0;
  static constexpr double k_xMax = 50.0;
  const double dx = (k_xMax - k_xMin) / k_steps;

  double prevX = k_xMin;
  double prevY = 0.0;
  bool prevOk = evalAtX(f, prevX, context, &prevY);

  for (int i = 1; i <= k_steps && out->numCritical < SolveResult::k_maxCrit; i++) {
    double curX = k_xMin + i * dx;
    double curY = 0.0;
    bool curOk = evalAtX(f, curX, context, &curY);

    if (prevOk != curOk) {
      // Domain boundary (e.g., ln(x) at 0, sqrt(x+3) at -3, or exact pole hit)
      double lo = prevX, hi = curX;
      bool loOk = prevOk;
      for (int it = 0; it < 44; it++) {
        double mid = 0.5 * (lo + hi);
        double ym = 0.0;
        bool midOk = evalAtX(f, mid, context, &ym);
        if (midOk == loOk) lo = mid;
        else hi = mid;
      }
      double edge = snapZero(0.5 * (lo + hi));
      double ye = 0.0;
      bool edgeOk = evalAtX(f, edge, context, &ye);
      // Check if it's a pole (defined on both sides far from edge) vs domain boundary
      double yL = 0.0, yR = 0.0;
      bool okL = evalAtX(f, edge - 1e-4, context, &yL);
      bool okR = evalAtX(f, edge + 1e-4, context, &yR);
      if (okL && okR) {
        addCriticalPoint(out, edge, CriticalKind::Pole, false);
      } else {
        bool inc = edgeOk && satisfiesValue(ye, op);
        addCriticalPoint(out, edge, CriticalKind::DomainEdge, inc);
      }
    } else if (prevOk && curOk) {
      if (std::fabs(curY) < 1e-9) {
        addCriticalPoint(out, curX, CriticalKind::Root, isNonStrict(op));
      } else if ((prevY < 0.0 && curY > 0.0) || (prevY > 0.0 && curY < 0.0)) {
        double lo = prevX, hi = curX;
        double ylo = prevY;
        for (int it = 0; it < 44; it++) {
          double mid = 0.5 * (lo + hi);
          double ym = 0.0;
          if (!evalAtX(f, mid, context, &ym)) {
            // Hit a singularity right in the middle!
            addCriticalPoint(out, mid, CriticalKind::Pole, false);
            lo = hi = mid;
            break;
          }
          if ((ylo < 0.0 && ym < 0.0) || (ylo > 0.0 && ym > 0.0)) {
            lo = mid;
            ylo = ym;
          } else {
            hi = mid;
          }
        }
        double c = snapZero(0.5 * (lo + hi));
        double yc = 0.0;
        bool cOk = evalAtX(f, c, context, &yc);
        double yL = 0.0, yR = 0.0;
        evalAtX(f, c - 1e-5, context, &yL);
        evalAtX(f, c + 1e-5, context, &yR);
        if (!cOk || std::fabs(yc) > 10.0 || (std::fabs(yL) > 50.0 && std::fabs(yR) > 50.0)) {
          addCriticalPoint(out, c, CriticalKind::Pole, false);
        } else {
          addCriticalPoint(out, c, CriticalKind::Root, isNonStrict(op));
        }
      }
    }

    prevX = curX;
    prevY = curY;
    prevOk = curOk;
  }

  sortCriticalPoints(out);

  // Evaluate sign on every open segment between critical points
  int nC = out->numCritical;
  for (int s = 0; s <= nC; s++) {
    double testX = 0.0;
    if (nC == 0) {
      testX = 0.0;
    } else if (s == 0) {
      testX = out->critical[0].x - 1.0;
      if (testX < k_xMin) testX = 0.5 * (k_xMin + out->critical[0].x);
    } else if (s == nC) {
      testX = out->critical[nC - 1].x + 1.0;
      if (testX > k_xMax) testX = 0.5 * (out->critical[nC - 1].x + k_xMax);
    } else {
      testX = 0.5 * (out->critical[s - 1].x + out->critical[s].x);
    }

    double y = 0.0;
    if (evalAtX(f, testX, context, &y)) {
      out->segmentInDomain[s] = true;
      out->segmentSign[s] = (y > 1e-9) ? 1 : (y < -1e-9 ? -1 : 0);
    } else {
      out->segmentInDomain[s] = false;
      out->segmentSign[s] = 0;
    }
  }

  buildIntervalsFromSegments(out, op);
  formatIntervalsText(*out, &sol);

  // Build concise details text
  if (nC == 0) {
    det.append("Aucun changement de signe sur [-50 ; 50].");
  } else {
    det.append("Points critiques trouvés :");
    for (int i = 0; i < nC; i++) {
      det.append("\n  x = ");
      det.appendDouble(out->critical[i].x);
      if (out->critical[i].kind == CriticalKind::Pole) {
        det.append("  (valeur interdite VI)");
      } else if (out->critical[i].kind == CriticalKind::DomainEdge) {
        det.append("  (bord du domaine)");
      } else {
        det.append("  (racine f(x)=0)");
      }
    }
  }
}

int InequationSolver::nfcToNfd(const char * src, int srcByteLen, char * dst, int dstCapacity) {
  if (dstCapacity <= 0) return 0;
  int in = 0, out = 0;
  while (src[in] && (srcByteLen < 0 || in < srcByteLen) && out < dstCapacity - 1) {
    unsigned char b0 = static_cast<unsigned char>(src[in]);
    if (b0 == 0xC3 && (srcByteLen < 0 || in + 1 < srcByteLen) && src[in + 1]) {
      unsigned char b1 = static_cast<unsigned char>(src[in + 1]);
      char base = 0;
      unsigned char comb = 0;
      switch (b1) {
        case 0xA0: base = 'a'; comb = 0x80; break;
        case 0xA2: base = 'a'; comb = 0x82; break;
        case 0xA7: base = 'c'; comb = 0xA7; break;
        case 0xA8: base = 'e'; comb = 0x80; break;
        case 0xA9: base = 'e'; comb = 0x81; break;
        case 0xAA: base = 'e'; comb = 0x82; break;
        case 0xAE: base = 'i'; comb = 0x82; break;
        case 0xB4: base = 'o'; comb = 0x82; break;
        case 0xB9: base = 'u'; comb = 0x80; break;
        case 0xBB: base = 'u'; comb = 0x82; break;
        case 0x80: base = 'A'; comb = 0x80; break;
        case 0x88: base = 'E'; comb = 0x80; break;
        case 0x89: base = 'E'; comb = 0x81; break;
        case 0x8A: base = 'E'; comb = 0x82; break;
        default: break;
      }
      if (base != 0) {
        if (out + 3 <= dstCapacity - 1) {
          dst[out++] = base;
          dst[out++] = static_cast<char>(0xCC);
          dst[out++] = static_cast<char>(comb);
          in += 2;
          continue;
        } else {
          break;
        }
      }
    }
    dst[out++] = src[in++];
  }
  dst[out] = '\0';
  return out;
}

} // namespace Inequations
