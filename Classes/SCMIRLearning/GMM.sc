// Gaussian Mixture Model (SCMIR2)
// Calls out to external gmm executable; uses built-in SCMIRMatrix (no external MathLib Quark required)

GMM {
	classvar <modelcount;
	var <numstates;
	var <numfeatures;
	var <>modelpath;
	var <modelnum;
	var <modelloaded;
	var <stateprobs, <meanvectors, <covarmatrices, <covarmatrixinverses, <covarmatrixdeterminants, <covarA;

	*initClass {
		modelcount = 0;
	}

	*new { |numstates, numfeatures|
		^super.new.initGMM(numstates, numfeatures);
	}

	initGMM { |numst, numf|
		numstates = numst;
		numfeatures = numf;
		modelnum = modelcount;
		modelcount = modelcount + 1;
		modelpath = SCMIR.getTempDir +/+ ("gmmmodel" ++ modelnum);
		modelloaded = false;
	}

	train { |data|
		var file;
		var inputPath = SCMIR.getTempDir +/+ ("gmminput" ++ modelnum);

		file = File(inputPath, "w");
		numfeatures = data[0].size;

		data.do { |row|
			(row.size - 1).do { |i|
				file.write((row[i].asString) ++ " ");
			};
			file.write((row.last.asString) ++ "\n");
		};
		file.close;

		SCMIR.external([SCMIR.executablePath("gmm"), 0, numstates, inputPath, modelpath]);
		SCMIR.safeDelete(inputPath);
	}

	loadModel {
		var data;
		var indexbase = 0;

		data = FileReader.read(modelpath, skipBlanks: true);
		if(data.isNil or: { data.isEmpty }) {
			Error("GMM:loadModel failed to read model file '%'".format(modelpath)).throw;
		};

		// Strip any trailing empty string tokens produced by trailing spaces
		data = data.collect { |array|
			if(array.notEmpty and: { array.last.asString.isEmpty }) {
				array.copyRange(0, array.size - 2)
			} {
				array
			}
		};

		numfeatures = data[0][0].asInteger;
		numstates = data[0][1].asInteger;
		stateprobs = data[1].asFloat;

		meanvectors = nil ! numstates;
		covarmatrices = { SCMIRMatrix.newClear(numfeatures, numfeatures) } ! numstates;
		covarmatrixinverses = { SCMIRMatrix.newClear(numfeatures, numfeatures) } ! numstates;
		covarmatrixdeterminants = 0 ! numstates;
		covarA = { SCMIRMatrix.newClear(numfeatures, numfeatures) } ! numstates;

		numstates.do { |i|
			meanvectors[i] = data[2 + i].asFloat;
		};

		numstates.do { |i|
			var matrixnow = covarmatrices[i];
			indexbase = 2 + numstates + (i * numfeatures);
			numfeatures.do { |j|
				matrixnow.putCol(j, data[indexbase + j].asFloat);
			};
		};

		indexbase = 2 + numstates + (numstates * numfeatures);

		numstates.do { |i|
			var matrixnow = covarmatrixinverses[i];
			var test = data[indexbase][0].asInteger;

			if(test == 1) {
				covarmatrixdeterminants[i] = (data[indexbase][1]).asFloat;
				indexbase = indexbase + 1;
				numfeatures.do { |j|
					matrixnow.putCol(j, data[indexbase + j].asFloat);
				};
				indexbase = indexbase + numfeatures;
			} {
				indexbase = indexbase + 1;
			};
		};

		numstates.do { |i|
			var matrixnow = covarA[i];
			numfeatures.do { |j|
				matrixnow.putCol(j, data[indexbase + j].asFloat);
			};
			indexbase = indexbase + numfeatures;
		};

		modelloaded = true;
	}

	generate {
		var randomvector = SCMIRMatrix.withFlatArray(numfeatures, 1, { gauss(0.0, 1.0) } ! numfeatures);
		var whichstate = (0 .. (numstates - 1)).wchoose(stateprobs);
		var a = covarA[whichstate];

		^(meanvectors[whichstate] + ((a * randomvector).getCol(0)))
	}

	test { |input, outputscore = false|
		var file;
		var result = 0;
		var bestscore = -1.0;
		var testInPath, testOutPath;

		if(input.size != numfeatures) {
			("GMM:test input vector not same number of dimensions as model; GMM expects " ++ numfeatures).postln;
			^nil
		};

		if(modelloaded) {
			numstates.do { |i|
				var scorenow = 0.0;
				var diff, vec;

				if(covarmatrixdeterminants[i] != 0) {
					diff = input - meanvectors[i];
					vec = SCMIRMatrix.withFlatArray(numfeatures, 1, diff);
					scorenow = covarmatrixinverses[i] * vec;
					scorenow = ((vec.flop) * scorenow).at(0, 0);
					scorenow = exp(-0.5 * scorenow) / sqrt((2pi ** numfeatures) * (covarmatrixdeterminants[i].abs));
					if(scorenow < 1e-40) { scorenow = 1e-40 };

					if(scorenow > bestscore) {
						bestscore = scorenow;
						result = i;
					};
				};
			};

			if(outputscore) {
				^[result, bestscore]
			};
		} {
			testInPath = SCMIR.getTempDir +/+ ("gmmtest" ++ modelnum);
			testOutPath = SCMIR.getTempDir +/+ ("gmmoutput" ++ modelnum);

			file = SCMIRFile(testInPath, "wb");
			file.writeLE(FloatArray.newFrom(input));
			file.close;

			SCMIR.external([SCMIR.executablePath("gmm"), 1, modelpath, testInPath, testOutPath]);

			file = SCMIRFile(testOutPath, "rb");
			if(file.isOpen.not) {
				Error("GMM:test failed to open output '%'".format(testOutPath)).throw;
			};
			result = file.getInt32LE();
			file.close;

			SCMIR.safeDelete(testInPath);
			SCMIR.safeDelete(testOutPath);
		};

		^result
	}
}
