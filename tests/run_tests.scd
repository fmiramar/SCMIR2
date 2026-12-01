// Comprehensive headless end-to-end test suite for SCMIR2
// Run via: sclang tests/run_tests.scd (when SCMIR2 is installed in Extensions/Quarks)

(
var failures = List[];
var passCount = 0;
var assert = { |cond, label|
	if(cond.value) {
		passCount = passCount + 1;
		("[PASS] " ++ label).postln;
	} {
		failures.add(label);
		("[FAIL] " ++ label).postln;
	};
};

{
	var wavPath = Platform.resourceDir +/+ "sounds/a11wlk01.wav";
	var e, e2, m, mPost, dtwRes, nov, sections;
	var parCond, parDurations, parOutput;
	var gmm, gmmData, predExt, predLocal, genVec, reconA;
	var hmm, hmmGen, hmmVit, hmmProb;
	var nn, xorSet, out00, out01, out10, out11, nnSavePath, nn2;
	var live, def, resp, liveSavePath, live2;
	var zPath, loadedE;
	var t0 = Main.elapsedTime;

	"=== SCMIR2 End-to-End Verification Suite ===".postln;
	["Platform:", thisProcess.platform.name, "Subdir:", SCMIR.platformExecSubdir, "CPUs:", SCMIR.numcpus, "TempDir:", SCMIR.tempdir].postln;

	// 1. Platform & executable discovery
	assert.({ SCMIR.numcpus >= 1 }, "SCMIR.numcpus >= 1 on current platform");
	assert.({ File.exists(SCMIR.tempdir) }, "SCMIR.tempdir exists");
	["noveltycurve", "similaritymatrix", "gmm", "hmm", "NeuralNet"].do { |bin|
		var p = SCMIR.executablePath(bin);
		assert.({ File.exists(p) }, "Executable resolved: " ++ bin ++ " -> " ++ p);
	};

	// 2. Single-file feature extraction + CustomFeature + relative resource path
	e = SCMIRAudioFile("sounds/a11wlk01.wav", [
		[MFCC, 13],
		[Chromagram, 12],
		Loudness,
		SpecCentroid,
		[\CustomFeature, { |in, trig| Latch.kr(RunningSum.rms(in, 1024), trig) }, 1]
	]);
	assert.({ e.valid }, "SCMIRAudioFile opened sounds/a11wlk01.wav");
	e.extractFeatures();
	assert.({ (e.numframes > 150) and: { e.numfeatures == 28 } }, "extractFeatures produced expected frames & 28 features");
	assert.({ e.featuredata.every(_.isNaN.not) }, "featuredata contains no NaNs");

	// 3. Normalization modes (standardize=1, robust IQR=2, quantile=-8) & ZArchive save/load
	e2 = SCMIRAudioFile(wavPath, [[MFCC, 5], Loudness], 2);
	e2.extractFeatures();
	assert.({ e2.featuredata.size == (e2.numframes * 6) }, "Robust IQR normalization (mode 2) succeeded without MathLib");

	e2 = SCMIRAudioFile(wavPath, [[MFCC, 5], Loudness], -8);
	e2.extractFeatures();
	assert.({ e2.featuredata.every { |v| (v >= 0.0) and: { v <= 1.0 } } }, "Quantile normalization (mode -8) succeeded without MathLib");

	zPath = SCMIR.getTempDir +/+ "test_audiofile.scmirZ";
	e.save(zPath);
	loadedE = SCMIRAudioFile.newFromZ(zPath);
	assert.({ (loadedE.numframes == e.numframes) and: { loadedE.featuredata == e.featuredata } }, "SCMIRZArchive save/load roundtrip");
	SCMIR.safeDelete(zPath);

	// 4. Beats & Onsets extraction + segment gathering
	e.extractOnsets();
	assert.({ e.numonsets > 0 }, "extractOnsets detected onsets (" ++ e.numonsets ++ ")");
	assert.({ e.gatherFeaturesByOnsets(false, 0).size == (e.numonsets * e.numfeatures) }, "gatherFeaturesByOnsets mean summary");
	assert.({ e.gatherFeaturesByOnsets(false, 3).size == (e.numonsets * e.numfeatures) }, "gatherFeaturesByOnsets stddev summary");
	assert.({ e.gatherFeaturesByOnsets(false, 4).size == (e.numonsets * e.numfeatures) }, "gatherFeaturesByOnsets median summary");

	e.extractBeats();
	assert.({ e.numbeats >= 0 }, "extractBeats completed (" ++ e.numbeats ++ " beats)");

	// 5. Parallel batch extraction & global feature norms (mode 0 and mode 2)
	parCond = Condition(false);
	SCMIR.batchExtractParallel([wavPath, wavPath], [[MFCC, 8], [Chromagram, 12]], true, false, 0,
		oncompletion: { |durations, output|
			parDurations = durations;
			parOutput = output;
			parCond.test = true;
			parCond.signal;
		}
	);
	parCond.wait;
	assert.({ (parDurations.size == 2) and: { parOutput[0][0].size == 20 } }, "SCMIR.batchExtractParallel across CPU cores");

	SCMIR.findGlobalFeatureNorms([wavPath, wavPath], [[MFCC, 4], Loudness], 2);
	assert.({ SCMIR.globalfeaturenorms.notNil and: { SCMIR.globalfeaturenorms[0].size == 5 } }, "SCMIR.findGlobalFeatureNorms IQR mode");

	// 6. SimilarityMatrix (pre-reduction & post-reduction!), DTW, Novelty, findSections
	m = e.similarityMatrix(2, 2, 0, 0); // unit=2, Euclidean, prepost=0 (pre), mean
	assert.({ m.matrix.size == (m.reducedrows * m.reducedcolumns) }, "SimilarityMatrix pre-reduction calculated");

	mPost = e.similarityMatrix(2, 0, 1, 0); // unit=2, Cosine, prepost=1 (post - previously segfaulted!), mean
	assert.({ mPost.matrix.size == (mPost.reducedrows * mPost.reducedcolumns) and: { mPost.matrix.every(_.isNaN.not) } }, "SimilarityMatrix post-reduction (prepost=1) calculated without segfault");

	dtwRes = m.dtw(8);
	assert.({ dtwRes.notNil and: { dtwRes[1].notEmpty } }, "DTW path calculated");

	nov = m.novelty(8);
	assert.({ nov.size == m.reducedcolumns }, "Novelty curve calculated");

	sections = e.findSections(0, 2, 10);
	assert.({ sections.isKindOf(SequenceableCollection) }, "findSections completed");

	// 7. GMM (external C++17 EM + SCMIRMatrix loadModel/test/generate)
	gmmData = Array.fill(60, { |i|
		if(i < 30, { [0.1 + (0.03.rand2), 0.15 + (0.03.rand2), 0.2 + (0.03.rand2)] }, { [0.85 + (0.03.rand2), 0.9 + (0.03.rand2), 0.8 + (0.03.rand2)] })
	});
	gmm = GMM(2, 3);
	gmm.train(gmmData);
	predExt = [gmm.test([0.1, 0.15, 0.2]), gmm.test([0.85, 0.9, 0.8])];
	assert.({ predExt[0] != predExt[1] }, "GMM external C++ classification separates clusters (" ++ predExt ++ ")");

	gmm.loadModel;
	predLocal = [gmm.test([0.1, 0.15, 0.2]), gmm.test([0.85, 0.9, 0.8])];
	assert.({ predLocal == predExt }, "GMM in-sclang SCMIRMatrix test matches external C++ test");

	genVec = gmm.generate;
	assert.({ genVec.size == 3 and: { genVec.every(_.isNaN.not) } }, "GMM.generate sampled valid vector");

	reconA = gmm.covarA[0] * (gmm.covarA[0].flop);
	assert.({ (reconA.at(0, 0) - gmm.covarmatrices[0].at(0, 0)).abs < 1e-3 }, "Jacobi covarA * covarA^T reconstructs covarmatrix[0]");
	SCMIR.safeDelete(gmm.modelpath);

	// 8. HMM (train, generate, Viterbi, probability)
	hmm = HMM(2, 3);
	hmm.train([[0, 0, 0, 1, 2, 2], [0, 0, 1, 2, 2, 2]], 10);
	hmmGen = hmm.generate(8);
	hmmVit = hmm.mostprobablestatesequence([0, 0, 1, 2, 2]);
	hmmProb = hmm.probability([0, 0, 1, 2, 2]);
	assert.({ (hmmGen.size == 8) and: { hmmVit.size == 5 } and: { hmmProb > 0.0 } }, "HMM train, generate, Viterbi & probability");
	SCMIR.safeDelete(hmm.modelpath);

	// 9. NeuralNet (trainExt C++17 file mode + save/load)
	nn = NeuralNet(2, 4, 1, 0.5, 0.5);
	xorSet = [
		[[0.0, 0.0], [0.0]],
		[[0.0, 1.0], [1.0]],
		[[1.0, 0.0], [1.0]],
		[[1.0, 1.0], [0.0]]
	];
	nn.trainExt(xorSet, 0.01, 4000);
	out00 = nn.calculate([0.0, 0.0])[0];
	out01 = nn.calculate([0.0, 1.0])[0];
	out10 = nn.calculate([1.0, 0.0])[0];
	out11 = nn.calculate([1.0, 1.0])[0];
	assert.({ (out00 < 0.25) and: { out01 > 0.75 } and: { out10 > 0.75 } and: { out11 < 0.25 } },
		"NeuralNet.trainExt learned XOR (" ++ [out00, out01, out10, out11].round(0.001) ++ ")");

	nnSavePath = SCMIR.getTempDir +/+ "test_nn.scmirZ";
	nn.save(nnSavePath);
	nn2 = NeuralNet(2, 4, 1);
	nn2.load(nnSavePath);
	assert.({ (nn2.calculate([0.0, 1.0])[0] - out01).abs < 1e-6 }, "NeuralNet save/load roundtrip");
	SCMIR.safeDelete(nnSavePath);

	// 10. SCMIRLive (SynthDef + OSCFunc responder + save/load)
	live = SCMIRLive(e);
	def = live.createSynthDef;
	resp = live.createResponder({ |msg| msg });
	assert.({ def.notNil and: { resp.isKindOf(OSCFunc) } }, "SCMIRLive uses OSCFunc without deprecation warnings");
	live.removeResponder;
	liveSavePath = SCMIR.getTempDir +/+ "test_live.scmirZ";
	live.save(liveSavePath);
	live2 = SCMIRLive.newFromFile(liveSavePath);
	assert.({ live2.numfeatures == e.numfeatures }, "SCMIRLive save/load roundtrip");
	SCMIR.safeDelete(liveSavePath);

	("=============================================").postln;
	("Total Passed: % | Failed: % | Time: %s".format(passCount, failures.size, (Main.elapsedTime - t0).round(0.01))).postln;
	if(failures.notEmpty) {
		("Failures: " ++ failures).postln;
		1.exit;
	};
	0.exit;
}.fork;
)
