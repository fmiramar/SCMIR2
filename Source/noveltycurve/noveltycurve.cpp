// This code is part of SCMIR2 for SuperCollider 3, released under GNU GPL v3.0 (see COPYING).
// Original code by Nick Collins; updated for cross-platform C++17 portability in SCMIR2.

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <vector>

int main(int argc, char* const argv[]) {
    if (argc < 4) {
        std::cerr << "Usage: noveltycurve <kernelsize> <inputfile> <outputfile>\n";
        return 1;
    }

    std::cout << "Calculating Novelty Curve\n";

    FILE* fpinput = std::fopen(argv[2], "rb");
    if (!fpinput) {
        std::cerr << "noveltycurve: failed to open input file: " << argv[2] << "\n";
        return 1;
    }

    int32_t matrixsize = 0;
    int32_t numcols = 0;
    if (std::fread(&matrixsize, sizeof(int32_t), 1, fpinput) != 1 ||
        std::fread(&numcols, sizeof(int32_t), 1, fpinput) != 1 ||
        matrixsize <= 0 || numcols <= 0) {
        std::fclose(fpinput);
        std::cerr << "noveltycurve: invalid input header\n";
        return 1;
    }

    std::vector<float> matrix(static_cast<size_t>(matrixsize), 0.0f);
    size_t readCount = std::fread(matrix.data(), sizeof(float), static_cast<size_t>(matrixsize), fpinput);
    std::fclose(fpinput);
    if (readCount != static_cast<size_t>(matrixsize)) {
        std::cerr << "noveltycurve: truncated matrix payload\n";
        return 1;
    }

    const int kernelsize = std::atoi(argv[1]);
    const int halfkernelsize = kernelsize / 2;
    const int top = numcols - halfkernelsize - 1;

    std::vector<float> output(static_cast<size_t>(numcols), 0.0f);

    for (int i = 0; i < numcols; ++i) {
        if ((i >= halfkernelsize) && (i <= top)) {
            float sum = 0.0f;
            for (int j = (i - halfkernelsize); j < (i + halfkernelsize); ++j) {
                const int colbaseindex = j * numcols;
                for (int k = (j + 1); k <= (i + halfkernelsize); ++k) {
                    sum += matrix[static_cast<size_t>(colbaseindex + k)];
                }
            }
            output[static_cast<size_t>(i)] = sum;
        } else {
            output[static_cast<size_t>(i)] = 0.0f;
        }
    }

    FILE* fpoutput = std::fopen(argv[3], "wb");
    if (!fpoutput) {
        std::cerr << "noveltycurve: failed to open output file: " << argv[3] << "\n";
        return 1;
    }

    std::fwrite(output.data(), sizeof(float), static_cast<size_t>(numcols), fpoutput);
    std::fclose(fpoutput);

    std::cout << "Calculated Novelty Curve\n";
    return 0;
}
