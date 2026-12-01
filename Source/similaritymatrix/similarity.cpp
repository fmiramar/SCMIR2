// This code is part of SCMIR2 for SuperCollider 3, released under GNU GPL v3.0 (see COPYING).
// Original code by Nick Collins; updated for cross-platform C++17 & bug fixes in SCMIR2.

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

int similarityMatrix(int metric, int sizea, int sizeb, int numfeatures, const float* a, const float* b, float* output);
int similarityMatrixSelf(int metric, int sizea, int numfeatures, const float* a, float* output);

int similarityMatrixManhattan(int sizea, int sizeb, int numfeatures, const float* a, const float* b, float* output);
int similarityMatrixEuclidean(int sizea, int sizeb, int numfeatures, const float* a, const float* b, float* output);
int similarityMatrixCosine(int sizea, int sizeb, int numfeatures, const float* a, const float* b, float* output);

int similarityMatrixSelfManhattan(int sizea, int numfeatures, const float* a, float* output);
int similarityMatrixSelfEuclidean(int sizea, int numfeatures, const float* a, float* output);
int similarityMatrixSelfCosine(int sizea, int numfeatures, const float* a, float* output);

void reduceFeatureVector(const float* source, float* target, int oldframes, int newframes, int numfeatures, int combine, int reductiontype);
void reduceFeatureVectorMean(const float* source, float* target, int oldframes, int newframes, int numfeatures, int combine);
void reduceFeatureVectorMax(const float* source, float* target, int oldframes, int newframes, int numfeatures, int combine);

void reduceSimilarityMatrix(const float* source, float* target, int numcolumnsold, int numcolumnsnew, int numrowsold, int numrowsnew, int unit, int reductiontype);
void reduceSimilarityMatrixMean(const float* source, float* target, int numcolumnsold, int numcolumnsnew, int numrowsold, int numrowsnew, int unit);
void reduceSimilarityMatrixMin(const float* source, float* target, int numcolumnsold, int numcolumnsnew, int numrowsold, int numrowsnew, int unit);

void reduceSimilarityMatrix(const float* source, float* target, int numcolumnsold, int numcolumnsnew, int numrowsold, int numrowsnew, int unit, int reductiontype) {
    switch (reductiontype) {
        case 0:
            reduceSimilarityMatrixMean(source, target, numcolumnsold, numcolumnsnew, numrowsold, numrowsnew, unit);
            return;
        case 1:
        default:
            reduceSimilarityMatrixMin(source, target, numcolumnsold, numcolumnsnew, numrowsold, numrowsnew, unit);
            return;
    }
}

void reduceFeatureVector(const float* source, float* target, int oldframes, int newframes, int numfeatures, int combine, int reductiontype) {
    switch (reductiontype) {
        case 0:
            reduceFeatureVectorMean(source, target, oldframes, newframes, numfeatures, combine);
            return;
        case 1:
        default:
            reduceFeatureVectorMax(source, target, oldframes, newframes, numfeatures, combine);
            return;
    }
}

int similarityMatrix(int metric, int sizea, int sizeb, int numfeatures, const float* a, const float* b, float* output) {
    switch (metric) {
        case 0:
            return similarityMatrixCosine(sizea, sizeb, numfeatures, a, b, output);
        case 1:
            return similarityMatrixManhattan(sizea, sizeb, numfeatures, a, b, output);
        case 2:
            return similarityMatrixEuclidean(sizea, sizeb, numfeatures, a, b, output);
        default:
            return 1;
    }
}

int similarityMatrixSelf(int metric, int sizea, int numfeatures, const float* a, float* output) {
    switch (metric) {
        case 0:
            return similarityMatrixSelfCosine(sizea, numfeatures, a, output);
        case 1:
            return similarityMatrixSelfManhattan(sizea, numfeatures, a, output);
        case 2:
            return similarityMatrixSelfEuclidean(sizea, numfeatures, a, output);
        default:
            return 1;
    }
}

// Usage: similaritymatrix <metric> <unit> <prepost> <reductiontype> <self> <outputfilename> <inputfilename>
int main(int argc, const char* argv[]) {
    if (argc < 8) {
        std::fprintf(stderr, "Usage: similaritymatrix <metric> <unit> <prepost> <reductiontype> <self> <outputfile> <inputfile>\n");
        return 1;
    }

    std::printf("Calculating Similarity Matrix \n");

    const int metric = std::atoi(argv[1]);
    const int unit = std::atoi(argv[2]);
    const int prepost = std::atoi(argv[3]);
    const int reductiontype = std::atoi(argv[4]);
    const int self = std::atoi(argv[5]);

    if (unit < 1) {
        std::fprintf(stderr, "similaritymatrix: unit must be >= 1\n");
        return 1;
    }

    FILE* fpinput1 = std::fopen(argv[7], "rb");
    if (!fpinput1) {
        std::fprintf(stderr, "similaritymatrix: failed to open input file: %s\n", argv[7]);
        return 1;
    }

    int32_t numcols = 0, numrows = 0, numfeatures = 0;
    if (std::fread(&numcols, sizeof(int32_t), 1, fpinput1) != 1 ||
        std::fread(&numrows, sizeof(int32_t), 1, fpinput1) != 1 ||
        std::fread(&numfeatures, sizeof(int32_t), 1, fpinput1) != 1 ||
        numcols <= 0 || numrows <= 0 || numfeatures <= 0) {
        std::fclose(fpinput1);
        std::fprintf(stderr, "similaritymatrix: invalid input header\n");
        return 1;
    }

    const size_t total1 = static_cast<size_t>(numcols) * static_cast<size_t>(numfeatures);
    std::vector<float> fvs1(total1, 0.0f);
    if (std::fread(fvs1.data(), sizeof(float), total1, fpinput1) != total1) {
        std::fclose(fpinput1);
        std::fprintf(stderr, "similaritymatrix: truncated sequence1\n");
        return 1;
    }

    std::vector<float> fvs2;
    if (self == 0) {
        const size_t total2 = static_cast<size_t>(numrows) * static_cast<size_t>(numfeatures);
        fvs2.resize(total2, 0.0f);
        if (std::fread(fvs2.data(), sizeof(float), total2, fpinput1) != total2) {
            std::fclose(fpinput1);
            std::fprintf(stderr, "similaritymatrix: truncated sequence2\n");
            return 1;
        }
    }
    std::fclose(fpinput1);

    const float* ptr2 = (self == 0) ? fvs2.data() : fvs1.data();

    const int reduced1 = numcols / unit;
    const int reduced2 = numrows / unit;

    std::vector<float> output(static_cast<size_t>(reduced1) * static_cast<size_t>(reduced2), 0.0f);
    int status = 0;

    if (unit == 1) {
        if (self == 1)
            status = similarityMatrixSelf(metric, numcols, numfeatures, fvs1.data(), output.data());
        else
            status = similarityMatrix(metric, numcols, numrows, numfeatures, fvs1.data(), ptr2, output.data());
    } else {
        if (prepost == 0) {
            std::vector<float> fvs1smaller(static_cast<size_t>(reduced1) * static_cast<size_t>(numfeatures), 0.0f);
            reduceFeatureVector(fvs1.data(), fvs1smaller.data(), numcols, reduced1, numfeatures, unit, reductiontype);

            if (self == 0) {
                std::vector<float> fvs2smaller(static_cast<size_t>(reduced2) * static_cast<size_t>(numfeatures), 0.0f);
                reduceFeatureVector(ptr2, fvs2smaller.data(), numrows, reduced2, numfeatures, unit, reductiontype);
                status = similarityMatrix(metric, reduced1, reduced2, numfeatures, fvs1smaller.data(), fvs2smaller.data(), output.data());
            } else {
                status = similarityMatrixSelf(metric, reduced1, numfeatures, fvs1smaller.data(), output.data());
            }
        } else {
            // Post-reduction: compute full matrix first, then downsample into output
            std::vector<float> fullMatrix(static_cast<size_t>(numcols) * static_cast<size_t>(numrows), 0.0f);
            if (self == 1)
                status = similarityMatrixSelf(metric, numcols, numfeatures, fvs1.data(), fullMatrix.data());
            else
                status = similarityMatrix(metric, numcols, numrows, numfeatures, fvs1.data(), ptr2, fullMatrix.data());

            reduceSimilarityMatrix(fullMatrix.data(), output.data(), numcols, reduced1, numrows, reduced2, unit, reductiontype);
        }
    }

    FILE* fpoutput = std::fopen(argv[6], "wb");
    if (!fpoutput) {
        std::fprintf(stderr, "similaritymatrix: failed to open output file: %s\n", argv[6]);
        return 1;
    }

    std::fwrite(output.data(), sizeof(float), output.size(), fpoutput);
    std::fclose(fpoutput);

    return status;
}

void reduceFeatureVectorMean(const float* source, float* target, int /*oldframes*/, int newframes, int numfeatures, int combine) {
    int pos = 0;
    const int posincrement = numfeatures * combine;
    const float mult = 1.0f / static_cast<float>(combine);

    for (int i = 0; i < newframes; ++i) {
        const int newbasepos = i * numfeatures;
        for (int j = 0; j < numfeatures; ++j) {
            const int now = pos + j;
            float sum = 0.0f;
            for (int k = 0; k < combine; ++k) {
                sum += source[now + (k * numfeatures)];
            }
            target[newbasepos + j] = sum * mult;
        }
        pos += posincrement;
    }
}

void reduceFeatureVectorMax(const float* source, float* target, int /*oldframes*/, int newframes, int numfeatures, int combine) {
    int pos = 0;
    const int posincrement = numfeatures * combine;

    for (int i = 0; i < newframes; ++i) {
        const int newbasepos = i * numfeatures;
        for (int j = 0; j < numfeatures; ++j) {
            const int now = pos + j;
            float maxVal = source[now];
            for (int k = 1; k < combine; ++k) {
                float test = source[now + (k * numfeatures)];
                if (test > maxVal) maxVal = test;
            }
            target[newbasepos + j] = maxVal;
        }
        pos += posincrement;
    }
}

int similarityMatrixManhattan(int sizea, int sizeb, int numfeatures, const float* a, const float* b, float* output) {
    const float mult = 1.0f / static_cast<float>(numfeatures);
    for (int i = 0; i < sizea; ++i) {
        const int pos = i * numfeatures;
        const int framepos = i * sizeb;
        for (int j = 0; j < sizeb; ++j) {
            const int pos2 = j * numfeatures;
            float sum = 0.0f;
            for (int k = 0; k < numfeatures; ++k) {
                sum += std::fabs(a[pos + k] - b[pos2 + k]);
            }
            output[framepos + j] = sum * mult;
        }
    }
    return 0;
}

int similarityMatrixSelfManhattan(int sizea, int numfeatures, const float* a, float* output) {
    const float mult = 1.0f / static_cast<float>(numfeatures);
    for (int i = 0; i < sizea; ++i) {
        const int pos = i * numfeatures;
        const int framepos = i * sizea;
        for (int j = i; j < sizea; ++j) {
            const int pos2 = j * numfeatures;
            float sum = 0.0f;
            for (int k = 0; k < numfeatures; ++k) {
                sum += std::fabs(a[pos + k] - a[pos2 + k]);
            }
            sum *= mult;
            output[framepos + j] = sum;
            output[(j * sizea) + i] = sum;
        }
    }
    return 0;
}

int similarityMatrixEuclidean(int sizea, int sizeb, int numfeatures, const float* a, const float* b, float* output) {
    const float mult = 1.0f / std::sqrt(static_cast<float>(numfeatures));
    for (int i = 0; i < sizea; ++i) {
        const int pos = i * numfeatures;
        const int framepos = i * sizeb;
        for (int j = 0; j < sizeb; ++j) {
            const int pos2 = j * numfeatures;
            float sum = 0.0f;
            for (int k = 0; k < numfeatures; ++k) {
                float temp = a[pos + k] - b[pos2 + k];
                sum += temp * temp;
            }
            output[framepos + j] = std::sqrt(sum) * mult;
        }
    }
    return 0;
}

int similarityMatrixSelfEuclidean(int sizea, int numfeatures, const float* a, float* output) {
    const float mult = 1.0f / std::sqrt(static_cast<float>(numfeatures));
    for (int i = 0; i < sizea; ++i) {
        const int pos = i * numfeatures;
        const int framepos = i * sizea;
        for (int j = i; j < sizea; ++j) {
            const int pos2 = j * numfeatures;
            float sum = 0.0f;
            for (int k = 0; k < numfeatures; ++k) {
                float temp = a[pos + k] - a[pos2 + k];
                sum += temp * temp;
            }
            sum = std::sqrt(sum) * mult;
            output[framepos + j] = sum;
            output[(j * sizea) + i] = sum;
        }
    }
    return 0;
}

int similarityMatrixCosine(int sizea, int sizeb, int numfeatures, const float* a, const float* b, float* output) {
    for (int i = 0; i < sizea; ++i) {
        const int pos = i * numfeatures;
        const int framepos = i * sizeb;

        float sum = 0.0f;
        for (int k = 0; k < numfeatures; ++k) {
            float temp = a[pos + k];
            sum += temp * temp;
        }
        const float norm1 = (sum > 0.000001f) ? std::sqrt(sum) : 1.0f;

        for (int j = 0; j < sizeb; ++j) {
            const int pos2 = j * numfeatures;
            float innerproduct = 0.0f;
            sum = 0.0f;
            for (int k = 0; k < numfeatures; ++k) {
                innerproduct += b[pos2 + k] * a[pos + k];
                float temp = b[pos2 + k];
                sum += temp * temp;
            }
            const float norm2 = (sum > 0.000001f) ? std::sqrt(sum) : 1.0f;
            output[framepos + j] = 1.0f - (innerproduct / (norm1 * norm2));
        }
    }
    return 0;
}

int similarityMatrixSelfCosine(int sizea, int numfeatures, const float* a, float* output) {
    for (int i = 0; i < sizea; ++i) {
        const int pos = i * numfeatures;
        const int framepos = i * sizea;

        float sum = 0.0f;
        for (int k = 0; k < numfeatures; ++k) {
            float temp = a[pos + k];
            sum += temp * temp;
        }
        const float norm1 = (sum > 0.000001f) ? std::sqrt(sum) : 1.0f;

        for (int j = i; j < sizea; ++j) {
            const int pos2 = j * numfeatures;
            float innerproduct = 0.0f;
            sum = 0.0f;
            for (int k = 0; k < numfeatures; ++k) {
                innerproduct += a[pos2 + k] * a[pos + k];
                float temp = a[pos2 + k];
                sum += temp * temp;
            }
            const float norm2 = (sum > 0.000001f) ? std::sqrt(sum) : 1.0f;
            sum = 1.0f - (innerproduct / (norm1 * norm2));
            output[framepos + j] = sum;
            output[(j * sizea) + i] = sum;
        }
    }
    return 0;
}

void reduceSimilarityMatrixMean(const float* source, float* target, int /*numcolumnsold*/, int numcolumnsnew, int numrowsold, int numrowsnew, int unit) {
    const float mult = 1.0f / static_cast<float>(unit * unit);
    for (int i = 0; i < numcolumnsnew; ++i) {
        const int newbaseindex = i * numrowsnew;
        const int oldbaseindex = i * unit * numrowsold;
        for (int j = 0; j < numrowsnew; ++j) {
            const int basepos = oldbaseindex + (j * unit);
            float average = 0.0f;
            for (int l = 0; l < unit; ++l) {
                const int reallybase = basepos + (l * numrowsold);
                for (int k = 0; k < unit; ++k) {
                    average += source[reallybase + k];
                }
            }
            target[newbaseindex + j] = average * mult;
        }
    }
}

void reduceSimilarityMatrixMin(const float* source, float* target, int /*numcolumnsold*/, int numcolumnsnew, int numrowsold, int numrowsnew, int unit) {
    for (int i = 0; i < numcolumnsnew; ++i) {
        const int newbaseindex = i * numrowsnew;
        const int oldbaseindex = i * unit * numrowsold;
        for (int j = 0; j < numrowsnew; ++j) {
            const int basepos = oldbaseindex + (j * unit);
            float minVal = 999999.9f;
            for (int l = 0; l < unit; ++l) {
                const int reallybase = basepos + (l * numrowsold);
                for (int k = 0; k < unit; ++k) {
                    float temp = source[reallybase + k];
                    if (temp < minVal) minVal = temp;
                }
            }
            target[newbaseindex + j] = minVal;
        }
    }
}
