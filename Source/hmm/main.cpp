// This code is part of SCMIR2 for SuperCollider 3, released under GNU GPL v3.0 (see COPYING).
// Non-DHMM code by Nick Collins; DHMM by Daniel Roggen (BSD-2-Clause, see dhmm.h).
// Updated for cross-platform C++17 portability in SCMIR2.

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <vector>
#include "dhmm.h"

// Mode 0 (create & train): 0 <numstates> <numsymbols> <input_file> <out_model_file> <numiterations>
// Mode 1 (generate):       1 <model_file> <steps> <output_file>
// Mode 2 (Viterbi):        2 <model_file> <input_file> <output_file>
// Mode 3 (probability):    3 <model_file> <input_file> <output_file>

int main(int argc, char* const argv[]) {
    if (argc < 5) {
        std::cerr << "hmm: insufficient arguments\n";
        return 1;
    }

    const int calltype = std::atoi(argv[1]);
    DHMM* hmm = nullptr;

    if (calltype == 0) {
        if (argc < 7) {
            std::cerr << "Usage: hmm 0 <numstates> <numsymbols> <input_file> <model_file> <numiterations>\n";
            return 1;
        }
        const int numstates = std::atoi(argv[2]);
        const int numsymbols = std::atoi(argv[3]);

        hmm = new DHMM(numstates, numsymbols);
        std::cout << "Learning the HMM model" << std::endl;

        FILE* fpinput = std::fopen(argv[4], "rb");
        if (!fpinput) {
            std::cerr << "hmm: failed to open training file: " << argv[4] << "\n";
            delete hmm;
            return 1;
        }

        int32_t numsequences = 0;
        if (std::fread(&numsequences, sizeof(int32_t), 1, fpinput) != 1 || numsequences < 0) {
            std::fclose(fpinput);
            delete hmm;
            return 1;
        }

        std::vector<Observation> obsinput;
        obsinput.reserve(static_cast<size_t>(numsequences));

        for (int32_t i = 0; i < numsequences; ++i) {
            int32_t seqlength = 0;
            if (std::fread(&seqlength, sizeof(int32_t), 1, fpinput) != 1 || seqlength < 0) {
                std::fclose(fpinput);
                delete hmm;
                return 1;
            }
            std::vector<uint32_t> raw(static_cast<size_t>(seqlength), 0u);
            if (seqlength > 0 &&
                std::fread(raw.data(), sizeof(uint32_t), static_cast<size_t>(seqlength), fpinput) != static_cast<size_t>(seqlength)) {
                std::fclose(fpinput);
                delete hmm;
                return 1;
            }
            Observation vec(raw.begin(), raw.end());
            obsinput.push_back(std::move(vec));
        }
        std::fclose(fpinput);

        const int nStates = static_cast<int>(hmm->GetNumStates());
        for (int k = 0; k < nStates; ++k) {
            hmm->GetState(static_cast<unsigned>(k)).Initialise();
        }

        const int numiterations = std::atoi(argv[6]);
        if (!obsinput.empty()) {
            hmm->BaumWelch(obsinput, static_cast<unsigned>(std::max(1, numiterations)));
        }

        std::cout << "saving the result to " << argv[5] << std::endl;
        hmm->Save(argv[5]);
        std::cout << "ok" << std::endl;
    } else if (calltype == 1) {
        hmm = new DHMM(1, 1);
        hmm->Load(argv[2]);

        const int steps = std::atoi(argv[3]);
        Observation obs = hmm->GenerateSequence(steps);

        FILE* fpoutput = std::fopen(argv[4], "wb");
        if (!fpoutput) {
            std::cerr << "hmm: failed to open output file: " << argv[4] << "\n";
            delete hmm;
            return 1;
        }

        int32_t size = static_cast<int32_t>(obs.size());
        std::fwrite(&size, sizeof(int32_t), 1, fpoutput);
        for (Symbol sym : obs) {
            int32_t val = static_cast<int32_t>(sym);
            std::fwrite(&val, sizeof(int32_t), 1, fpoutput);
        }
        std::fclose(fpoutput);
    } else if (calltype == 2) {
        hmm = new DHMM(1, 1);
        hmm->Load(argv[2]);

        FILE* fpinput = std::fopen(argv[3], "rb");
        if (!fpinput) {
            std::cerr << "hmm: failed to open input file: " << argv[3] << "\n";
            delete hmm;
            return 1;
        }

        int32_t seqlength = 0;
        if (std::fread(&seqlength, sizeof(int32_t), 1, fpinput) != 1 || seqlength < 0) {
            std::fclose(fpinput);
            delete hmm;
            return 1;
        }
        std::vector<uint32_t> raw(static_cast<size_t>(seqlength), 0u);
        if (seqlength > 0) {
            std::fread(raw.data(), sizeof(uint32_t), static_cast<size_t>(seqlength), fpinput);
        }
        std::fclose(fpinput);

        Observation vec(raw.begin(), raw.end());
        Observation obs = hmm->GetProbableStateSequence(vec);

        FILE* fpoutput = std::fopen(argv[4], "wb");
        if (!fpoutput) {
            std::cerr << "hmm: failed to open output file: " << argv[4] << "\n";
            delete hmm;
            return 1;
        }

        int32_t size = static_cast<int32_t>(obs.size());
        std::fwrite(&size, sizeof(int32_t), 1, fpoutput);
        for (Symbol sym : obs) {
            int32_t val = static_cast<int32_t>(sym);
            std::fwrite(&val, sizeof(int32_t), 1, fpoutput);
        }
        std::fclose(fpoutput);
    } else if (calltype == 3) {
        hmm = new DHMM(1, 1);
        hmm->Load(argv[2]);

        FILE* fpinput = std::fopen(argv[3], "rb");
        if (!fpinput) {
            std::cerr << "hmm: failed to open input file: " << argv[3] << "\n";
            delete hmm;
            return 1;
        }

        int32_t seqlength = 0;
        if (std::fread(&seqlength, sizeof(int32_t), 1, fpinput) != 1 || seqlength < 0) {
            std::fclose(fpinput);
            delete hmm;
            return 1;
        }
        std::vector<uint32_t> raw(static_cast<size_t>(seqlength), 0u);
        if (seqlength > 0) {
            std::fread(raw.data(), sizeof(uint32_t), static_cast<size_t>(seqlength), fpinput);
        }
        std::fclose(fpinput);

        Observation vec(raw.begin(), raw.end());
        double prob = hmm->GetObservationSequenceProbability(vec);

        FILE* fpoutput = std::fopen(argv[4], "wb");
        if (!fpoutput) {
            std::cerr << "hmm: failed to open output file: " << argv[4] << "\n";
            delete hmm;
            return 1;
        }
        std::fwrite(&prob, sizeof(double), 1, fpoutput);
        std::fclose(fpoutput);
    }

    delete hmm;
    return 0;
}
