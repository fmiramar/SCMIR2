// Create novelty curve using similarity matrix (self-similarity checkerboard kernel)

+ SCMIRSimilarityMatrix {

	novelty { |kernelsize = 10|
		var file;
		var numcols;
		var noveltycurve;
		var data;
		var outputfilename, inputfilename;

		data = matrix;

		if(matrix.isNil) {
			"SCMIRAudioFile:novelty: no similarity matrix calculated".postln;
			^nil
		};

		if(reducedcolumns != reducedrows) {
			"SCMIRAudioFile:novelty: similarity matrix not square".postln;
			^nil
		};

		numcols = reducedcolumns;

		inputfilename = SCMIR.getTempDir +/+ "noveltyinput";
		outputfilename = SCMIR.getTempDir +/+ "noveltyoutput";

		file = SCMIRFile(inputfilename, "wb");
		file.putInt32LE(data.size);
		file.putInt32LE(numcols);
		file.writeLE(data);
		file.close;

		SCMIR.external([SCMIR.executablePath("noveltycurve"), kernelsize, inputfilename, outputfilename]);

		file = SCMIRFile(outputfilename, "rb");
		if(file.isOpen.not) {
			Error("SCMIRSimilarityMatrix:novelty failed to open '%'".format(outputfilename)).throw;
		};

		noveltycurve = FloatArray.newClear(numcols);
		file.readLE(noveltycurve);

		file.close;
		SCMIR.safeDelete(inputfilename);
		SCMIR.safeDelete(outputfilename);

		^noveltycurve
	}
}
