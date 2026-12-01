// SuperCollider Music Information Retrieval (SCMIR2) - Gaussian Mixture Model executable
// Released under GNU General Public License v3.0 or later (see COPYING).
// Original SCMIR interface by Nick Collins; clean-room GPL-3.0 C++17 EM + Jacobi solver for SCMIR2.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace {

constexpr double kPi = 3.14159265358979323846;
constexpr double kRegDiag = 1e-5;
constexpr int kMaxEMIter = 200;
constexpr double kEMRelTol = 1e-7;

struct DenseMatrix {
    int rows = 0;
    int cols = 0;
    std::vector<double> data;

    DenseMatrix() = default;
    DenseMatrix(int r, int c, double val = 0.0)
        : rows(r), cols(c), data(static_cast<size_t>(r) * static_cast<size_t>(c), val) {}

    double& operator()(int r, int c) {
        return data[static_cast<size_t>(r) * static_cast<size_t>(cols) + static_cast<size_t>(c)];
    }
    double operator()(int r, int c) const {
        return data[static_cast<size_t>(r) * static_cast<size_t>(cols) + static_cast<size_t>(c)];
    }
};

// Gauss-Jordan inversion with partial pivoting; returns false if singular.
bool invertMatrix(const DenseMatrix& input, DenseMatrix& invOut, double& detOut) {
    const int n = input.rows;
    if (n <= 0 || n != input.cols) {
        detOut = 0.0;
        return false;
    }

    DenseMatrix a = input;
    invOut = DenseMatrix(n, n, 0.0);
    for (int i = 0; i < n; ++i) {
        invOut(i, i) = 1.0;
    }

    double det = 1.0;
    for (int col = 0; col < n; ++col) {
        int pivotRow = col;
        double maxAbs = std::fabs(a(col, col));
        for (int r = col + 1; r < n; ++r) {
            double candidate = std::fabs(a(r, col));
            if (candidate > maxAbs) {
                maxAbs = candidate;
                pivotRow = r;
            }
        }

        if (maxAbs < 1e-15) {
            detOut = 0.0;
            return false;
        }

        if (pivotRow != col) {
            for (int j = 0; j < n; ++j) {
                std::swap(a(col, j), a(pivotRow, j));
                std::swap(invOut(col, j), invOut(pivotRow, j));
            }
            det = -det;
        }

        const double pivot = a(col, col);
        det *= pivot;
        const double invPivot = 1.0 / pivot;

        for (int j = 0; j < n; ++j) {
            a(col, j) *= invPivot;
            invOut(col, j) *= invPivot;
        }

        for (int r = 0; r < n; ++r) {
            if (r == col) continue;
            const double factor = a(r, col);
            if (factor == 0.0) continue;
            for (int j = 0; j < n; ++j) {
                a(r, j) -= factor * a(col, j);
                invOut(r, j) -= factor * invOut(col, j);
            }
        }
    }

    detOut = det;
    return std::isfinite(detOut) && std::fabs(detOut) > 0.0;
}

// Cyclic Jacobi symmetric eigendecomposition: symA = V * diag(evals) * V^T
// Sorts eigenvalues descending so output matches GSL ordering.
void jacobiSymmetricEigen(const DenseMatrix& symA, std::vector<double>& evals, DenseMatrix& evecs) {
    const int n = symA.rows;
    DenseMatrix a = symA;
    evecs = DenseMatrix(n, n, 0.0);
    for (int i = 0; i < n; ++i) {
        evecs(i, i) = 1.0;
    }

    const int maxSweeps = 100;
    for (int sweep = 0; sweep < maxSweeps; ++sweep) {
        double offDiagNorm = 0.0;
        for (int p = 0; p < n - 1; ++p) {
            for (int q = p + 1; q < n; ++q) {
                offDiagNorm += a(p, q) * a(p, q);
            }
        }
        if (std::sqrt(offDiagNorm) < 1e-12) {
            break;
        }

        for (int p = 0; p < n - 1; ++p) {
            for (int q = p + 1; q < n; ++q) {
                const double apq = a(p, q);
                if (std::fabs(apq) < 1e-15) continue;

                const double app = a(p, p);
                const double aqq = a(q, q);
                const double tau = (aqq - app) / (2.0 * apq);
                const double t = (tau >= 0.0)
                    ? (1.0 / (tau + std::sqrt(1.0 + tau * tau)))
                    : (-1.0 / (-tau + std::sqrt(1.0 + tau * tau)));
                const double c = 1.0 / std::sqrt(1.0 + t * t);
                const double s = t * c;

                a(p, p) = app - t * apq;
                a(q, q) = aqq + t * apq;
                a(p, q) = 0.0;
                a(q, p) = 0.0;

                for (int r = 0; r < n; ++r) {
                    if (r == p || r == q) continue;
                    const double arp = a(r, p);
                    const double arq = a(r, q);
                    a(r, p) = c * arp - s * arq;
                    a(p, r) = a(r, p);
                    a(r, q) = s * arp + c * arq;
                    a(q, r) = a(r, q);
                }

                for (int r = 0; r < n; ++r) {
                    const double vrp = evecs(r, p);
                    const double vrq = evecs(r, q);
                    evecs(r, p) = c * vrp - s * vrq;
                    evecs(r, q) = s * vrp + c * vrq;
                }
            }
        }
    }

    evals.resize(static_cast<size_t>(n));
    std::vector<int> order(static_cast<size_t>(n));
    for (int i = 0; i < n; ++i) {
        evals[static_cast<size_t>(i)] = a(i, i);
        order[static_cast<size_t>(i)] = i;
    }

    std::sort(order.begin(), order.end(), [&](int lhs, int rhs) {
        return evals[static_cast<size_t>(lhs)] > evals[static_cast<size_t>(rhs)];
    });

    std::vector<double> sortedEvals(static_cast<size_t>(n));
    DenseMatrix sortedEvecs(n, n, 0.0);
    for (int col = 0; col < n; ++col) {
        int srcCol = order[static_cast<size_t>(col)];
        sortedEvals[static_cast<size_t>(col)] = evals[static_cast<size_t>(srcCol)];
        for (int row = 0; row < n; ++row) {
            sortedEvecs(row, col) = evecs(row, srcCol);
        }
    }
    evals.swap(sortedEvals);
    evecs = std::move(sortedEvecs);
}

class GMMModel {
public:
    int dim = 0;
    int nState = 0;
    std::vector<double> priors;
    DenseMatrix mu;                  // nState x dim
    std::vector<DenseMatrix> sigma;  // nState matrices of dim x dim

    bool loadDataFile(const char* filename, DenseMatrix& outDataset) {
        std::ifstream f(filename);
        if (!f.is_open()) {
            std::cerr << "gmm: failed to open data file: " << filename << "\n";
            return false;
        }

        std::vector<std::vector<double>> rows;
        std::string line;
        int cols = 0;
        while (std::getline(f, line)) {
            std::istringstream iss(line);
            std::vector<double> row;
            double v = 0.0;
            while (iss >> v) {
                row.push_back(v);
            }
            if (row.empty()) continue;
            if (cols == 0) {
                cols = static_cast<int>(row.size());
            } else if (static_cast<int>(row.size()) != cols) {
                row.resize(static_cast<size_t>(cols), 0.0);
            }
            rows.push_back(std::move(row));
        }

        if (rows.empty() || cols == 0) {
            std::cerr << "gmm: empty training dataset in " << filename << "\n";
            return false;
        }

        outDataset = DenseMatrix(static_cast<int>(rows.size()), cols, 0.0);
        for (int r = 0; r < outDataset.rows; ++r) {
            for (int c = 0; c < cols; ++c) {
                outDataset(r, c) = rows[static_cast<size_t>(r)][static_cast<size_t>(c)];
            }
        }
        return true;
    }

    void initializeKMeansPlusPlus(int states, const DenseMatrix& dataset) {
        nState = std::max(1, states);
        dim = dataset.cols;
        const int nData = dataset.rows;

        priors.assign(static_cast<size_t>(nState), 1.0 / static_cast<double>(nState));
        mu = DenseMatrix(nState, dim, 0.0);
        sigma.assign(static_cast<size_t>(nState), DenseMatrix(dim, dim, 0.0));

        std::mt19937 rng(42u);
        int firstIdx = 0;
        for (int j = 0; j < dim; ++j) {
            mu(0, j) = dataset(firstIdx, j);
        }

        std::vector<double> minDistSq(static_cast<size_t>(nData), std::numeric_limits<double>::max());
        for (int s = 1; s < nState; ++s) {
            double distSum = 0.0;
            for (int i = 0; i < nData; ++i) {
                double d2 = 0.0;
                for (int j = 0; j < dim; ++j) {
                    double diff = dataset(i, j) - mu(s - 1, j);
                    d2 += diff * diff;
                }
                if (d2 < minDistSq[static_cast<size_t>(i)]) {
                    minDistSq[static_cast<size_t>(i)] = d2;
                }
                distSum += minDistSq[static_cast<size_t>(i)];
            }

            int chosen = (s * nData) / nState;
            if (distSum > 1e-18) {
                std::uniform_real_distribution<double> dist(0.0, distSum);
                double target = dist(rng);
                double accum = 0.0;
                for (int i = 0; i < nData; ++i) {
                    accum += minDistSq[static_cast<size_t>(i)];
                    if (accum >= target) {
                        chosen = i;
                        break;
                    }
                }
            }
            chosen = std::clamp(chosen, 0, nData - 1);
            for (int j = 0; j < dim; ++j) {
                mu(s, j) = dataset(chosen, j);
            }
        }

        // Assign points to nearest center (and run a few Lloyd steps for clean initial covariances)
        std::vector<int> assign(static_cast<size_t>(nData), 0);
        std::vector<int> counts(static_cast<size_t>(nState), 0);

        for (int iter = 0; iter < 5; ++iter) {
            std::fill(counts.begin(), counts.end(), 0);
            DenseMatrix newMu(nState, dim, 0.0);

            for (int i = 0; i < nData; ++i) {
                int bestS = 0;
                double bestD2 = std::numeric_limits<double>::max();
                for (int s = 0; s < nState; ++s) {
                    double d2 = 0.0;
                    for (int j = 0; j < dim; ++j) {
                        double diff = dataset(i, j) - mu(s, j);
                        d2 += diff * diff;
                    }
                    if (d2 < bestD2) {
                        bestD2 = d2;
                        bestS = s;
                    }
                }
                assign[static_cast<size_t>(i)] = bestS;
                counts[static_cast<size_t>(bestS)] += 1;
                for (int j = 0; j < dim; ++j) {
                    newMu(bestS, j) += dataset(i, j);
                }
            }

            for (int s = 0; s < nState; ++s) {
                if (counts[static_cast<size_t>(s)] > 0) {
                    double invCount = 1.0 / static_cast<double>(counts[static_cast<size_t>(s)]);
                    for (int j = 0; j < dim; ++j) {
                        mu(s, j) = newMu(s, j) * invCount;
                    }
                } else {
                    int fallbackIdx = (s * nData) / nState;
                    for (int j = 0; j < dim; ++j) {
                        mu(s, j) = dataset(fallbackIdx, j);
                    }
                }
            }
        }

        // Global variance fallback for any cluster with <= 1 member
        std::vector<double> globalVar(static_cast<size_t>(dim), 1e-2);
        if (nData > 1) {
            std::vector<double> globalMean(static_cast<size_t>(dim), 0.0);
            for (int i = 0; i < nData; ++i) {
                for (int j = 0; j < dim; ++j) globalMean[static_cast<size_t>(j)] += dataset(i, j);
            }
            for (int j = 0; j < dim; ++j) globalMean[static_cast<size_t>(j)] /= static_cast<double>(nData);

            std::fill(globalVar.begin(), globalVar.end(), 0.0);
            for (int i = 0; i < nData; ++i) {
                for (int j = 0; j < dim; ++j) {
                    double d = dataset(i, j) - globalMean[static_cast<size_t>(j)];
                    globalVar[static_cast<size_t>(j)] += d * d;
                }
            }
            for (int j = 0; j < dim; ++j) {
                globalVar[static_cast<size_t>(j)] =
                    (globalVar[static_cast<size_t>(j)] / static_cast<double>(nData)) + kRegDiag;
            }
        }

        for (int s = 0; s < nState; ++s) {
            sigma[static_cast<size_t>(s)] = DenseMatrix(dim, dim, 0.0);
        }
        for (int i = 0; i < nData; ++i) {
            int s = assign[static_cast<size_t>(i)];
            for (int r = 0; r < dim; ++r) {
                double dr = dataset(i, r) - mu(s, r);
                for (int c = 0; c < dim; ++c) {
                    double dc = dataset(i, c) - mu(s, c);
                    sigma[static_cast<size_t>(s)](r, c) += dr * dc;
                }
            }
        }

        for (int s = 0; s < nState; ++s) {
            int cnt = counts[static_cast<size_t>(s)];
            if (cnt > 1) {
                double invCnt = 1.0 / static_cast<double>(cnt);
                priors[static_cast<size_t>(s)] = static_cast<double>(cnt) / static_cast<double>(nData);
                for (int r = 0; r < dim; ++r) {
                    for (int c = 0; c < dim; ++c) {
                        sigma[static_cast<size_t>(s)](r, c) *= invCnt;
                    }
                    sigma[static_cast<size_t>(s)](r, r) += kRegDiag;
                }
            } else {
                priors[static_cast<size_t>(s)] = 1.0 / static_cast<double>(nState);
                for (int r = 0; r < dim; ++r) {
                    sigma[static_cast<size_t>(s)](r, r) = globalVar[static_cast<size_t>(r)];
                }
            }
        }

        double priorSum = 0.0;
        for (double p : priors) priorSum += p;
        for (double& p : priors) p /= priorSum;
    }

    double logPdfWithPrecomputed(const double* x, int state, const DenseMatrix& invSigma, double logAbsDet) const {
        double quad = 0.0;
        for (int r = 0; r < dim; ++r) {
            double dr = x[r] - mu(state, r);
            double acc = 0.0;
            for (int c = 0; c < dim; ++c) {
                acc += invSigma(r, c) * (x[c] - mu(state, c));
            }
            quad += dr * acc;
        }
        return -0.5 * (static_cast<double>(dim) * std::log(2.0 * kPi) + logAbsDet + quad);
    }

    double pdfState(const std::vector<double>& x, int state) const {
        DenseMatrix invSigma;
        double det = 0.0;
        if (!invertMatrix(sigma[static_cast<size_t>(state)], invSigma, det)) {
            return 0.0;
        }
        double logP = logPdfWithPrecomputed(x.data(), state, invSigma, std::log(std::fabs(det)));
        double p = std::exp(logP);
        if (p < 1e-40) return 1e-40;
        return p;
    }

    void fitEM(const DenseMatrix& dataset) {
        const int nData = dataset.rows;
        DenseMatrix gamma(nData, nState, 0.0);
        double prevLogLik = -std::numeric_limits<double>::infinity();

        std::vector<DenseMatrix> invSigmas(static_cast<size_t>(nState));
        std::vector<double> logDets(static_cast<size_t>(nState), 0.0);

        for (int iter = 0; iter < kMaxEMIter; ++iter) {
            for (int s = 0; s < nState; ++s) {
                double det = 0.0;
                if (!invertMatrix(sigma[static_cast<size_t>(s)], invSigmas[static_cast<size_t>(s)], det)) {
                    for (int d = 0; d < dim; ++d) {
                        sigma[static_cast<size_t>(s)](d, d) += 1e-3;
                    }
                    invertMatrix(sigma[static_cast<size_t>(s)], invSigmas[static_cast<size_t>(s)], det);
                }
                logDets[static_cast<size_t>(s)] = std::log(std::max(std::fabs(det), 1e-300));
            }

            double totalLogLik = 0.0;
            std::vector<double> logWeights(static_cast<size_t>(nState));
            for (int i = 0; i < nData; ++i) {
                const double* xRow = &dataset.data[static_cast<size_t>(i) * static_cast<size_t>(dim)];
                double maxLog = -std::numeric_limits<double>::infinity();
                for (int s = 0; s < nState; ++s) {
                    double pPrior = std::max(priors[static_cast<size_t>(s)], 1e-300);
                    double lw = std::log(pPrior) +
                                logPdfWithPrecomputed(xRow, s, invSigmas[static_cast<size_t>(s)], logDets[static_cast<size_t>(s)]);
                    logWeights[static_cast<size_t>(s)] = lw;
                    if (lw > maxLog) maxLog = lw;
                }

                double sumExp = 0.0;
                for (int s = 0; s < nState; ++s) {
                    double w = std::exp(logWeights[static_cast<size_t>(s)] - maxLog);
                    gamma(i, s) = w;
                    sumExp += w;
                }
                double invSum = 1.0 / std::max(sumExp, 1e-300);
                for (int s = 0; s < nState; ++s) {
                    gamma(i, s) *= invSum;
                }
                totalLogLik += maxLog + std::log(std::max(sumExp, 1e-300));
            }

            double avgLogLik = totalLogLik / static_cast<double>(nData);
            if (iter > 0 && std::isfinite(prevLogLik)) {
                double denom = std::max(1.0, std::fabs(prevLogLik));
                if (std::fabs(avgLogLik - prevLogLik) / denom < kEMRelTol) {
                    break;
                }
            }
            prevLogLik = avgLogLik;

            // M-step
            for (int s = 0; s < nState; ++s) {
                double effN = 0.0;
                for (int i = 0; i < nData; ++i) {
                    effN += gamma(i, s);
                }

                if (effN < 1e-12) {
                    priors[static_cast<size_t>(s)] = 1e-6;
                    continue;
                }

                priors[static_cast<size_t>(s)] = effN / static_cast<double>(nData);
                double invEffN = 1.0 / effN;

                for (int j = 0; j < dim; ++j) {
                    double acc = 0.0;
                    for (int i = 0; i < nData; ++i) {
                        acc += gamma(i, s) * dataset(i, j);
                    }
                    mu(s, j) = acc * invEffN;
                }

                DenseMatrix newCov(dim, dim, 0.0);
                for (int i = 0; i < nData; ++i) {
                    double g = gamma(i, s);
                    for (int r = 0; r < dim; ++r) {
                        double dr = dataset(i, r) - mu(s, r);
                        for (int c = r; c < dim; ++c) {
                            double dc = dataset(i, c) - mu(s, c);
                            newCov(r, c) += g * dr * dc;
                        }
                    }
                }
                for (int r = 0; r < dim; ++r) {
                    for (int c = r; c < dim; ++c) {
                        double val = newCov(r, c) * invEffN;
                        newCov(r, c) = val;
                        newCov(c, r) = val;
                    }
                    newCov(r, r) += kRegDiag;
                }
                sigma[static_cast<size_t>(s)] = std::move(newCov);
            }

            double pSum = 0.0;
            for (double p : priors) pSum += p;
            if (pSum > 0.0) {
                for (double& p : priors) p /= pSum;
            }
        }
    }

    // Preserves exact SCMIR ASCII model file layout (including trailing space per line).
    bool saveParams(const char* filename) const {
        std::ofstream file(filename);
        if (!file.is_open()) {
            std::cerr << "gmm: failed to open output model file: " << filename << "\n";
            return false;
        }

        file << dim << " " << nState << " \n";
        for (int s = 0; s < nState; ++s) {
            file << priors[static_cast<size_t>(s)] << " ";
        }
        file << "\n";

        for (int s = 0; s < nState; ++s) {
            for (int i = 0; i < dim; ++i) {
                file << mu(s, i) << " ";
            }
            file << "\n";
        }

        // Covariance matrices: one column j per line
        for (int s = 0; s < nState; ++s) {
            for (int j = 0; j < dim; ++j) {
                for (int i = 0; i < dim; ++i) {
                    file << sigma[static_cast<size_t>(s)](i, j) << " ";
                }
                file << "\n";
            }
        }

        // Covariance inverses & determinants
        for (int s = 0; s < nState; ++s) {
            DenseMatrix invSigma;
            double det = 0.0;
            if (invertMatrix(sigma[static_cast<size_t>(s)], invSigma, det)) {
                file << 1 << " " << static_cast<float>(det) << " \n";
                for (int j = 0; j < dim; ++j) {
                    for (int i = 0; i < dim; ++i) {
                        file << invSigma(i, j) << " ";
                    }
                    file << "\n";
                }
            } else {
                file << 0 << " \n";
            }
        }

        // Matrix square root A (where A * A^T = sigma[s]): one column j per line
        for (int s = 0; s < nState; ++s) {
            std::vector<double> evals;
            DenseMatrix evecs;
            jacobiSymmetricEigen(sigma[static_cast<size_t>(s)], evals, evecs);

            for (int j = 0; j < dim; ++j) {
                double rootEval = std::sqrt(std::max(0.0, evals[static_cast<size_t>(j)]));
                for (int i = 0; i < dim; ++i) {
                    file << (evecs(i, j) * rootEval) << " ";
                }
                file << "\n";
            }
        }

        return true;
    }

    bool loadParams(const char* filename) {
        std::ifstream fich(filename);
        if (!fich.is_open()) {
            std::cerr << "gmm: failed to open model file: " << filename << "\n";
            return false;
        }
        if (!(fich >> dim >> nState) || dim <= 0 || nState <= 0) {
            return false;
        }
        priors.resize(static_cast<size_t>(nState));
        for (int s = 0; s < nState; ++s) {
            fich >> priors[static_cast<size_t>(s)];
        }
        mu = DenseMatrix(nState, dim, 0.0);
        for (int s = 0; s < nState; ++s) {
            for (int j = 0; j < dim; ++j) {
                fich >> mu(s, j);
            }
        }
        sigma.assign(static_cast<size_t>(nState), DenseMatrix(dim, dim, 0.0));
        // Saved as one column j per line (symmetric, so (i,j) == (j,i))
        for (int s = 0; s < nState; ++s) {
            for (int j = 0; j < dim; ++j) {
                for (int i = 0; i < dim; ++i) {
                    fich >> sigma[static_cast<size_t>(s)](i, j);
                }
            }
        }
        return fich.good() || fich.eof();
    }
};

} // namespace

// Mode 0 (train): gmm 0 <numstates> <input_ascii_file> <out_model_file>
// Mode 1 (test):  gmm 1 <model_file> <input_binary_file> <output_binary_file>
int main(int argc, char* const argv[]) {
    if (argc < 5) {
        std::cerr << "Usage:\n"
                  << "  gmm 0 <numstates> <input_file> <model_file>\n"
                  << "  gmm 1 <model_file> <input_file> <output_file>\n";
        return 1;
    }

    const int calltype = std::atoi(argv[1]);
    GMMModel g;

    if (calltype == 0) {
        const int numstates = std::atoi(argv[2]);
        DenseMatrix dataset;
        if (!g.loadDataFile(argv[3], dataset)) {
            return 1;
        }

        std::cout << "Learning the GMM model" << std::endl;
        g.initializeKMeansPlusPlus(numstates, dataset);
        g.fitEM(dataset);
        std::cout << "saving the result to " << argv[4] << std::endl;
        if (!g.saveParams(argv[4])) {
            return 1;
        }
        std::cout << "ok" << std::endl;
    } else {
        if (!g.loadParams(argv[2])) {
            return 1;
        }

        const int numstates = g.nState;
        const int numfeatures = g.dim;

        FILE* fpinput = std::fopen(argv[3], "rb");
        if (!fpinput) {
            std::cerr << "gmm: failed to open test input file: " << argv[3] << "\n";
            return 1;
        }

        std::vector<float> inputdata(static_cast<size_t>(numfeatures), 0.0f);
        size_t nRead = std::fread(inputdata.data(), sizeof(float), static_cast<size_t>(numfeatures), fpinput);
        std::fclose(fpinput);
        if (nRead != static_cast<size_t>(numfeatures)) {
            std::cerr << "gmm: incomplete test input vector\n";
            return 1;
        }

        std::vector<double> testinput(static_cast<size_t>(numfeatures));
        for (int i = 0; i < numfeatures; ++i) {
            testinput[static_cast<size_t>(i)] = static_cast<double>(inputdata[static_cast<size_t>(i)]);
        }

        int32_t bestIndex = 0;
        double maxprob = -1.0;
        std::vector<float> probs(static_cast<size_t>(numstates), 0.0f);

        for (int i = 0; i < numstates; ++i) {
            double prob = g.pdfState(testinput, i);
            probs[static_cast<size_t>(i)] = static_cast<float>(prob);
            if (prob > maxprob) {
                maxprob = prob;
                bestIndex = static_cast<int32_t>(i);
            }
        }

        FILE* fpoutput = std::fopen(argv[4], "wb");
        if (!fpoutput) {
            std::cerr << "gmm: failed to open test output file: " << argv[4] << "\n";
            return 1;
        }

        std::fwrite(&bestIndex, sizeof(int32_t), 1, fpoutput);
        std::fwrite(probs.data(), sizeof(float), static_cast<size_t>(numstates), fpoutput);
        std::fclose(fpoutput);
    }

    return 0;
}
