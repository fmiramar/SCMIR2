/*
 *  main.cpp
 *  NeuralNet
 *
 *  Created by Chris Kiefer on 05/11/2007.
 *  Updated for ISO C++17 and cross-platform file I/O in SCMIR2.
 *  Released under GNU GPL v3.0 (see COPYING).
 */

#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>
#include "ffnet.h"

using namespace std;

FeedForwardNetwork* net = nullptr;

template <class T>
bool from_string(T& t, const std::string& s, std::ios_base& (*f)(std::ios_base&)) {
    std::istringstream iss(s);
    return !(iss >> f >> t).fail();
}

void init(istream& in, int getInitWeight) {
    string input;
    int nIn = 0, nHidden = 0, nOut = 0;
    double learningRate = 0.05, initWeight = 1.0;

    if (!(in >> input) || !from_string<int>(nIn, input, std::dec)) throw runtime_error("invalid nIn");
    if (!(in >> input) || !from_string<int>(nHidden, input, std::dec)) throw runtime_error("invalid nHidden");
    if (!(in >> input) || !from_string<int>(nOut, input, std::dec)) throw runtime_error("invalid nOut");
    if (!(in >> input) || !from_string<double>(learningRate, input, std::dec)) throw runtime_error("invalid learningRate");
    if (getInitWeight == 1) {
        if (!(in >> input) || !from_string<double>(initWeight, input, std::dec)) throw runtime_error("invalid initWeight");
    }

    net->init(nIn, nHidden, nOut, learningRate, initWeight);
    cout << "initialised\n";
}

void calculate(istream& in) {
    string input;
    vector<double> inputs(static_cast<size_t>(net->nIn));
    for (int i = 0; i < net->nIn; i++) {
        if (!(in >> input) || !from_string<double>(inputs[static_cast<size_t>(i)], input, std::dec)) {
            throw runtime_error("invalid input value");
        }
    }
    cout << "calculating...\n";

    double* result = net->calculate(inputs.data());

    cout << "Result: [";
    for (int i = 0; i < net->nOut; i++) {
        cout << (i > 0 ? "," : "") << result[i];
    }
    cout << "]" << endl;
}

void train1(istream& in) {
    string input;
    vector<double> inputs(static_cast<size_t>(net->nIn));
    for (int i = 0; i < net->nIn; i++) {
        if (!(in >> input) || !from_string<double>(inputs[static_cast<size_t>(i)], input, std::dec)) {
            throw runtime_error("invalid train1 input");
        }
    }
    vector<double> targets(static_cast<size_t>(net->nOut));
    for (int i = 0; i < net->nOut; i++) {
        if (!(in >> input) || !from_string<double>(targets[static_cast<size_t>(i)], input, std::dec)) {
            throw runtime_error("invalid train1 target");
        }
    }

    cout << "training...\n";
    net->train1(inputs.data(), targets.data());
    cout << "trained\n";
}

void train(istream& in) {
    string input;
    int sets = 0, maxEpochs = 0;
    double errorTarget = 0.0;
    if (!(in >> input) || !from_string<int>(maxEpochs, input, std::dec)) throw runtime_error("invalid maxEpochs");
    if (!(in >> input) || !from_string<double>(errorTarget, input, std::dec)) throw runtime_error("invalid errorTarget");
    if (!(in >> input) || !from_string<int>(sets, input, std::dec)) throw runtime_error("invalid sets");

    double** inputs = new double*[sets];
    double** targets = new double*[sets];

    for (int set = 0; set < sets; set++) {
        double* inputVector = new double[net->nIn];
        inputs[set] = inputVector;
        for (int i = 0; i < net->nIn; i++) {
            if (!(in >> input) || !from_string<double>(inputVector[i], input, std::dec)) {
                throw runtime_error("invalid training input");
            }
        }

        double* targetVector = new double[net->nOut];
        targets[set] = targetVector;
        for (int i = 0; i < net->nOut; i++) {
            if (!(in >> input) || !from_string<double>(targetVector[i], input, std::dec)) {
                throw runtime_error("invalid training target");
            }
        }
    }

    cout << "training...\n";
    net->train(inputs, targets, sets, errorTarget, maxEpochs);
    cout << "trained\n";

    for (int set = 0; set < sets; set++) {
        delete[] inputs[set];
        delete[] targets[set];
    }
    delete[] inputs;
    delete[] targets;
}

void setNet(istream& in, bool quietLoad) {
    init(in, 0);
    string input;
    double val = 0.0;
    if (!quietLoad) cout << "Loading network values\n";
    for (int i = 0; i < net->nHidden; i++) {
        for (int j = 0; j < net->nIn; j++) {
            if (!(in >> input) || !from_string<double>(val, input, std::dec)) throw runtime_error("invalid weightH");
            net->weightsH[i][j] = val;
            if (!quietLoad) cout << val << endl;
        }
    }
    for (int i = 0; i < net->nHidden; i++) {
        if (!(in >> input) || !from_string<double>(val, input, std::dec)) throw runtime_error("invalid biasH");
        net->biasH[i] = val;
        if (!quietLoad) cout << val << endl;
    }
    for (int i = 0; i < net->nOut; i++) {
        for (int j = 0; j < net->nHidden; j++) {
            if (!(in >> input) || !from_string<double>(val, input, std::dec)) throw runtime_error("invalid weightO");
            net->weightsO[i][j] = val;
            if (!quietLoad) cout << val << endl;
        }
    }
    for (int i = 0; i < net->nOut; i++) {
        if (!(in >> input) || !from_string<double>(val, input, std::dec)) throw runtime_error("invalid biasO");
        net->biasO[i] = val;
        if (!quietLoad) cout << val << endl;
    }
    if (!quietLoad) {
        cout << "Loaded\n";
        net->viewNN();
    }
}

static void dumpToStream(ostream& out) {
    for (int i = 0; i < net->nHidden; i++) {
        for (int j = 0; j < net->nIn; j++) {
            out << setprecision(15) << net->weightsH[i][j] << '\n';
        }
    }
    for (int i = 0; i < net->nHidden; i++) {
        out << setprecision(15) << net->biasH[i] << '\n';
    }
    for (int i = 0; i < net->nOut; i++) {
        for (int j = 0; j < net->nHidden; j++) {
            out << setprecision(15) << net->weightsO[i][j] << '\n';
        }
    }
    for (int i = 0; i < net->nOut; i++) {
        out << setprecision(15) << net->biasO[i] << '\n';
    }
}

// Supports both interactive stdin/stdout (NeuralNet) and file mode (NeuralNet <cmd_file> [dump_out_file])
int main(int argc, char* const argv[]) {
    std::cout << "Neural Network v0.2\n";
    net = new FeedForwardNetwork;

    ifstream fileIn;
    istream* inPtr = &cin;
    const bool hasInputFile = (argc >= 2);
    const bool hasDumpFile = (argc >= 3);

    if (hasInputFile) {
        fileIn.open(argv[1]);
        if (!fileIn.is_open()) {
            cerr << "NeuralNet: failed to open command file: " << argv[1] << "\n";
            delete net;
            return 1;
        }
        inPtr = &fileIn;
    }

    try {
        string cmd;
        while (*inPtr >> cmd) {
            if (cmd == "quit") {
                break;
            } else if (cmd == "init") {
                init(*inPtr, 1);
            } else if (cmd == "calc") {
                calculate(*inPtr);
            } else if (cmd == "train1") {
                train1(*inPtr);
            } else if (cmd == "train") {
                train(*inPtr);
            } else if (cmd == "set") {
                setNet(*inPtr, hasDumpFile);
            } else if (cmd == "view") {
                net->viewNN();
            } else if (cmd == "dump") {
                if (hasDumpFile) {
                    ofstream dumpOut(argv[2]);
                    if (!dumpOut.is_open()) {
                        throw runtime_error("failed to open dump output file");
                    }
                    dumpToStream(dumpOut);
                } else {
                    net->dumpNN();
                }
            } else {
                cout << "Sorry i don't understand\n";
            }
        }
    } catch (const exception& e) {
        cerr << "NeuralNet error: " << e.what() << "\n";
        delete net;
        return 1;
    }

    delete net;
    return 0;
}
