/*
 *  ffnet.h
 *  NeuralNet
 *
 *  Created by Chris Kiefer on 05/11/2007.
 *  Updated for SCMIR2 (GNU GPL v3.0).
 */

#ifndef SCMIR_FFNET_H
#define SCMIR_FFNET_H

class FeedForwardNetwork {
public:
    int nIn = 0, nHidden = 0, nOut = 0;
    double learningRate = 0.05, initWeight = 0.05;

    double* biasH = nullptr;
    double* biasO = nullptr;
    double** weightsH = nullptr;
    double** weightsO = nullptr;
    double* outputH = nullptr;
    double* outputO = nullptr;
    double* dk = nullptr;
    double* dh = nullptr;

    FeedForwardNetwork() = default;
    ~FeedForwardNetwork();

    void clear();
    void init(int nIn, int nHidden, int nOut, double learningRate, double initWeight);
    double* calculate(double* inputs);
    void train1(double* inputs, double* target);
    void train(double** inputs, double** targets, int numTrainingSets, double errorTarget, double maxEpochs);
    void viewNN();
    void dumpNN();
};

#endif
