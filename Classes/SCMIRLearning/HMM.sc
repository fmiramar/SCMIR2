// Hidden Markov Model for discrete observation symbols (SCMIR2)

HMM {
	classvar <modelcount;
	var <numstates;
	var <numsymbols;
	var <>modelpath;
	var <modelnum;

	*initClass {
		modelcount = 0;
	}

	*new { |numstates, numsymbols|
		^super.new.initHMM(numstates, numsymbols);
	}

	initHMM { |numst, numsym|
		numstates = numst;
		numsymbols = numsym;
		modelnum = modelcount;
		modelcount = modelcount + 1;
		modelpath = SCMIR.getTempDir +/+ ("hmmmodel" ++ modelnum);
	}

	train { |observations, numiterations = 5|
		var file;
		var inPath = SCMIR.getTempDir +/+ ("hmminput" ++ modelnum);

		if(observations.isArray) {
			file = SCMIRFile(inPath, "wb");
			file.putInt32LE(observations.size);

			observations.do { |sequence|
				file.putInt32LE(sequence.size);
				sequence.do { |val|
					file.putInt32LE(val.asInteger);
				};
			};
			file.close;

			SCMIR.external([SCMIR.executablePath("hmm"), 0, numstates, numsymbols, inPath, modelpath, numiterations]);
			SCMIR.safeDelete(inPath);
		};
	}

	generate { |length = 10|
		var result, file;
		var outPath = SCMIR.getTempDir +/+ ("hmmoutput" ++ modelnum);

		SCMIR.external([SCMIR.executablePath("hmm"), 1, modelpath, length, outPath]);

		file = SCMIRFile(outPath, "rb");
		if(file.isOpen.not) {
			Error("HMM:generate failed to open '%'".format(outPath)).throw;
		};

		length = file.getInt32LE();
		result = List[];
		length.do {
			result.add(file.getInt32LE());
		};
		file.close;
		SCMIR.safeDelete(outPath);

		^result
	}

	mostprobablestatesequence { |observationsequence|
		var result, file, length;
		var inPath = SCMIR.getTempDir +/+ ("hmminput" ++ modelnum);
		var outPath = SCMIR.getTempDir +/+ ("hmmoutput" ++ modelnum);

		if(observationsequence.isArray) {
			file = SCMIRFile(inPath, "wb");
			file.putInt32LE(observationsequence.size);
			observationsequence.do { |val|
				file.putInt32LE(val.asInteger);
			};
			file.close;

			SCMIR.external([SCMIR.executablePath("hmm"), 2, modelpath, inPath, outPath]);

			file = SCMIRFile(outPath, "rb");
			if(file.isOpen.not) {
				Error("HMM:mostprobablestatesequence failed to open '%'".format(outPath)).throw;
			};

			length = file.getInt32LE();
			result = List[];
			length.do {
				result.add(file.getInt32LE());
			};
			file.close;

			SCMIR.safeDelete(inPath);
			SCMIR.safeDelete(outPath);
		};

		^result
	}

	probability { |observationsequence|
		var result, file;
		var inPath = SCMIR.getTempDir +/+ ("hmminput" ++ modelnum);
		var outPath = SCMIR.getTempDir +/+ ("hmmoutput" ++ modelnum);

		if(observationsequence.isArray) {
			file = SCMIRFile(inPath, "wb");
			file.putInt32LE(observationsequence.size);
			observationsequence.do { |val|
				file.putInt32LE(val.asInteger);
			};
			file.close;

			SCMIR.external([SCMIR.executablePath("hmm"), 3, modelpath, inPath, outPath]);

			file = SCMIRFile(outPath, "rb");
			if(file.isOpen.not) {
				Error("HMM:probability failed to open '%'".format(outPath)).throw;
			};

			result = file.getDoubleLE();
			file.close;

			SCMIR.safeDelete(inPath);
			SCMIR.safeDelete(outPath);
		};

		^result
	}
}
