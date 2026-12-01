// Cross-platform MP3 fallback decoder for SCMIR2 (used only if libsndfile lacks native MPEG support)

+ SCMIRAudioFile {

	resolveMP3 { |inputfilename, usehash = false, nonunique = true|
		var outputfilename;
		var inputprefix;
		var lameExe;

		lameExe = SCMIR.findLame;
		if(lameExe.isNil) {
			Error(
				"SCMIRAudioFile: SoundFile could not read '%' natively and 'lame' was not found on PATH (or SCMIR.lamelocation).".format(inputfilename)
			).throw;
		};

		inputprefix = PathName(inputfilename).fileNameWithoutExtension;
		outputfilename = SCMIR.getTempDir +/+ (inputprefix ++ ".wav");

		if(usehash) {
			outputfilename = SCMIR.getTempDir +/+ ("sc3mp3read-" ++ (this.hash) ++ ".wav");
		};

		if(nonunique) {
			outputfilename = SCMIR.getTempDir +/+ ("conversionfrommp3num" ++ (SCMIR.mp3tempindex) ++ ".wav");
			SCMIR.mp3tempindex = (SCMIR.mp3tempindex + 1) % (SCMIR.nummp3tempfiles);
		};

		"Creating temporary .wav from MP3 via lame".postln;
		SCMIR.external([lameExe, "--decode", inputfilename, outputfilename]);
		"Created temporary .wav from MP3".postln;

		^outputfilename
	}
}
