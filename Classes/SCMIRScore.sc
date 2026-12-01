// Cross-platform NRT Score rendering for SCMIR2

+ Score {

	recordNRTSCMIR { arg oscFilePath, outputFilePath, inputFilePath, sampleRate = 44100, headerFormat =
		"WAV", sampleFormat = "int16", options, completionString = "", duration = nil;

		var cmd;
		var actualOutPath = outputFilePath;

		this.writeOSCFile(oscFilePath, 0, duration);

		cmd = program + if(Main.versionAtLeast(3, 7), { "-V -2" }, { "-v -2" }) ++ " -N" + oscFilePath.quote
		+ if(inputFilePath.notNil, { inputFilePath.quote }, { "_" })
		+ actualOutPath.quote
		+ sampleRate + headerFormat + sampleFormat +
		(options ? Score.options).asOptionsString
		+ completionString;

		SCMIR.external(cmd, true);

		SCMIR.safeDelete(oscFilePath);
		if(thisProcess.platform.name == \windows) {
			SCMIR.safeDelete(actualOutPath);
		};
	}

	*recordNRTSCMIR { arg list, oscFilePath, outputFilePath, inputFilePath, sampleRate = 44100,
		headerFormat = "WAV", sampleFormat = "int16", options, completionString = "", duration = nil;
		this.new(list).recordNRTSCMIR(oscFilePath, outputFilePath, inputFilePath, sampleRate,
			headerFormat, sampleFormat, options, completionString, duration);
	}

	recordNRTSCMIRParallel { arg oscFilePath, outputFilePath, inputFilePath, sampleRate = 44100, headerFormat =
		"WAV", sampleFormat = "int16", options, completionString = "", duration = nil, endfunc;

		var cmd;

		endfunc = endfunc ? {};

		this.writeOSCFile(oscFilePath, 0, duration);

		cmd = program + if(Main.versionAtLeast(3, 7), { "-V -2" }, { "-v -2" }) ++ " -N" + oscFilePath.quote
		+ if(inputFilePath.notNil, { inputFilePath.quote }, { "_" })
		+ outputFilePath.quote
		+ sampleRate + headerFormat + sampleFormat +
		(options ? Score.options).asOptionsString
		+ completionString;

		unixCmd(cmd, { |res, pid|
			SCMIR.safeDelete(oscFilePath);
			if(thisProcess.platform.name == \windows) {
				SCMIR.safeDelete(outputFilePath);
			};
			endfunc.(res, pid);
		}, true)
	}

	*recordNRTSCMIRParallel { arg list, oscFilePath, outputFilePath, inputFilePath, sampleRate = 44100,
		headerFormat = "WAV", sampleFormat = "int16", options, completionString = "", duration = nil, endFunc;
		this.new(list).recordNRTSCMIRParallel(oscFilePath, outputFilePath, inputFilePath, sampleRate,
			headerFormat, sampleFormat, options, completionString, duration, endFunc);
	}
}
